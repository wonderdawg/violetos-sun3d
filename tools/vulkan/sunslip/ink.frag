#version 450
precision highp float; precision highp int;
#include "world.glsl"
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec2 shape;
layout(location = 2) flat in vec4 colour;
layout(location = 0) out highp vec4 o; // premultiplied; 16 bits would lose DOWN
void main() {
  float d = at.x - shape.x * clamp(at.y, 0., 1.);
  float a = floor(256. * clamp(shape.y - abs(d), 0., 1.) * colour.a) * (1. / 256.);
  o = vec4(max(vec3(colour.rgb) * a - DOWN, 0.), a);
}
