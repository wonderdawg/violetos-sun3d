#version 450
precision highp float; precision highp int;
// planet.h nimbus() for the clouds: a shaded sphere with a rounded depth.
// Outside the shape the depth falls behind everything, so nothing is discarded.
// No depth_less promise: on the phone it hid later shapes.
// land() paints over the clouds whatever their distance, and some are nearer than its last
// ridges. LOW: a band that reaches the skyline. Below it the cloud stays behind all ground.
layout(constant_id = 0) const int LOW = 0;
layout(set = 0, binding = 12) uniform highp sampler2D steps;
layout(set = 0, binding = 14) uniform mediump sampler2D tones;
layout(location = 0) in vec3 at;
layout(location = 1) flat in vec4 shape;
layout(location = 0) out mediump vec4 colour;
void main() {
  float clip = 1. - at.y * at.y, side = max(abs(at.x) - shape.z, 0.), h = sqrt(max(clip - at.x * at.x, 0.));
  gl_FragDepth = clip >= side * side ? shape.x + shape.y * h : 0.;
  if (LOW != 0 && gl_FragCoord.y > texelFetch(steps, ivec2(gl_FragCoord.x, 127), 0).x) gl_FragDepth *= 1. / 64.;
  colour = texture(tones, vec2(at.z + h * (.4 * 400. / 2048.), at.y < -.06 ? shape.w + 1. / 14. : shape.w));
}
