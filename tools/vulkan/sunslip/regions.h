/* What the CPU sends each frame. The shaders read the same layouts (world.glsl). */
#pragma once
#include "../game-kit/vg.h"
enum { R_VIEW, R_ROWS, R_HEIGHTS, R_SHADES, R_LETTERS, R_QUADS, R_INKS, R_PUFFS, R_TONES, R_GAS, R_SHEETS, R_ROCK, R_COUNT };
/* Index patterns, fixed at start. Each instance draws a batch of quads. */
enum { BATCH = 32 };
enum { D_SOLID, D_GROUND, D_CLOUD = D_GROUND + 4, D_CLOUD_LOW, D_FIRE, D_BALL, D_GAS, D_MOON, D_SKY, D_INK, D_INK_EDGE, D_SHADOW, D_INK2, D_INK2_EDGE, D_SHEET, D_COUNT };
enum { ROWS = 128, SAMPLES = 8192, QUADS = 32768, INKS = 20480, PUFFS = 1024, RUNS = 6144, GAS = 4096, SHEETS = 512, SHADOWS = 4096, LETTERS = 39 * 113 * 93 };
typedef struct {
  float cam[3], focus;
  float look[2], axis[2];          /* x and z; both are level */
  float hz, twist, cx, ink_width;
  float moon[4];                   /* centre x, y, radius, drift; radius 0 = below the horizon */
  float moon_rise, pad[3];
} View;
/* One strip of ground across the screen, z metres ahead. Fixed. */
typedef struct {
  float z, before, turn, per_gap;  /* this strip and the one nearer; how fast 1/distance grows down it; 1/gap */
  float near, more;                /* depth of the far edge, and what the near edge adds */
  float first, gap;                /* where its samples start, pixels between them */
  float before_first, before_gap, before_last, overlap; /* the nearer strip's samples */
} Row;
enum { SHADES = 576, SHADE_0 = 256 }; /* each strip's colours, from darkest to lightest */
enum { ACROSS = 1024 };                /* texels in a row of the heights and the ink */
typedef struct { float p[4][3]; uint32_t colour; } Quad;        /* screen x, y and 1/distance */
/* A line as raster.h line() walks it: x is the longer way, and each end reaches half a pixel past its last pixel. */
typedef struct {
  float y[2], z[2];
  int16_t x[2];
  uint16_t t[2];                   /* halves: place along the line at each end, from its own end */
  uint16_t outer, inner;           /* halves: half widths of the edge and the solid middle; inner's sign: x and y swapped */
  uint32_t colour;                 /* opacity in the top byte */
} Ink;
typedef struct {
  float x, y, rx, ry, near, deep;  /* centre, radii, 1/distance and how far the front bulges */
  float light, rim;                /* rim: thickness of a flat ball's edge */
} Puff;
/* The part of one cloud puff in a band of the screen where something may show. Kept after the puffs. */
typedef struct { float x, y, rx, ry, near, deep; int16_t left, right; uint8_t band, bands, light, pad; } Run;
enum { TILE = 8 };                     /* pixels in a band */
/* Tones: rows for the clouds by light, one for the sky by row of the glass, one for fire's tone by light, then 16 colours for each puff of fire and each ball. */
enum { TONES = 2048, SKY_ROW = 4, STEP_ROW, FIRE_ROWS, TONE_ROWS = FIRE_ROWS + PUFFS * 16 / TONES, CLOUD_SCALE = 400 };
typedef struct { float x, y, z, along, across, curl, shock, pad; } Gas;
typedef struct { float left, top, scale, stroke; uint32_t colour, kind, glyph; float amount; } Sheet;
enum { SHEET_WASH, SHEET_PLAIN, SHEET_BORDER, SHEET_SPLIT };
