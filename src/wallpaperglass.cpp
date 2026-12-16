// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

// gio first: glib headers declare members named "signals", which Qt's
// signals macro would otherwise rewrite into "public" and break the parse
#include <gio/gio.h>

#include "wallpaperglass.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>

namespace
{
constexpr int kWideCap = 2560; // clamp slice width; bar height stays exact
constexpr int kPollMs = 5000;  // Atrium polls its wallpaper on the same order
} // namespace

WallpaperGlass::WallpaperGlass(QObject *parent)
    : QObject(parent)
{
    connect(&m_pollTimer, &QTimer::timeout, this, &WallpaperGlass::refreshSettings);
    m_pollTimer.start(kPollMs);
    QMetaObject::invokeMethod(this, &WallpaperGlass::refreshSettings, Qt::QueuedConnection);
}

void WallpaperGlass::setScreenBar(const QString &screenName, int barWidth, int barHeight)
{
    const QSize size(barWidth, barHeight);
    if (m_bars.value(screenName) == size)
        return;
    m_bars.insert(screenName, size);
    regenerate();
}

QString WallpaperGlass::sharpUrl(const QString &screenName) const
{
    return QDir::tempPath() + QStringLiteral("/topbar-glass/sharp-%1.png").arg(safeName(screenName));
}

QString WallpaperGlass::blurUrl(const QString &screenName) const
{
    return QDir::tempPath() + QStringLiteral("/topbar-glass/blur-%1.png").arg(safeName(screenName));
}

qreal WallpaperGlass::backdropLumaFor(const QString &screenName) const
{
    return m_lumas.value(screenName, m_backdropLuma);
}

void WallpaperGlass::refreshSettings()
{
    // Read the dconfig-backed gsettings key the GLib way. Polling beats a
    // g_signal_connect + GMainContext integration we don't own, and Atrium
    // polls its wallpaper on the same cadence.
    WallpaperGlass::Setting next;
    next.valid = true;
    GSettings *s = g_settings_new("com.deepin.dde.appearance");
    if (s) {
        GVariant *v = g_settings_get_value(s, "background-uris");
        if (v) {
            if (g_variant_is_of_type(v, G_VARIANT_TYPE_STRING_ARRAY)) {
                gsize n = 0;
                const gchar **strs = g_variant_get_strv(v, &n);
                if (strs) {
                    QStringList list;
                    for (gsize i = 0; i < n; ++i)
                        list << QString::fromUtf8(strs[i]);
                    g_free(strs);
                    next.uris = list.join(QLatin1Char(';'));
                }
            }
            g_variant_unref(v);
        }
        g_object_unref(s);
    }

    if (next == m_setting)
        return;
    m_setting = next;
    regenerate();
}

void WallpaperGlass::regenerate()
{
    if (m_bars.isEmpty())
        return;

    // Per-monitor wallpapers list one uri per screen in screen order; take
    // the first for now — the bar spans every screen at the same height, so
    // each screen still gets its own slice below (currently of the same
    // wallpaper; extend to per-screen uris when a per-monitor user appears).
    QString chosenUri;
    const QStringList uris = m_setting.uris.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    if (!uris.isEmpty())
        chosenUri = uris.first();

    const QString path = QUrl(chosenUri).toLocalFile();
    if (path.isEmpty() || !QFile::exists(path)) {
        if (m_available) {
            m_available = false;
            Q_EMIT stateChanged();
        }
        return;
    }

    if (path != m_wallpaperPath || !m_wallpaperLoaded) {
        QImage img(path);
        if (img.isNull()) {
            qWarning() << "[wallpaperglass] decode failed:" << path;
            if (m_available) {
                m_available = false;
                Q_EMIT stateChanged();
            }
            return;
        }
        m_wallpaper = std::move(img);
        m_wallpaperPath = path;
        m_wallpaperLoaded = true;
    }

    bool ok = true;
    for (auto it = m_bars.cbegin(); it != m_bars.cend(); ++it)
        ok = renderScreen(it.key(), m_wallpaper) && ok;

    if (ok) {
        m_version++;
        Q_EMIT stateChanged();
    }
}

