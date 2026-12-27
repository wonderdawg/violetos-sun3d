#version 450
precision highp float; precision highp int;
// planet.h nimbus() for fire and smoke: as cloud.frag, with an outline and hatching.
layout(set = 0, binding = 14) uniform mediump sampler2D tones;
layout(location = 0) in vec3 at;
layout(location = 1) flat in vec4 shape;
layout(location = 2) flat in vec4 more;
layout(location = 0) out mediump vec4 colour;
void main() {
  float clip = 1. - at.y * at.y, side = max(abs(at.x) - shape.z, 0.), q = max(clip - at.x * at.x, 0.), h = sqrt(q);
  gl_FragDepth = clip >= side * side ? shape.x + shape.y * h : 0.;
  float d = at.z + .22 * h, tone = floor(texture(tones, vec2((d + 1.2) * (400. / 2048.), 5.5 / 14.)).r * 255. + .5);
  if (q < more.x) tone += 8.; // outlined
  else if (d < -.38 && q < more.y) {
    float n = (gl_FragCoord.x + 2. * (gl_FragCoord.y - VG_SAFE_TOP) - 1.5) * (1. / 7.);
    if (fract(n + .01) < .1) tone = 7.;
  }
  colour = texture(tones, vec2((more.z + tone) * (1. / 2048.), shape.w));
}
