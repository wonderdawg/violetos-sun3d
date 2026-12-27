#version 450
// One strip of ground per instance, between its own top edge and the nearer
// strip's, rounded outwards: ground.frag trims it to the pixel.
#include "world.glsl"
#include "ground.glsl"
layout(location = 0) out vec3 at;        // the column, the strip, and pixels below the top edge
layout(location = 1) flat out vec2 near; // depth of the far edge, and what the near edge adds
void main() {
  Row r = rows[gl_InstanceIndex];
  vec2 seen = sampled(float(8192 - 128 + gl_InstanceIndex)); // the rest is hidden: fold it away
  float i = clamp(float(gl_VertexIndex >> 1), seen.x, seen.y), x = i == 0. ? -1. : i * r.gap, low = H;
  if (r.before_gap != 0.) {
    float n = x / r.before_gap, j = clamp(floor(n + .001), 0., r.before_last); // past either end, carry the line on
    float a = sampled(r.before_first + j).x, b = sampled(r.before_first + j + 1.).x;
    low = a + (b - a) * (n - j) + r.overlap; // edges that share no corners overlap instead
  }
  float top = sampled(r.first + i).x;
  if (i == 0.) top += (top - sampled(r.first + 1.).x) * r.per_gap; // the line one pixel to the left
  // Where the nearer strip hides this one, the edges meet instead of crossing: a crossed quad's diagonal would show above the ground.
  float y = (gl_VertexIndex & 1) != 0 ? max(low - .49, top - .51) : top - .51;
  at = vec3((x + .5) / W, (float(gl_InstanceIndex) * 4. + .5) / 512., y - top);
  near = vec2(r.near, r.more);
  // At its nearest point. The depth it really has is ground.frag's.
  gl_Position = vec4(vec2(x, y) * (2. / GLASS) + ((2. * BELOW + 1.) / GLASS - 1.), r.near + r.more, 1.);
}