bool WallpaperGlass::renderScreen(const QString &screenName, const QImage &wallpaper)
{
    const QSize bar = m_bars.value(screenName);
    if (bar.isEmpty() || wallpaper.isNull())
        return false;

    // Cover-fit the wallpaper onto the screen, then keep only the strip the
    // bar occupies — structurally exact because the exclusion zone pushes
    // every window below the bar, so the wallpaper IS what shows behind it.
    QScreen *screen = nullptr;
    const QList<QScreen *> screens = QGuiApplication::screens();
    for (QScreen *s : screens) {
        if (s->name() == screenName) {
            screen = s;
            break;
        }
    }
    const QSize screenSize = screen ? screen->size() : QSize(1920, 1080);

    const qreal scale = qMax<qreal>(qreal(screenSize.width()) / wallpaper.width(),
                                    qreal(screenSize.height()) / wallpaper.height());
    const QSize scaled(qRound(wallpaper.width() * scale), qRound(wallpaper.height() * scale));
    const QPoint offset((scaled.width() - screenSize.width()) / 2,
                        (scaled.height() - screenSize.height()) / 2);

    const QImage scaledImg = wallpaper.scaled(scaled.width(), scaled.height(),
                                              Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const QRect sliceRect(offset.x(), offset.y(),
                          qMin(bar.width(), scaledImg.width() - offset.x()),
                          qMin(bar.height(), scaledImg.height() - offset.y()));
    if (sliceRect.width() <= 0 || sliceRect.height() <= 0)
        return false;

    QImage sharp = scaledImg.copy(sliceRect);
    if (sharp.width() > kWideCap) // cap width, keep exact bar height
        sharp = sharp.scaled(kWideCap, sharp.height(), Qt::IgnoreAspectRatio,
                             Qt::SmoothTransformation);

    QDir().mkpath(QDir::tempPath() + QStringLiteral("/topbar-glass"));
    const QString base = QDir::tempPath() + QStringLiteral("/topbar-glass/%1-%2.png");
    const QString sharpPath = base.arg(QStringLiteral("sharp"), safeName(screenName));
    const QString blurPath = base.arg(QStringLiteral("blur"), safeName(screenName));

    m_backdropLuma = sliceLuma(sharp);
    m_lumas.insert(screenName, m_backdropLuma);
    const QImage blurred = blurSlice(sharp);
    if (!sharp.save(sharpPath, "PNG") || !blurred.save(blurPath, "PNG")) {
        qWarning() << "[wallpaperglass] save failed:" << sharpPath;
        return false;
    }
    m_available = true;
    return true;
}

QImage WallpaperGlass::blurSlice(const QImage &slice)
{
    // Pre-blur offscreen: shrink hard, upscale smooth — the mip trick without
    // sampler LOD support, so the shader stays plain texture2D.
    const QSize small(qMax(1, slice.width() / 6), qMax(1, slice.height() / 6));
    const QImage smallImg = slice.scaled(small, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const QImage blurred = smallImg.scaled(slice.size(), Qt::IgnoreAspectRatio,
                                           Qt::SmoothTransformation);
    return blurred.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

qreal WallpaperGlass::sliceLuma(const QImage &slice)
{
    const QImage img = slice.convertToFormat(QImage::Format_RGB32);
    qint64 total = 0;
    int count = 0;
    const int step = qMax(1, img.width() * img.height() / 4096); // ~4k samples
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = (y % 2) ? step / 2 : 0; x < img.width(); x += step) {
            total += qGray(line[x]);
            ++count;
        }
    }
    return count ? total / (qreal(count) * 255.0) : 0.5;
}

QString WallpaperGlass::safeName(const QString &screenName)
{
    QString out;
    for (const QChar ch : screenName)
        out += ch.isLetterOrNumber() ? ch : QLatin1Char('_');
    return out.isEmpty() ? QStringLiteral("screen") : out;
}
