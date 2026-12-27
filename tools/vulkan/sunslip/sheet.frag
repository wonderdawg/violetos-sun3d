#version 450
// type.h type(): letters cut from a table of distances to each stroke's centre
// line. Both of the reference's blends are folded into one.
#include "world.glsl"
#include "sheet.glsl"
layout(std430, set = 0, binding = 11) readonly buffer Letters { uint letters[]; };
layout(location = 0) flat in int id;
layout(location = 1) flat in vec4 wash;
layout(location = 0) out vec4 o;                // premultiplied
float part(float x) { return floor(256. * clamp(x, 0., 1.)) * (1. / 256.); }
void main() {
  if (id < 0) { o = wash; return; }
  Sheet s = sheets[id];
  vec3 ink = rgb(s.colour), under = vec3(0);
  float below = 0.;
  float k = s.scale, b = s.stroke;
  vec2 at = clamp(floor((floor(gl_FragCoord.xy) - BELOW - vec2(s.left, s.top)) / k + .5), vec2(0), vec2(92, 112));
  uint n = (s.glyph * 113u + uint(at.y)) * 93u + uint(at.x);
  float d = float((letters[n >> 2] >> ((n & 3u) * 8u)) & 255u) / 15.;
  if (s.kind == 3u) { // the title's twin tracks, with the flat cuts of S, L, I, U and P
    const uint I = 8u, L = 11u, P = 15u, S = 18u, U = 20u;
    if (s.glyph == S && at.y < 31.) d = max(d, at.x - 83.);
    if (s.glyph == S && at.y > 81.) d = max(d, 10. - at.x);
    if (s.glyph == L && at.x > 58.) d = max(d, at.x - 83.);
    if (s.glyph == I || s.glyph == U || (s.glyph == L && at.x < 38.)) d = max(d, 9. - at.y);
    if (s.glyph == I || s.glyph == P) d = max(d, at.y - 103.);
    ink = blend(rgb(0x281726u), ink, (d - 1.44) * k + .49);
    under = rgb(0x221a2au);
    below = part((b + 2.55 - d) * k + .46);
  } else if (s.kind == 2u) {
    under = rgb(0xfff7e8u);
    below = part(clamp((b - d) * k + s.amount, 0., 1.) * .84);
  }
  float cover = part((b - d) * k + .57);
  o = vec4(max((under * below * (1. - cover) + ink * cover) * (1. / 255.) - DOWN, 0.), 1. - (1. - below) * (1. - cover));
}
