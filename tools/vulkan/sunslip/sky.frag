#version 450
precision highp float; precision highp int;
layout(set = 0, binding = 14) uniform mediump sampler2D tones;
layout(location = 0) in vec2 tone;
layout(location = 0) out mediump vec4 colour;
void main() { colour = texture(tones, tone); }
