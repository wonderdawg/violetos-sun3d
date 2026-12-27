#version 450
// An eight-sided cover for one puff of fire or one ball, at the depth of its nearest point.
#include "world.glsl"
#include "puff.glsl"
layout(constant_id = 0) const int BALL = 0;
layout(location = 0) out vec3 at;           // place on the unit disc, and the light there without its bulge
layout(location = 1) flat out vec4 shape;   // depth of the rim, depth of the bulge, half a pixel, row of tones
layout(location = 2) flat out vec4 more;    // fire: outline, hatching, first tone. ball: hole, -, first tone
void main() {
  Puff p = puffs[gl_InstanceIndex];
  float a = (float(gl_VertexIndex) + .5) * TAU / 8.;
  vec2 corner = vec2(cos(a), sin(a)) * 1.0824 * (vec2(p.rx, p.ry) + 1.);
  gl_Position = place(vec2(p.x, p.y) + corner, p.near + p.deep);
  at.xy = corner * vec2(1., -1.) / vec2(p.rx, p.ry);
  at.z = dot(at.xy, vec2(.26, .54)) + .44 * p.light;
  shape = vec4(p.near * DEEP, p.deep * DEEP, .5 / p.rx, tone_row(FIRE_ROWS + (gl_InstanceIndex >> 7)));
  float hole = max(0., 1. - p.rim / min(p.rx, p.ry));
  more = vec4(BALL == 0 ? 1.36 * view.ink_width / p.rx : p.rim > 0. ? hole * hole : 9., .22, float(gl_InstanceIndex & 127) * 16. + .5, 0.);
}
