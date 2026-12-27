// The ground's strips, fixed at start, and their samples: screen y and light.
struct Row { float z, before, turn, per_gap, near, more, first, gap, before_first, before_gap, before_last, overlap; };
layout(std140, set = 0, binding = 1) uniform Rows { Row rows[128]; };
layout(set = 0, binding = 2) uniform sampler2D heights;
vec2 sampled(float n) { int i = int(n); return texelFetch(heights, ivec2(i & 1023, i >> 10), 0).xy; }
