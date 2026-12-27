#version 450
precision highp float; precision highp int;
// planet.h satellite(): a sunlit disc of drifting rock, over the sky it covers.
#include "world.glsl"
layout(set = 0, binding = 14) uniform mediump sampler2D tones;
layout(location = 0) in vec2 tone;
layout(set = 0, binding = 15) uniform highp sampler2D rock; // maths.h noise() at whole numbers
layout(location = 0) out mediump vec4 colour;
float noise(vec2 p) { vec2 i = floor(p), f = p - i; return texture(rock, (i + f * f * (3. - 2. * f) + .5) * (1. / 256.)).x; }
void main() {
  vec2 at = floor(gl_FragCoord.xy) - BELOW;
  float r = view.moon.z, u = (at.x - view.moon.x) / r, h = (view.moon.y - at.y) / r, q = 1. - u * u - h * h;
  vec3 c = floor(texture(tones, tone).rgb * 255. + .5);
  if (q > 0.) {
    float z = sqrt(q), light = .65 * u + .42 * h + .58 * z;
    vec2 p = vec2(u + z * view.moon.w, h + .31 * u);
    float shade = light + .18 * (noise(p * vec2(4., 7.)) + .4 * noise(p * vec2(16., 28.)) + .22 * noise(p * vec2(52., 63.)));
    uint dye = shade < -.15 ? 0xb47186u : shade < .04 ? 0xe58186u : shade < .43 ? 0xff8983u : shade < .82 ? 0xffafa0u : 0xffc7a3u;
    if (z < .18) dye = light > 0. ? 0xffe5bdu : 0x774660u;
    c = blend(c, rgb(dye), view.moon_rise * clamp(q * r * .61, 0., 1.));
  }
  colour = shown(c);
}
