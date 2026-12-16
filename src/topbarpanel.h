// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include "chrometabprovider.h"
#include "panel.h"
#include "statusnotifierclient.h"
#include "systemstatus.h"
#include "wallpaperglass.h"
#include "windowtracker.h"

#include <QDate>
#include <QGuiApplication>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QTimer>
#include <QVariant>
#include <QVariantList>

namespace Dtk::Core {
class DConfig;
}


DS_USE_NAMESPACE

class TopbarPanel final : public DPanel
{
    Q_OBJECT
    Q_PROPERTY(int panelHeight READ panelHeight WRITE setPanelHeight NOTIFY panelHeightChanged FINAL)
    Q_PROPERTY(QString backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY backgroundColorChanged FINAL)
    Q_PROPERTY(qreal opacity READ opacity WRITE setOpacity NOTIFY opacityChanged FINAL)
    Q_PROPERTY(bool glassEffect READ glassEffect WRITE setGlassEffect NOTIFY glassEffectChanged FINAL)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY fontSizeChanged FINAL)
    Q_PROPERTY(bool showDate READ showDate WRITE setShowDate NOTIFY showDateChanged FINAL)
    Q_PROPERTY(bool showWeekday READ showWeekday WRITE setShowWeekday NOTIFY showWeekdayChanged FINAL)
    Q_PROPERTY(bool showSeconds READ showSeconds WRITE setShowSeconds NOTIFY showSecondsChanged FINAL)
    Q_PROPERTY(bool clock24Hour READ clock24Hour WRITE setClock24Hour NOTIFY clock24HourChanged FINAL)
    Q_PROPERTY(bool reserveSpace READ reserveSpace WRITE setReserveSpace NOTIFY reserveSpaceChanged FINAL)
    Q_PROPERTY(bool autoHide READ autoHide WRITE setAutoHide NOTIFY autoHideChanged FINAL)
    Q_PROPERTY(bool trayCollapsed READ trayCollapsed WRITE setTrayCollapsed NOTIFY trayCollapsedChanged FINAL)
    Q_PROPERTY(QStringList trayOrder READ trayOrder NOTIFY trayLayoutChanged FINAL)
    Q_PROPERTY(int trayResidentCount READ trayResidentCount NOTIFY trayLayoutChanged FINAL)
    Q_PROPERTY(QString foregroundColor READ foregroundColor NOTIFY foregroundColorChanged FINAL)
    Q_PROPERTY(bool configAvailable READ configAvailable NOTIFY configAvailabilityChanged FINAL)
    Q_PROPERTY(QString version READ version CONSTANT FINAL)
    Q_PROPERTY(WindowTracker *windowTracker READ windowTracker CONSTANT FINAL)
    Q_PROPERTY(ChromiumTabProvider *chromiumTabProvider READ chromiumTabProvider CONSTANT FINAL)
    Q_PROPERTY(SystemStatus *systemStatus READ systemStatus CONSTANT FINAL)
    Q_PROPERTY(StatusNotifierClient *trayClient READ trayClient CONSTANT FINAL)
    Q_PROPERTY(WallpaperGlass *glassBridge READ glassBridge CONSTANT FINAL)
    Q_PROPERTY(bool waylandSession READ waylandSession CONSTANT FINAL)

    Q_PROPERTY(QString timeText READ timeText NOTIFY clockChanged FINAL)
    Q_PROPERTY(QString dateText READ dateText NOTIFY clockChanged FINAL)
    Q_PROPERTY(QString weekdayText READ weekdayText NOTIFY clockChanged FINAL)
    Q_PROPERTY(QString tooltipText READ tooltipText NOTIFY clockChanged FINAL)
    Q_PROPERTY(int todayYear READ todayYear NOTIFY clockChanged FINAL)
    Q_PROPERTY(int todayMonth READ todayMonth NOTIFY clockChanged FINAL)
    Q_PROPERTY(int todayDay READ todayDay NOTIFY clockChanged FINAL)
    Q_PROPERTY(QString todayDateKey READ todayDateKey NOTIFY clockChanged FINAL)

