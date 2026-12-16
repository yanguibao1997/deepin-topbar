// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "topbarpanel.h"

#include "lunarcalendar.h"
#include "systemactions.h"
#include "wlwindowtracker.h"
#include "x11screenmetrics.h"
#include "x11windowtracker.h"

#include "pluginfactory.h"

#include <DConfig>

#include <QColor>
#include <QDateTime>
#include <QDebug>
#include <QGuiApplication>
#include <QMetaType>
#include <QStringList>
#include <QTime>

using Dtk::Core::DConfig;

namespace {

constexpr int kDefaultPanelHeight = 30;
constexpr int kMinPanelHeight = 20;
constexpr int kMaxPanelHeight = 96;
constexpr int kDefaultFontSize = 12;
constexpr int kMinFontSize = 9;
constexpr int kMaxFontSize = 22;
constexpr qreal kDefaultOpacity = 0.82;
constexpr qreal kMinOpacity = 0.15;
constexpr qreal kMaxOpacity = 1.0;
constexpr auto kDefaultColor = "#111318";

constexpr auto kConfigAppId = "org.deepin.dde.shell";
constexpr auto kConfigId = "org.deepin.ds.topbar";

QStringList stringListFromVariant(const QVariant &value)
{
    if (value.typeId() == QMetaType::QStringList)
        return value.toStringList();
    if (value.typeId() == QMetaType::QVariantList) {
        QStringList result;
        const QVariantList list = value.toList();
        result.reserve(list.size());
        for (const QVariant &entry : list)
            result.append(entry.toString());
        return result;
    }
    return value.toStringList();
}

} // namespace

TopbarPanel::TopbarPanel(QObject *parent)
    : DPanel(parent)
{
    // Auto-select the window tracking backend for the running session.
    // NB: never probe "can we open an X display" here — under a Treeland
    // session XWayland makes that succeed while its root window carries no
    // usable EWMH data. The QPA platform name is the reliable signal.
    const bool onX11 = QGuiApplication::platformName()
        == QLatin1String("xcb");
    m_windowTracker = onX11 ? static_cast<WindowTracker *>(new X11WindowTracker(this))
                            : static_cast<WindowTracker *>(new WlWindowTracker(this));
    m_chromiumTabProvider = new ChromiumTabProvider(m_windowTracker, this);
    m_systemStatus = new SystemStatus(this);
    m_trayClient = new StatusNotifierClient(this);
    // Backdrop provider for the wallpaper glass shader (Wayland sessions;
    // on X11 the wallpaper does not reliably sit behind the bar).
    m_glassBridge = new WallpaperGlass(this);

    m_clockTimer.setSingleShot(true);
    m_configSaveTimer.setSingleShot(true);
    m_configSaveTimer.setInterval(250);

    connect(&m_clockTimer, &QTimer::timeout, this, [this]() {
        updateClock();
        scheduleNextClockTick();
    });
    connect(&m_configSaveTimer, &QTimer::timeout, this, &TopbarPanel::flushConfigWrites);
}

bool TopbarPanel::load()
{
    return DPanel::load();
}

bool TopbarPanel::init()
{
    DPanel::init();

    loadConfig();
    updateClock();
    scheduleNextClockTick();
    m_windowTracker->start();
    m_chromiumTabProvider->start();
    m_systemStatus->start();
    m_trayClient->start();

    connect(this, &DApplet::rootObjectChanged, this, [this]() {
        if (!rootObject() || !window()) {
            qWarning() << "TopbarPanel: root object or panel window is not ready";
            return;
        }
        qInfo() << "TopbarPanel: DDE Shell panel loaded";
    });


    return true;
}

QString TopbarPanel::foregroundColor() const
{
    const QColor color(m_backgroundColor);
    if (!color.isValid())
        return QStringLiteral("#ffffff");
    const qreal luminance = 0.2126 * color.redF()
                          + 0.7152 * color.greenF()
                          + 0.0722 * color.blueF();
    return luminance < 0.55 ? QStringLiteral("#ffffff") : QStringLiteral("#1b1c22");
}

bool TopbarPanel::configAvailable() const
{
    return m_config && m_config->isValid();
}

