#version 450
// One triangle over the whole glass, behind everything. The moon sits just in front.
#include "world.glsl"
#include "puff.glsl"
layout(constant_id = 0) const int MOON = 0;
layout(location = 0) out vec2 tone; // the CPU blends one colour for each row of the glass
void main() {
  vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2. - 1.;
  if (MOON != 0) {
    vec2 k = vec2(gl_VertexIndex == 1 || gl_VertexIndex == 2, gl_VertexIndex >= 2);
    p = (view.moon.xy + BELOW + (k * 2. - 1.) * (view.moon.z + 1.)) / GLASS * 2. - 1.;
  }
  gl_Position = vec4(p, MOON != 0 ? FAR * 2. : FAR, 1.);
  tone = vec2((p.y * .5 + .5) * (VG_H / 2048.), tone_row(SKY_ROW));
}
