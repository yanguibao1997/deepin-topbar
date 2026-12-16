// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

import QtQuick 2.15

Item {
    id: root

    property color fillColor: "#111318"
    property real fillOpacity: 0.82
    property bool glassEffect: true
    property bool darkTheme: true
    property color borderColor: "#ffffff"
    property real borderOpacity: 0.1

    // wallpaper glass (Wayland only): real backdrop + SDF shader
    property bool wallpaperGlass: false
    property var glassBridge: null
    property string screenName: ""

    readonly property color effectiveBorder:
        Qt.rgba(borderColor.r,
                borderColor.g,
                borderColor.b,
                root.glassEffect ? Math.max(borderOpacity, root.darkTheme ? 0.24 : 0.12)
                                 : borderOpacity)

    clip: true

    GlassBar {
        id: wallpaperGlassBar
        visible: root.wallpaperGlass && root.glassEffect && root.glassBridge !== null
        anchors.fill: parent
        bridge: root.glassBridge
        screenName: root.screenName
        // keep the configured fill color as the tint so the user's
        // backgroundColor setting still lands on top of the wallpaper
        tintColor: root.fillColor
        tintMix: root.fillOpacity * 0.6
    }

    GlassSurface {
        anchors.fill: parent
        visible: !wallpaperGlassBar.visible
        tintColor: root.fillColor
        tintOpacity: root.fillOpacity
        glass: root.glassEffect
        darkTheme: root.darkTheme
        cornerRadius: 0
    }

    // The top edge sits flush against the monitor; only draw the subtle
    // divider on the inner (bottom) edge.
    Rectangle {
        visible: root.borderOpacity > 0
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: root.effectiveBorder
    }
}