public:
    explicit TopbarPanel(QObject *parent = nullptr);
    ~TopbarPanel() override = default;

    bool load() override;
    bool init() override;

    int panelHeight() const { return m_panelHeight; }
    QString backgroundColor() const { return m_backgroundColor; }
    qreal opacity() const { return m_opacity; }
    bool glassEffect() const { return m_glassEffect; }
    int fontSize() const { return m_fontSize; }
    bool showDate() const { return m_showDate; }
    bool showWeekday() const { return m_showWeekday; }
    bool showSeconds() const { return m_showSeconds; }
    bool clock24Hour() const { return m_clock24Hour; }
    bool reserveSpace() const { return m_reserveSpace; }
    bool autoHide() const { return m_autoHide; }
    bool trayCollapsed() const { return m_trayCollapsed; }
    QStringList trayOrder() const { return m_trayOrder; }
    int trayResidentCount() const { return m_trayResidentCount; }
    QString foregroundColor() const;
    bool configAvailable() const;
    QString version() const { return QStringLiteral(DEEPIN_TOPBAR_VERSION); }
    WindowTracker *windowTracker() const { return m_windowTracker; }
    ChromiumTabProvider *chromiumTabProvider() const { return m_chromiumTabProvider; }
    SystemStatus *systemStatus() const { return m_systemStatus; }
    StatusNotifierClient *trayClient() const { return m_trayClient; }
    WallpaperGlass *glassBridge() const { return m_glassBridge; }
    bool waylandSession() const
    {
        return QGuiApplication::platformName() != QLatin1String("xcb");
    }

    QString timeText() const { return m_timeText; }
    QString dateText() const { return m_dateText; }
    QString weekdayText() const { return m_weekdayText; }
    QString tooltipText() const { return m_tooltipText; }
    int todayYear() const { return m_todayYear; }
    int todayMonth() const { return m_todayMonth; }
    int todayDay() const { return m_todayDay; }
    QString todayDateKey() const { return m_todayDateKey; }

    void setPanelHeight(int value);
    void setBackgroundColor(const QString &value);
    void setOpacity(qreal value);
    void setGlassEffect(bool value);
    void setFontSize(int value);
    void setShowDate(bool value);
    void setShowWeekday(bool value);
    void setShowSeconds(bool value);
    void setClock24Hour(bool value);
    void setReserveSpace(bool value);
    void setAutoHide(bool value);
    void setTrayCollapsed(bool value);

    Q_INVOKABLE int horizontalOverscan(const QString &screenName, int logicalWidth, qreal dpr) const;
    Q_INVOKABLE QString lunarText(int year, int month, int day) const;
    Q_INVOKABLE QString festival(int year, int month, int day) const;
    Q_INVOKABLE QString fullLunar(int year, int month, int day) const;
    Q_INVOKABLE QString weekdayName(int year, int month, int day) const;
    Q_INVOKABLE QVariantList calendarCells(int year, int month) const;
    Q_INVOKABLE bool toggleLauncher();
    Q_INVOKABLE bool performPowerAction(const QString &action);
    Q_INVOKABLE void restoreDefaults();
    Q_INVOKABLE void setTrayLayout(const QVariantList &order, int residentCount);

Q_SIGNALS:
    void panelHeightChanged();
    void backgroundColorChanged();
    void opacityChanged();
    void glassEffectChanged();
    void fontSizeChanged();
    void showDateChanged();
    void showWeekdayChanged();
    void showSecondsChanged();
    void clock24HourChanged();
    void reserveSpaceChanged();
    void autoHideChanged();
    void trayCollapsedChanged();
    void trayLayoutChanged();
    void foregroundColorChanged();
    void configAvailabilityChanged();
    void clockChanged();

private Q_SLOTS:
    void updateClock();
    void scheduleNextClockTick();
    void flushConfigWrites();
    void onConfigValueChanged(const QString &key);

private:
    void loadConfig();
    void applyDefaults();
    void applyTrayConfig();
    void queueConfigWrite(const QString &key, const QVariant &value);
    QString formatTime(const QTime &time) const;
    static QString normalizeColor(const QString &value);
    static QStringList normalizeTrayOrder(const QStringList &order);

    Dtk::Core::DConfig *m_config = nullptr;
    WindowTracker *m_windowTracker = nullptr;
    ChromiumTabProvider *m_chromiumTabProvider = nullptr;
    SystemStatus *m_systemStatus = nullptr;
    StatusNotifierClient *m_trayClient = nullptr;
    WallpaperGlass *m_glassBridge = nullptr;
    QTimer m_clockTimer;
    QTimer m_configSaveTimer;
    QHash<QString, QVariant> m_pendingConfig;
    bool m_loadingConfig = false;

    int m_panelHeight = 30;
    QString m_backgroundColor = QStringLiteral("#111318");
    qreal m_opacity = 0.82;
    bool m_glassEffect = true;
    int m_fontSize = 12;
    bool m_showDate = true;
    bool m_showWeekday = true;
    bool m_showSeconds = false;
    bool m_clock24Hour = true;
    bool m_reserveSpace = true;
    bool m_autoHide = false;
    bool m_trayCollapsed = false;
    QStringList m_trayOrder;
    int m_trayResidentCount = 3;

    QString m_timeText;
    QString m_dateText;
    QString m_weekdayText;
    QString m_tooltipText;
    QString m_todayDateKey;
    int m_todayYear = 0;
    int m_todayMonth = 0;
    int m_todayDay = 0;
};
