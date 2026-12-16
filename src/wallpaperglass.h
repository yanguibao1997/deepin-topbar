// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <QString>
#include <QTimer>

// Feeds the QML glass shader a real backdrop. The bar is a top exclusive-zone
// layer surface, so what is actually behind it is the wallpaper; we slice the
// configured wallpaper to the bar's rect (cover-fit per screen) and export a
// sharp + a pre-blurred PNG pair, Atrium-style, so the shader never blurs at
// runtime. Also derives the slice's average luminance so the bar can switch
// its ink dark/light (the "InkField" idea).
//
// Wallpaper source: com.deepin.dde.appearance background-uris (+ per-screen
// extra-picture-uris), polled every few seconds — Atrium polls its wallpaper
// on the same cadence and a GLib signal loop would need a GMainContext we do
// not own.
class WallpaperGlass : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged FINAL)
    Q_PROPERTY(int version READ version NOTIFY stateChanged FINAL)
    Q_PROPERTY(qreal backdropLuma READ backdropLuma NOTIFY stateChanged FINAL)

public:
    explicit WallpaperGlass(QObject *parent = nullptr);

    bool available() const { return m_available; }
    int version() const { return m_version; }
    qreal backdropLuma() const { return m_backdropLuma; }

    // One bar registers per screen; re-register on screen resize/move.
    Q_INVOKABLE void setScreenBar(const QString &screenName, int barWidth, int barHeight);
    Q_INVOKABLE QString sharpUrl(const QString &screenName) const;
    Q_INVOKABLE QString blurUrl(const QString &screenName) const;
    // average luminance (0..1) of this screen's bar strip — drives ink selection
    Q_INVOKABLE qreal backdropLumaFor(const QString &screenName) const;

Q_SIGNALS:
    void stateChanged();

private:
    struct Setting
    {
        QString uris;
        bool valid = false;
        bool operator==(const Setting &o) const { return valid == o.valid && uris == o.uris; }
    };

    void refreshSettings();
    void regenerate();
    bool renderScreen(const QString &screenName, const QImage &wallpaper);
    static QImage blurSlice(const QImage &slice);
    static qreal sliceLuma(const QImage &slice);
    static QString safeName(const QString &screenName);

    QTimer m_pollTimer;
    QHash<QString, QSize> m_bars;    // screen name -> bar rect in px
    QHash<QString, qreal> m_lumas;   // screen name -> bar-strip luminance
    Setting m_setting;
    QImage m_wallpaper;
    QString m_wallpaperPath;
    bool m_wallpaperLoaded = false;

    bool m_available = false;
    int m_version = 0;
    qreal m_backdropLuma = 0.0;
};
