#version 450
precision highp float; precision highp int;
#include "world.glsl"
layout(set = 0, binding = 12) uniform highp sampler2D steps; // 1 / pixels to the ridge below; negative: inked
// Four rows a strip: its own colour, that of the ridge below it, and its top two rows of pixels where they are inked.
layout(set = 0, binding = 13) uniform highp sampler2D dyes; // DOWN needs all its bits
layout(location = 0) in vec3 at;
layout(location = 1) flat in vec2 near;
layout(location = 0) out highp vec4 colour; // 16 bits would lose DOWN and darken 107 of the 256 levels by a step
void main() {
  float s = texture(steps, at.xy).x;
  // land() stretches a strip over the rows that show above the ridge below it. Rows past
  // that ridge stay just behind the strip in front, so nothing is trimmed or discarded.
  // No depth_less promise here: with it the phone rejects the shadows drawn over a strip.
  float a = min(max(at.z, 0.) * abs(s), .9999), row = s < 0. && at.z <= 1.5 ? at.z <= .5 ? 2. : 3. : a;
  gl_FragDepth = near.x + near.y * a;
  colour = vec4(texture(dyes, vec2(at.x, at.y + row * (1. / 512.))).rgb - DOWN, 1.);
}
