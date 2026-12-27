// Puffs, their tones, and the bands of the screen where a cloud may show (regions.h).
struct Puff { float x, y, rx, ry, near, deep, light, rim; }; // for a Run the last two are bits
layout(std430, set = 0, binding = 8) readonly buffer Puffs { Puff puffs[]; };
const int SKY_ROW = 4, FIRE_ROWS = 6, TONE_ROWS = 14;
float tone_row(int row) { return (float(row) + .5) / float(TONE_ROWS); }