int TopbarPanel::horizontalOverscan(const QString &screenName,
                                    int logicalWidth,
                                    qreal dpr) const
{
    // Layer-shell surfaces are anchored to the output's physical edges by
    // the compositor; the X11 fractional-scaling overscan hack does not
    // apply on Wayland.
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        return 0;
    return X11ScreenMetrics::logicalOverscan(screenName, logicalWidth, dpr);
}

QString TopbarPanel::normalizeColor(const QString &value)
{
    if (value.size() == 7 && value.startsWith(QLatin1Char('#'))) {
        const QColor color(value);
        if (color.isValid())
            return color.name(QColor::HexRgb);
    }
    return QString::fromLatin1(kDefaultColor);
}

QStringList TopbarPanel::normalizeTrayOrder(const QStringList &order)
{
    QStringList normalized;
    normalized.reserve(order.size());
    for (const QString &entry : order) {
        const QString key = entry.trimmed();
        if (!key.isEmpty() && !normalized.contains(key))
            normalized.append(key);
    }
    return normalized;
}

void TopbarPanel::loadConfig()
{
    m_config = DConfig::create(QString::fromLatin1(kConfigAppId),
                               QString::fromLatin1(kConfigId),
                               QString(),
                               this);
    if (m_config && m_config->isValid()) {
        connect(m_config, &DConfig::valueChanged,
                this, &TopbarPanel::onConfigValueChanged);
    } else {
        // Drop an invalid handle so later reads/writes do not repeatedly query
        // DConfig and emit the same warning once per property.
        delete m_config;
        m_config = nullptr;
        qWarning() << "TopbarPanel: DConfig is unavailable; settings will stay in memory";
    }

    const auto read = [this](const char *key, const QVariant &fallback) {
        if (!m_config || !m_config->isValid())
            return fallback;
        return m_config->value(QString::fromLatin1(key), fallback);
    };

    const int storedHeight = read("height", kDefaultPanelHeight).toInt();
    const QString storedColor = read("color", QString::fromLatin1(kDefaultColor)).toString();
    const qreal storedOpacity = read("opacity", kDefaultOpacity).toDouble();
    const bool storedGlassEffect = read("glassEffect", true).toBool();
    const int storedFontSize = read("fontSize", kDefaultFontSize).toInt();
    const bool storedShowSeconds = read("showSeconds", false).toBool();
    const bool legacyDefaults = storedHeight == 30
                             && storedColor.compare(QStringLiteral("#16171e"), Qt::CaseInsensitive) == 0
                             && qFuzzyCompare(storedOpacity, 0.62)
                             && storedFontSize == 13
                             && storedShowSeconds;

    m_loadingConfig = true;
    setPanelHeight(storedHeight);
    setBackgroundColor(storedColor);
    setOpacity(storedOpacity);
    setGlassEffect(storedGlassEffect);
    setFontSize(storedFontSize);
    setShowDate(read("showDate", true).toBool());
    setShowWeekday(read("showWeekday", true).toBool());
    setShowSeconds(storedShowSeconds);
    setClock24Hour(read("clock24Hour", true).toBool());
    setReserveSpace(read("reserveSpace", true).toBool());
    setAutoHide(read("autoHide", false).toBool());
    setTrayCollapsed(read("trayCollapsed", false).toBool());
    applyTrayConfig();
    m_loadingConfig = false;

    // Migrate configurations that still hold the old 2.1 defaults so the new
    // macOS-style menu bar is visible without requiring a manual reset.
    if (legacyDefaults) {
        setPanelHeight(kDefaultPanelHeight);
        setBackgroundColor(QString::fromLatin1(kDefaultColor));
        setOpacity(kDefaultOpacity);
        setGlassEffect(true);
        setFontSize(kDefaultFontSize);
        setShowSeconds(false);
    }

    Q_EMIT configAvailabilityChanged();
}

void TopbarPanel::applyDefaults()
{
    setPanelHeight(kDefaultPanelHeight);
    setBackgroundColor(QString::fromLatin1(kDefaultColor));
    setOpacity(kDefaultOpacity);
    setGlassEffect(true);
    setFontSize(kDefaultFontSize);
    setShowDate(true);
    setShowWeekday(true);
    setShowSeconds(false);
    setClock24Hour(true);
    setReserveSpace(true);
    setAutoHide(false);
    setTrayCollapsed(false);
    if (!m_trayOrder.isEmpty() || m_trayResidentCount != 3) {
        m_trayOrder.clear();
        m_trayResidentCount = 3;
        Q_EMIT trayLayoutChanged();
    }
}

