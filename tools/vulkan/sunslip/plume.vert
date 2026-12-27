#version 450
#include "world.glsl"
struct Gas { float x, y, z, along, across, curl, shock, pad; };
layout(std430, set = 0, binding = 9) readonly buffer Gases { Gas gases[]; };
layout(location = 0) out vec4 flow;
void main() {
  Gas g = gases[gl_InstanceIndex * 128 + gl_VertexIndex];
  gl_Position = place(vec2(g.x, g.y), g.z);
  flow = vec4(g.along, g.across, g.curl, g.shock);
}
