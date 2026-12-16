// Liquid-glass bar backdrop, ported from atrium-desktop's glass.hlsl recipe:
// one rounded-rect SDF drives refraction (SDF-gradient normal x circular
// lens profile inside the edge band), chromatic dispersion (per-channel
// offset), rim specular lit from the top, a top sheen, vibrancy and tint.
// Blur comes from a pre-baked texture (WallpaperGlass renders it offscreen),
// so the shader stays plain texture sampling — no textureLod/fwidth.
//
// Uniform member names match the QML properties of GlassBar.qml; ShaderEffect
// feeds them by name. Bake at configure time with qsb into GlassBar.frag.qsb.

#version 440

layout(location = 0) in highp vec2 qt_UV;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf
{
    highp mat4 qt_Matrix;
    highp float qt_Opacity;
    highp float barWidth;
    highp float barHeight;
    highp float edge;
    highp float refract;
    highp float dispersion;
    highp float blurMix;
    highp float tintMix;
    highp float highlight;
    highp float cornerRadius;
    highp float vibrancy;
    highp vec4 tint;
};

layout(binding = 1) uniform highp sampler2D sharpTex;
layout(binding = 2) uniform highp sampler2D blurTex;

float sdBar(highp vec2 px, highp vec2 b, highp float r)
{
    // y grows downward; round only the bottom corners
    highp float rr = px.y > 0.0 ? r : 0.0;
    highp vec2 q = abs(px) - b + vec2(rr, rr);
    return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - rr;
}

highp vec2 sdfNormal(highp vec2 px, highp vec2 b, highp float r)
{
    const highp float e = 0.75;
    highp float dx = sdBar(px + vec2(e, 0.0), b, r) - sdBar(px - vec2(e, 0.0), b, r);
    highp float dy = sdBar(px + vec2(0.0, e), b, r) - sdBar(px - vec2(0.0, e), b, r);
    return normalize(vec2(dx, dy));
}

void main()
{
    highp vec2 size = vec2(barWidth, barHeight);
    highp vec2 px = qt_UV * size - size * 0.5; // centered, y down
    highp vec2 b = size * 0.5 - vec2(0.5);     // half-pixel AA inset
    highp float d = sdBar(px, b, cornerRadius);
    highp float cov = clamp(0.5 - d, 0.0, 1.0);
    highp float depth = -d;                    // 0 at the rim

    // refraction: circular lens profile inside the edge band
    highp float tl = clamp(depth / edge, 0.0, 1.0);
    highp float lens = sqrt(1.0 - tl * tl);
    highp vec2 n = sdfNormal(px, b, cornerRadius);
    highp vec2 off = -n * refract * lens;

    highp vec2 uvPx = qt_UV * size;
    highp vec2 base = clamp(uvPx + off, vec2(0.5), size - vec2(0.5)) / size;

    // chromatic dispersion on the sharp sample
    highp vec3 sharp;
    sharp.r = texture(sharpTex, (uvPx + off * (1.0 + dispersion)) / size).r;
    sharp.g = texture(sharpTex, base).g;
    sharp.b = texture(sharpTex, (uvPx + off * (1.0 - dispersion)) / size).b;

    highp vec3 blurred = texture(blurTex, base).rgb;
    highp vec3 col = mix(blurred, sharp, clamp(blurMix + lens * 0.85, 0.0, 1.0));

    // vibrancy: saturate + slight gain on bright backdrops (atrium)
    highp float luma = dot(col, vec3(0.299, 0.587, 0.114));
    highp float hgt = clamp((luma - 0.42) * 3.0, 0.0, 1.0);
    col = mix(vec3(luma), col, 1.0 + 0.22 * hgt * vibrancy);
    col *= 1.0 + 0.04 * hgt * vibrancy;

    // tint toward the configured background color, readability floor
    col = mix(col, tint.rgb, tintMix);

    // rim specular, lit from the top edge (y down => light dir (-0.6, 0.8))
    highp vec2 lightDir = normalize(vec2(-0.6, 0.8));
    highp float lit = 0.5 + 0.5 * dot(n, lightDir);
    highp float rim = exp(-depth / 1.4);
    col += highlight * rim * (0.18 + 0.60 * lit);

    // top sheen
    col += vec3(0.035) * pow(1.0 - qt_UV.y, 2.0);

    // Qt Quick expects premultiplied alpha
    fragColor = vec4(col * cov * qt_Opacity, cov * qt_Opacity);
}
