#version 450
// The bands of one cloud puff that nothing solid hides.
#include "world.glsl"
#include "puff.glsl"
layout(location = 0) out vec3 at;           // place on the unit disc, and the tone there without its bulge
layout(location = 1) flat out vec4 shape;   // depth of the rim, depth of the bulge, half a pixel, row of tones
void main() {
  Puff p = puffs[1024 + gl_InstanceIndex * 32 + (gl_VertexIndex >> 2)];
  int v = gl_VertexIndex & 3, span = floatBitsToInt(p.light), rest = floatBitsToInt(p.rim), band = rest & 255;
  vec2 corner = vec2(v == 0 || v == 3 ? (span << 16) >> 16 : span >> 16, (v < 2 ? band : band + ((rest >> 8) & 255)) * 8) - .5 - BELOW;
  gl_Position = place(corner, p.near + p.deep);
  at.xy = (corner - vec2(p.x, p.y)) * vec2(1., -1.) / vec2(p.rx, p.ry);
  bool far = (rest & 0x10000) != 0;
  at.z = (dot(at.xy, vec2(.26, .93)) + .44 * (far ? .44 : .05) + 1.2) * (400. / 2048.);
  shape = vec4(p.near * DEEP, p.deep * DEEP, .5 / p.rx, tone_row(far ? 0 : 2));
}
