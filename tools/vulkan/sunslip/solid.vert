#version 450
#include "world.glsl"
layout(std430, set = 0, binding = 6) readonly buffer Quads { float quads[]; };
layout(location = 0) flat out vec4 colour;
void main() {
  int q = (gl_InstanceIndex * 32 + (gl_VertexIndex >> 2)) * 13, k = q + (gl_VertexIndex & 3) * 3;
  gl_Position = place(vec2(quads[k], quads[k + 1]), quads[k + 2]);
  colour = shown(rgb(floatBitsToUint(quads[q + 12])));
}