void TopbarPanel::applyTrayConfig()
{
    const auto read = [this](const QString &key, const QVariant &fallback) {
        if (!m_config || !m_config->isValid())
            return fallback;
        return m_config->value(key, fallback);
    };
    const QStringList order = normalizeTrayOrder(
        stringListFromVariant(read(QStringLiteral("trayOrder"), QStringList())));
    int residentCount = read(QStringLiteral("trayResidentCount"), 3).toInt();
    if (!order.isEmpty())
        residentCount = qBound(0, residentCount, order.size());
    else
        residentCount = qMax(0, residentCount);

    if (m_trayOrder == order && m_trayResidentCount == residentCount)
        return;
    m_trayOrder = order;
    m_trayResidentCount = residentCount;
    Q_EMIT trayLayoutChanged();
}

void TopbarPanel::queueConfigWrite(const QString &key, const QVariant &value)
{
    if (m_loadingConfig || !m_config || !m_config->isValid())
        return;
    m_pendingConfig.insert(key, value);
    m_configSaveTimer.start();
}

void TopbarPanel::flushConfigWrites()
{
    if (!m_config || !m_config->isValid()) {
        m_pendingConfig.clear();
        return;
    }

    const QHash<QString, QVariant> pending = m_pendingConfig;
    m_pendingConfig.clear();
    for (auto it = pending.constBegin(); it != pending.constEnd(); ++it)
        m_config->setValue(it.key(), it.value());
}

void TopbarPanel::onConfigValueChanged(const QString &key)
{
    if (!m_config || !m_config->isValid())
        return;

    const QVariant value = m_config->value(key);
    if (!value.isValid())
        return;

    if (key == QStringLiteral("height"))
        setPanelHeight(value.toInt());
    else if (key == QStringLiteral("color"))
        setBackgroundColor(value.toString());
    else if (key == QStringLiteral("opacity"))
        setOpacity(value.toDouble());
    else if (key == QStringLiteral("glassEffect"))
        setGlassEffect(value.toBool());
    else if (key == QStringLiteral("fontSize"))
        setFontSize(value.toInt());
    else if (key == QStringLiteral("showDate"))
        setShowDate(value.toBool());
    else if (key == QStringLiteral("showWeekday"))
        setShowWeekday(value.toBool());
    else if (key == QStringLiteral("showSeconds"))
        setShowSeconds(value.toBool());
    else if (key == QStringLiteral("clock24Hour"))
        setClock24Hour(value.toBool());
    else if (key == QStringLiteral("reserveSpace"))
        setReserveSpace(value.toBool());
    else if (key == QStringLiteral("autoHide"))
        setAutoHide(value.toBool());
    else if (key == QStringLiteral("trayCollapsed"))
        setTrayCollapsed(value.toBool());
    else if (key == QStringLiteral("trayOrder")
             || key == QStringLiteral("trayResidentCount")) {
        applyTrayConfig();
    }
}

void TopbarPanel::setPanelHeight(int value)
{
    value = qBound(kMinPanelHeight, value, kMaxPanelHeight);
    if (m_panelHeight == value)
        return;
    m_panelHeight = value;
    Q_EMIT panelHeightChanged();
    queueConfigWrite(QStringLiteral("height"), value);
}

void TopbarPanel::setBackgroundColor(const QString &value)
{
    const QString normalized = normalizeColor(value);
    if (m_backgroundColor == normalized)
        return;
    m_backgroundColor = normalized;
    Q_EMIT backgroundColorChanged();
    Q_EMIT foregroundColorChanged();
    queueConfigWrite(QStringLiteral("color"), normalized);
}

void TopbarPanel::setOpacity(qreal value)
{
    value = qBound(kMinOpacity, value, kMaxOpacity);
    if (qFuzzyCompare(m_opacity, value))
        return;
    m_opacity = value;
    Q_EMIT opacityChanged();
    queueConfigWrite(QStringLiteral("opacity"), value);
}

void TopbarPanel::setGlassEffect(bool value)
{
    if (m_glassEffect == value)
        return;
    m_glassEffect = value;
    Q_EMIT glassEffectChanged();
    queueConfigWrite(QStringLiteral("glassEffect"), value);
}

