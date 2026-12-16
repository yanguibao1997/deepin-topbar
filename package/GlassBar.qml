// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

// Liquid-glass bar backdrop, ported from atrium-desktop's glass.hlsl recipe:
// one rounded-rect SDF drives refraction (SDF-gradient normal × circular lens
// profile inside the edge band), chromatic dispersion (±Dispersion per
// channel), rim specular lit from the top, a top sheen, vibrancy and tint.
// Blur comes from a pre-baked texture (WallpaperGlass renders it offscreen),
// so the shader stays plain texture2D — no textureLod/fwidth, safe on every
// RHI backend.

import QtQuick 2.15

Item {
    id: root

    property var bridge: null          // Applet.glassBridge (WallpaperGlass*)
    property string screenName: ""

    // Liquid-preset numbers from atrium, rescaled for a ~30px bar:
    property color tintColor: "#f4f5f7"
    property real tintMix: 0.42        // readability floor over the wallpaper
    property real highlight: 0.8
    property real refract: 14          // max refraction offset, px
    property real edge: 18             // rim thickness, px
    property real dispersion: 0.3
    property real blurMix: 0.9         // interior blur amount (0 sharp .. 1 blurred)
    property real cornerRadius: 8      // bottom corners only
    property real vibrancy: 1.0        // saturation boost of the backdrop

    readonly property bool ready: bridge !== null && bridge.available

    Image {
        id: sharpImage
        visible: false
        cache: false
        smooth: true
        fillMode: Image.Stretch
        anchors.fill: parent
        // "#v" fragment busts the cache without breaking the file engine
        // (query strings after "?" have a history of breaking local file loads)
        source: root.ready ? "file://" + bridge.sharpUrl(root.screenName) + "#v" + bridge.version : ""
    }
    Image {
        id: blurImage
        visible: false
        cache: false
        smooth: true
        fillMode: Image.Stretch
        anchors.fill: parent
        source: root.ready ? "file://" + bridge.blurUrl(root.screenName) + "#v" + bridge.version : ""
    }

    ShaderEffect {
        id: effect
        anchors.fill: parent
        visible: root.ready

        // pre-baked .qsb packages (Qt 6 ShaderEffect takes URLs, not inline
        // GLSL); built by CMake from GlassBar.vert/.frag via qsb
        vertexShader: "GlassBar.vert.qsb"
        fragmentShader: "GlassBar.frag.qsb"

        property var sharpTex: sharpImage
        property var blurTex: blurImage
        property real barWidth: root.width
        property real barHeight: root.height
        property real edge: root.edge
        property real refract: root.refract
        property real dispersion: root.dispersion
        property real blurMix: root.blurMix
        property real tintMix: root.tintMix
        property real highlight: root.highlight
        property real cornerRadius: root.cornerRadius
        property real vibrancy: root.vibrancy
        property color tint: root.tintColor

    }

    // Fallback while the wallpaper pair is not ready (first moments, or a
    // session without a readable wallpaper): the old flat tint.
    Rectangle {
        anchors.fill: parent
        visible: !root.ready
        color: "#12141a"
        opacity: 0.85
    }
}
