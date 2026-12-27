// Shared layouts (regions.h) and the reference's colour arithmetic (maths.h).
const float TAU = 6.28318530718, PI = 3.14159265359;
const float H = 1528, W = 720; // rows count from below the status icons: the glass begins at -VG_SAFE_TOP
const float DEEP = 1. / 8.;   // 1/distance to depth: the camera's nearest point is 0.15 m
const float FAR = 1e-7;       // untouched depth, behind everything but the sky
layout(set = 0, binding = 0) uniform View {
  vec3 cam; float focus;
  vec2 look, axis;
  float hz, twist, cx, ink_width;
  vec4 moon;
  float moon_rise;
} view;

// Colours are 0..255 and blends round down, as in the reference's integers.
#define rgb(c) vec3(((c) >> 16) & 255u, ((c) >> 8) & 255u, (c) & 255u)
uint pack(vec3 c) { uvec3 u = uvec3(c); return u.r << 16 | u.g << 8 | u.b; }
vec3 blend(vec3 a, vec3 b, float f) { return a + floor((b - a) * floor(256. * clamp(f, 0., 1.)) * (1. / 256.)); }
// The same rounding for a colour the GPU blends in: it rounds to nearest, so start half a step low.
const float DOWN = .498 / 255.;
vec4 shown(vec3 c) { return vec4(c * (1. / 255.), 1.); }
float ease(float x) { x = clamp(x, 0., 1.); return x * x * (3. - 2. * x); }
float ramp(float a, float b, float x) { return ease((x - a) / (b - a)); }
// Pixel centres sit at whole numbers in the reference and at halves here.
const vec2 GLASS = vec2(W, VG_H), BELOW = vec2(0., VG_SAFE_TOP);
vec4 place(vec2 at, float near) { return vec4((at + (BELOW + .5)) / GLASS * 2. - 1., near * DEEP, 1.); }
float rnd(float x) { return floor(x + .5); }