void TopbarPanel::setFontSize(int value)
{
    value = qBound(kMinFontSize, value, kMaxFontSize);
    if (m_fontSize == value)
        return;
    m_fontSize = value;
    Q_EMIT fontSizeChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("fontSize"), value);
}

void TopbarPanel::setShowDate(bool value)
{
    if (m_showDate == value)
        return;
    m_showDate = value;
    Q_EMIT showDateChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("showDate"), value);
}

void TopbarPanel::setShowWeekday(bool value)
{
    if (m_showWeekday == value)
        return;
    m_showWeekday = value;
    Q_EMIT showWeekdayChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("showWeekday"), value);
}

void TopbarPanel::setShowSeconds(bool value)
{
    if (m_showSeconds == value)
        return;
    m_showSeconds = value;
    Q_EMIT showSecondsChanged();
    updateClock();
    scheduleNextClockTick();
    queueConfigWrite(QStringLiteral("showSeconds"), value);
}

void TopbarPanel::setClock24Hour(bool value)
{
    if (m_clock24Hour == value)
        return;
    m_clock24Hour = value;
    Q_EMIT clock24HourChanged();
    updateClock();
    queueConfigWrite(QStringLiteral("clock24Hour"), value);
}

void TopbarPanel::setReserveSpace(bool value)
{
    if (m_reserveSpace == value)
        return;
    m_reserveSpace = value;
    Q_EMIT reserveSpaceChanged();
    queueConfigWrite(QStringLiteral("reserveSpace"), value);
}

void TopbarPanel::setAutoHide(bool value)
{
    if (m_autoHide == value)
        return;
    m_autoHide = value;
    Q_EMIT autoHideChanged();
    queueConfigWrite(QStringLiteral("autoHide"), value);
}

void TopbarPanel::setTrayCollapsed(bool value)
{
    if (m_trayCollapsed == value)
        return;
    m_trayCollapsed = value;
    Q_EMIT trayCollapsedChanged();
    queueConfigWrite(QStringLiteral("trayCollapsed"), value);
}

void TopbarPanel::setTrayLayout(const QVariantList &orderList, int residentCount)
{
    QStringList order;
    order.reserve(orderList.size());
    for (const QVariant &entry : orderList) {
        const QString key = entry.toString().trimmed();
        if (!key.isEmpty() && !order.contains(key))
            order.append(key);
    }
    residentCount = order.isEmpty() ? 0 : qBound(0, residentCount, order.size());

    if (m_trayOrder == order && m_trayResidentCount == residentCount)
        return;
    m_trayOrder = order;
    m_trayResidentCount = residentCount;
    Q_EMIT trayLayoutChanged();
    queueConfigWrite(QStringLiteral("trayOrder"), m_trayOrder);
    queueConfigWrite(QStringLiteral("trayResidentCount"), m_trayResidentCount);
}

