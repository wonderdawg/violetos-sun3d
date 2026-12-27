#version 450
// One letter, or one wash over the whole glass.
#include "world.glsl"
#include "sheet.glsl"
layout(location = 0) flat out int id;    // -1: a wash
layout(location = 1) flat out vec4 wash; // its colour, premultiplied
void main() {
  id = gl_InstanceIndex * 32 + (gl_VertexIndex >> 2);
  Sheet s = sheets[id];
  int v = gl_VertexIndex & 3;
  vec2 lo = -BELOW, hi = vec2(W, H);
  if (s.kind != 0u) {
    lo = vec2(rnd(s.left), rnd(s.top));
    hi = vec2(rnd(s.left + 92. * s.scale), rnd(s.top + 112. * s.scale));
  } else if (s.amount <= 0.) hi = lo;
  wash = vec4(max(rgb(s.colour) * (s.amount / 255.) - DOWN, 0.), s.amount);
  if (s.kind == 0u) id = -1;
  gl_Position = vec4((vec2(v == 0 || v == 3 ? lo.x : hi.x, v < 2 ? lo.y : hi.y) + BELOW) / GLASS * 2. - 1., 0., 1.);
}
