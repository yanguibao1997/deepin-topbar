#version 440

layout(location = 0) in highp vec4 qt_Vertex;
layout(location = 1) in highp vec2 qt_MultiTexCoord0;
layout(location = 0) out highp vec2 qt_UV;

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

void main()
{
    qt_UV = qt_MultiTexCoord0;
    gl_Position = qt_Matrix * qt_Vertex;
}