QString TopbarPanel::formatTime(const QTime &time) const
{
    if (m_clock24Hour)
        return time.toString(m_showSeconds ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm"));

    int hour = time.hour() % 12;
    if (hour == 0)
        hour = 12;
    QString text = QString::number(hour)
                 + QLatin1Char(':')
                 + QStringLiteral("%1").arg(time.minute(), 2, 10, QLatin1Char('0'));
    if (m_showSeconds)
        text += QLatin1Char(':') + QStringLiteral("%1").arg(time.second(), 2, 10, QLatin1Char('0'));
    text += time.hour() < 12 ? QStringLiteral(" AM") : QStringLiteral(" PM");
    return text;
}

void TopbarPanel::scheduleNextClockTick()
{
    const QTime now = QTime::currentTime();
    if (m_showSeconds) {
        m_clockTimer.start(qMax(20, 1000 - now.msec() + 2));
        return;
    }

    int delay = (60 - now.second()) * 1000 - now.msec() + 2;
    if (delay < 20)
        delay += 60 * 1000;
    m_clockTimer.start(delay);
}

void TopbarPanel::updateClock()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDate date = now.date();

    const QString time = formatTime(now.time());
    const QString weekday = LunarCalendar::weekdayName(date);
    QStringList dateParts;
    if (m_showDate) {
        dateParts << QStringLiteral("%1月%2日").arg(date.month()).arg(date.day());
    }
    if (m_showWeekday) {
        QString shortWeekday = weekday;
        shortWeekday.replace(QStringLiteral("星期"), QStringLiteral("周"));
        dateParts << shortWeekday;
    }
    const QString dateText = dateParts.join(QLatin1Char(' '));

    QString tooltip = QStringLiteral("%1年%2月%3日 %4")
                          .arg(date.year())
                          .arg(date.month())
                          .arg(date.day())
                          .arg(weekday);
    const QString lunar = LunarCalendar::fullLunar(date);
    if (!lunar.isEmpty())
        tooltip += QLatin1Char('\n') + lunar;
    const QString festival = LunarCalendar::festival(date);
    if (!festival.isEmpty())
        tooltip += QStringLiteral(" · ") + festival;

    const QString dateKey = date.toString(Qt::ISODate);
    const bool changed = time != m_timeText
                      || dateText != m_dateText
                      || weekday != m_weekdayText
                      || tooltip != m_tooltipText
                      || dateKey != m_todayDateKey
                      || date.year() != m_todayYear
                      || date.month() != m_todayMonth
                      || date.day() != m_todayDay;

    m_timeText = time;
    m_dateText = dateText;
    m_weekdayText = weekday;
    m_tooltipText = tooltip;
    m_todayDateKey = dateKey;
    m_todayYear = date.year();
    m_todayMonth = date.month();
    m_todayDay = date.day();

    if (changed)
        Q_EMIT clockChanged();
}

QString TopbarPanel::lunarText(int year, int month, int day) const
{
    return LunarCalendar::lunarText(QDate(year, month, day));
}

QString TopbarPanel::festival(int year, int month, int day) const
{
    return LunarCalendar::festival(QDate(year, month, day));
}

QString TopbarPanel::fullLunar(int year, int month, int day) const
{
    return LunarCalendar::fullLunar(QDate(year, month, day));
}

QString TopbarPanel::weekdayName(int year, int month, int day) const
{
    return LunarCalendar::weekdayName(QDate(year, month, day));
}

QVariantList TopbarPanel::calendarCells(int year, int month) const
{
    return LunarCalendar::monthCells(year, month, QDate::currentDate());
}

bool TopbarPanel::toggleLauncher()
{
    QString error;
    const bool ok = SystemActions::toggleLauncher(&error);
    if (!ok)
        qWarning() << "TopbarPanel: failed to toggle launcher:" << error;
    return ok;
}

bool TopbarPanel::performPowerAction(const QString &action)
{
    QString error;
    const bool ok = SystemActions::perform(action, &error);
    if (!ok)
        qWarning() << "TopbarPanel: power action failed:" << action << error;
    return ok;
}

void TopbarPanel::restoreDefaults()
{
    m_configSaveTimer.stop();
    m_pendingConfig.clear();

    m_loadingConfig = true;
    applyDefaults();
    m_loadingConfig = false;

    if (m_config && m_config->isValid()) {
        m_config->setValue(QStringLiteral("height"), m_panelHeight);
        m_config->setValue(QStringLiteral("color"), m_backgroundColor);
        m_config->setValue(QStringLiteral("opacity"), m_opacity);
        m_config->setValue(QStringLiteral("glassEffect"), m_glassEffect);
        m_config->setValue(QStringLiteral("fontSize"), m_fontSize);
        m_config->setValue(QStringLiteral("showDate"), m_showDate);
        m_config->setValue(QStringLiteral("showWeekday"), m_showWeekday);
        m_config->setValue(QStringLiteral("showSeconds"), m_showSeconds);
        m_config->setValue(QStringLiteral("clock24Hour"), m_clock24Hour);
        m_config->setValue(QStringLiteral("reserveSpace"), m_reserveSpace);
        m_config->setValue(QStringLiteral("autoHide"), m_autoHide);
        m_config->setValue(QStringLiteral("trayCollapsed"), m_trayCollapsed);
        m_config->setValue(QStringLiteral("trayOrder"), m_trayOrder);
        m_config->setValue(QStringLiteral("trayResidentCount"), m_trayResidentCount);
    }

    updateClock();
}

D_APPLET_CLASS(TopbarPanel)

#include "topbarpanel.moc"
