#include "regions.h"
#define PAGE(n) (((n) + 4095u) & ~4095u)
enum {
  O_VIEW = 0, O_ROWS = 4096, O_HEIGHTS = O_ROWS + PAGE(ROWS * sizeof(Row)), O_SHADES = O_HEIGHTS + PAGE(SAMPLES * 8),
  O_LETTERS = O_SHADES + PAGE(SHADES * ROWS * 4), O_QUADS = O_LETTERS + PAGE(LETTERS + 3), O_INKS = O_QUADS + PAGE(QUADS * sizeof(Quad)),
  O_PUFFS = O_INKS + PAGE(INKS * sizeof(Ink)), O_TONES = O_PUFFS + PAGE(PUFFS * sizeof(Puff) + RUNS * sizeof(Run)), O_GAS = O_TONES + PAGE(TONES * TONE_ROWS * 4),
  O_SHEETS = O_GAS + PAGE(GAS * 4 * sizeof(Gas)), O_ROCK = O_SHEETS + PAGE(SHEETS * sizeof(Sheet))
};
#define BUFFER(name, at, size) {name, VG_STORAGE, at, (size), 0, 0, 0}
#define PICTURE(name, at, w, h, texel, format) {name, VG_IMAGE, at, PAGE((w) * (h) * (texel)), w, h, format}
const VgRegion vg_regions[] = {
    [R_VIEW] = {"view", VG_UNIFORMS, O_VIEW, sizeof(View), 0, 0, 0},
    [R_ROWS] = {"ground rows", VG_UNIFORMS, O_ROWS, ROWS * sizeof(Row), 0, 0, 0},
    [R_HEIGHTS] = PICTURE("ground heights", O_HEIGHTS, ACROSS, SAMPLES / ACROSS, 8, VK_FORMAT_R32G32_SFLOAT),
    [R_SHADES] = PICTURE("ground colours", O_SHADES, SHADES, ROWS, 4, VK_FORMAT_B8G8R8A8_UNORM),
    [R_LETTERS] = BUFFER("letters", O_LETTERS, (LETTERS + 3) & ~3),
    [R_QUADS] = BUFFER("quads", O_QUADS, QUADS * sizeof(Quad)),
    [R_INKS] = PICTURE("ink lines", O_INKS, ACROSS, INKS * 2 / ACROSS, 16, VK_FORMAT_R32G32B32A32_UINT),
    [R_PUFFS] = BUFFER("puffs", O_PUFFS, PUFFS * sizeof(Puff) + RUNS * sizeof(Run)),
    [R_TONES] = PICTURE("puff tones", O_TONES, TONES, TONE_ROWS, 4, VK_FORMAT_B8G8R8A8_UNORM),
    [R_GAS] = BUFFER("exhaust", O_GAS, GAS * 4 * sizeof(Gas)),
    [R_SHEETS] = BUFFER("letters on screen", O_SHEETS, SHEETS * sizeof(Sheet)),
    [R_ROCK] = PICTURE("moon rock", O_ROCK, 256, 256, 2, VK_FORMAT_R16_SNORM),
};
const unsigned vg_region_count = R_COUNT;
