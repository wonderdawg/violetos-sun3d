struct Sheet { float left, top, scale, stroke; uint colour, kind, glyph; float amount; };
layout(std430, set = 0, binding = 10) readonly buffer Sheets { Sheet sheets[]; };
