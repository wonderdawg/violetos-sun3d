#version 450
// raster.h line(). One strip per line for its solid middle, which hides what is
// behind it, or two for its soft edges, which must not. No pixel is discarded.
#include "world.glsl"
layout(set = 0, binding = 7) uniform highp usampler2D inks; // Ink in regions.h
layout(constant_id = 0) const int EDGE = 0;
layout(location = 0) out vec2 at;                   // distance from the axis, place along it
layout(location = 1) flat out vec2 shape;           // rise over the length, outer half width
layout(location = 2) flat out vec4 colour;
void main() {
  int n = gl_InstanceIndex * 32 + (gl_VertexIndex >> (EDGE != 0 ? 3 : 2)), v = gl_VertexIndex & 3;
  ivec2 texel = ivec2((n & 511) * 2, n >> 9);
  uvec4 ends = texelFetch(inks, texel, 0), rest = texelFetch(inks, texel + ivec2(1, 0), 0);
  bool far = v >= 2, wide = EDGE != 0 && v != 0 && v != 3;
  vec2 along = unpackHalf2x16(rest.y), width = unpackHalf2x16(rest.z);
  along.y += 1.;
  float a = uintBitsToFloat(ends.x), b = uintBitsToFloat(ends.y), t = far ? along.y : along.x;
  float side = wide ? width.x : abs(width.y);
  if (EDGE != 0 ? (gl_VertexIndex & 4) == 0 : v == 0 || v == 3) side = -side;
  float x = float(int(far ? rest.x : rest.x << 16) >> 16), y = (far ? b : a) + side, rise = (b - a) / (along.y - along.x);
  at = vec2(side + rise * t, t);
  shape = vec2(rise, width.x);
  colour = unpackUnorm4x8(rest.w).bgra;
  y += .5;
  gl_Position = vec4(((int(rest.z) < 0 ? vec2(y, x) : vec2(x, y)) + BELOW) * (2. / GLASS) - 1., uintBitsToFloat(far ? ends.w : ends.z) * DEEP, 1.);
}
