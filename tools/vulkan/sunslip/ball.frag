#version 450
precision highp float; precision highp int;
// raster.h ball(): a flat disc with a rim.
layout(set = 0, binding = 14) uniform mediump sampler2D tones;
layout(location = 0) in vec3 at;
layout(location = 1) flat in vec4 shape;
layout(location = 2) flat in vec4 more;
layout(location = 0) out mediump vec4 colour;
void main() {
  float clip = 1. - at.y * at.y, side = max(abs(at.x) - shape.z, 0.);
  gl_FragDepth = clip >= side * side ? shape.x : 0.;
  float rim = at.x * at.x >= max(more.x - at.y * at.y, 0.) ? 1. : 0.;
  colour = texture(tones, vec2((more.z + rim) * (1. / 2048.), shape.w));
}
