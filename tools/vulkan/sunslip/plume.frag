#version 450
// vapor.h plume(): five bands of gas, by distance from the bent axis.
#include "world.glsl"
layout(location = 0) in vec4 flow;
layout(location = 0) out vec4 colour;
void main() {
  float t = flow.x, b = flow.y, curl = flow.z, shock = flow.w;
  uint c = b < .73 - .71 * t * t + shock + .09 * curl && t < .818 + curl * .07 ? 0xfffff9u :
           b < .84 - .68 * t * t + shock ? 0x8dfaffu : b < .928 - .29 * t ? 0x23ceffu : b < 1. ? 0x157effu : 0x244af7u;
  colour = shown(rgb(c));
}
