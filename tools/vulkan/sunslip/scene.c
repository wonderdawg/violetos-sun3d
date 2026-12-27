/* Every shape, shade and place comes from the reference's own scene code,
 * compiled here unchanged. This file stands in for its pixel loops: it writes
 * the same faces, lines, puffs and letters as data for the GPU.
 * Row 0 is the reference's first row, below the status icons; the scene goes on above it to row -UP. */
#include "scene.h"
#include "regions.h"
#include "addresses.h"
#include <stdlib.h>
#include <string.h>
#include "engine.c"

SceneStats scene_stats;
enum { UP = VG_SAFE_TOP };
static float lift = 1;
static Quad quads[QUADS], shadows[SHADOWS];
typedef struct { float a[3], b[3], width; U colour; } Stroke; /* opacity in the top byte */
static Stroke inks[INKS]; /* pack_ink() makes the GPU's */
static Puff *puffs;
static U *tones;
static Gas *gases;
static Sheet *sheets;
#define ROOM(n, most) (scene_stats.n < (most) || (scene_stats.full = 1, 0))

static int off_screen(const P *p, int n) {
  float x0 = p->x, x1 = x0, y0 = p->y, y1 = y0;
  for (int i = 1; i < n; i++) { x0 = min(x0, p[i].x); x1 = max(x1, p[i].x); y0 = min(y0, p[i].y); y1 = max(y1, p[i].y); }
  return x0 > W || x1 < 0 || y0 >= H || y1 < -UP;
}
/* Where solid things surely stand in front: for each 8 x 8 tile, the 1/distance nothing behind can pass.
 * The clouds, drawn last of the solid things and mostly hidden, then cover only pixels that may show. */
enum { TILES_X = VG_W / TILE, TILES_Y = VG_H / TILE };
static float front[TILES_Y][TILES_X]; /* from the top of the glass */
static void hide_span(int row, float left, float right, float z) {
  int c = max(0, -fl(-(left + .05f) / TILE)), end = min(TILES_X, fl((right + .95f) / TILE));
  for (; c < end; c++) front[row][c] = max(front[row][c], z);
}
static void hide_convex(const P *p, int n) {
  float top = p->y, end = top, z = p->z, turn = 0;
  loop(i, n) {
    P a = p[i], b = p[(i + 1) % n], c = p[(i + 2) % n];
    float t = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
    if (t * turn < 0) {
      if (n == 3) return; /* edge-on: rounding alone sets the signs, and it hides nothing */
      hide_convex((P[]){p[0], p[1], p[2]}, 3); hide_convex((P[]){p[2], p[3], p[0]}, 3);
      return;
    }
    if (t != 0) turn = t;
    top = min(top, a.y); end = max(end, a.y); z = min(z, a.z);
  }
  for (int row = max(0, -fl(-(top + UP) / TILE)); row < TILES_Y && row * TILE - UP + TILE - 1 < end; row++) {
    float left = 0, right = W; /* what the shape spans at both the first and the last line of the tiles */
    loop(k, 2) {
      float y = row * TILE - UP + k * (TILE - 1), l = W, r = 0;
      loop(i, n) {
        P a = p[i], b = p[(i + 1) % n];
        if (min(a.y, b.y) > y || max(a.y, b.y) < y || a.y == b.y) continue;
        float x = a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
        l = min(l, x); r = max(r, x);
      }
      left = max(left, l); right = min(right, r);
    }
    hide_span(row, left, right, z);
  }
}
/* Is everything in this box, at most this near, behind something solid? Says no to boxes too large to be worth asking. */
static int hidden(float x0, float y0, float x1, float y1, float z) {
  if (max(x0, 0) > min(x1, W - 1) || max(y0, -UP) > min(y1, H - 1)) return 1;
  int l = (int)max(x0, 0) / TILE, r = (int)min(x1, W - 1) / TILE, t = (int)(max(y0, -UP) + UP) / TILE, b = (int)(min(y1, H - 1) + UP) / TILE;
  if ((r - l + 1) * (b - t + 1) > 64) return 0;
  for (; t <= b; t++) for (int c = l; c <= r; c++) if (front[t][c] <= z) return 0;
  return 1;
}
static void put_quad(P a, P b, P c, P d, U ink) {
  if (off_screen((P[]){a, b, c, d}, 4)) return;
  float wide = max(max(a.x, b.x), max(c.x, d.x)) - min(min(a.x, b.x), min(c.x, d.x)), high = max(max(a.y, b.y), max(c.y, d.y)) - min(min(a.y, b.y), min(c.y, d.y));
  if (!shading && wide >= TILE && high >= TILE) hide_convex((P[]){a, b, c, d}, c.x == d.x && c.y == d.y ? 3 : 4);
  Quad q = {{{a.x, a.y, a.z * lift}, {b.x, b.y, b.z * lift}, {c.x, c.y, c.z * lift}, {d.x, d.y, d.z * lift}}, ink};
  if (shading) { if (ROOM(shadows, SHADOWS)) shadows[scene_stats.shadows++] = q; }
  else if (ROOM(quads, QUADS)) quads[scene_stats.quads++] = q;
}

/* Some details lie in the plane of the face below them, and in the reference the
 * rounding of its own pixel loop decides where they show. Run that loop's depth
 * for just the detail and the last two faces, and keep the pixels it would keep. */
typedef struct { P at[3]; } Corners;
static P under[2][4]; /* the last two whole faces, for a detail to lie on */
static int turn;
#define TRIANGLE(q, half) (q)[(half) * 2], (q)[(half) * 2 + 1], (q)[(half) * 2 ^ 2] /* fill(a,b,c); fill(c,d,a) */
#define UNDER(k) TRIANGLE(under[(k) / 2], (k) % 2)
typedef struct { int lo, hi; float z, dz; } Span;
static Corners by_height(P a, P b, P c) { /* the order raster.h fill() uses */
  if (a.y > b.y) { P q = a; a = b; b = q; }
  if (b.y > c.y) { P q = c; c = b; b = q; }
  if (a.y > b.y) { P q = b; b = a; a = q; }
  return (Corners){{a, b, c}};
}
static int span(const Corners *t, int y, Span *s) { /* one row of fill(), to the bit */
  _Pragma("clang fp reassociate(off)")
  P a = t->at[0], b = t->at[1], c = t->at[2];
  if (y < -fl(-a.y) || y >= -fl(-c.y) || c.y - a.y < .001f) return 0;
  int h = y >= -fl(-b.y);
  P l = h ? b : a, r = h ? c : b;
  if (r.y - l.y < .0001f) return 0;
  float m = 1 / (c.y - a.y), n = 1 / (r.y - l.y);
  float i = (y - a.y) * m, j = (y - l.y) * n, x0 = mix(a.x, c.x, i), x1 = mix(l.x, r.x, j), z0 = mix(a.z, c.z, i), z1 = mix(l.z, r.z, j);
  if (x1 < x0) { float q = x1; x1 = x0; x0 = q; q = z1; z1 = z0; z0 = q; }
  s->lo = max(0, -fl(-x0)); s->hi = min(W - 1, fl(x1));
  s->dz = (z1 - z0) / max(x1 - x0, .0001f);
  s->z = z0 + (s->lo - x0) * s->dz;
  return s->lo <= s->hi;
}
static void put_run(int x0, int x1, int y, float z0, float z1, U ink) {
  float l = x0 - .5f, r = x1 + .5f;
  put_quad((P){l, y - .5f, z0}, (P){r, y - .5f, z1}, (P){r, y + .5f, z1}, (P){l, y + .5f, z0}, ink);
}
static int put_runs(const Corners *t, U ink) { /* returns how many pixels stay hidden */
  _Pragma("clang fp reassociate(off)") /* depth is summed pixel by pixel; keep every rounding */
  static float below[MAXW];
  int hidden = 0, end = min(H, -fl(-t->at[2].y));
  Corners faces[4];
  loop(k, 4) faces[k] = by_height(UNDER(k));
  for (int y = max(-UP, -fl(-t->at[0].y)); y < end; y++) {
    Span s, u;
    if (!span(t, y, &s)) continue;
    memset(below + s.lo, 0, (size_t)(s.hi - s.lo + 1) * sizeof *below);
    loop(k, 4) if (span(&faces[k], y, &u) && u.lo <= s.hi && u.hi >= s.lo) {
      /* How far in front the face is at both ends, against the most rounding can add up to. */
      float l = u.z + (s.lo - u.lo) * u.dz - s.z, r = l + (s.hi - s.lo) * (u.dz - s.dz), most = (s.hi - u.lo + 8) * 1.2e-7f * max(s.z, u.z);
      if (max(l, r) < -most) continue;
      if (min(l, r) > most) { for (int x = max(u.lo, s.lo); x <= min(u.hi, s.hi); x++) below[x] = 1e9f; continue; }
      float z = u.z;
      for (int x = u.lo; x <= min(u.hi, s.hi); x++, z += u.dz) if (x >= s.lo) below[x] = max(below[x], z);
    }
    int from = -1;
    float z = s.z, first = 0;
    for (int x = s.lo; x <= s.hi; x++, z += s.dz) {
      int shows = z >= below[x];
      hidden += !shows;
      if (shows && from < 0) { from = x; first = z; }
      if (from >= 0 && (!shows || x == s.hi)) { put_run(from, shows ? x : x - 1, y, first - .5f * s.dz, (shows ? z : z - s.dz) + .5f * s.dz, ink); from = -1; }
    }
  }
  return hidden;
}
/* Does the detail share a plane with a face below it? If not, the GPU's depth test settles it. */
static int coplanar(const P *p) {
  loop(k, 4) {
    P t[] = {UNDER(k)}, a = t[0], b = t[1], c = t[2];
    float ux = b.x - a.x, uy = b.y - a.y, vx = c.x - a.x, vy = c.y - a.y, area = ux * vy - uy * vx;
    if (absf(area) < .01f) continue;
    float zx = ((b.z - a.z) * vy - (c.z - a.z) * uy) / area, zy = ((c.z - a.z) * ux - (b.z - a.z) * vx) / area, off = 0;
    loop(i, 3) off = max(off, absf(a.z + (p[i].x - a.x) * zx + (p[i].y - a.y) * zy - p[i].z));
    if (off < 3e-5f * p->z) return 1;
  }
  return 0;
}
static void put_detail(P a, P b, P c, P d, U ink) {
  if (off_screen((P[]){a, b, c, d}, 4)) return;
  P q[] = {a, b, c, d};
  loop(i, 2) {
    P p[] = {TRIANGLE(q, i)};
    unsigned start = scene_stats.quads;
    int same = coplanar(p);
    lift = same ? RAISED : 1;
    if (same) {
      Corners t = by_height(p[0], p[1], p[2]);
      if (put_runs(&t, ink)) continue;
      scene_stats.quads = start; /* nothing hides it: one face will do */
    }
    put_quad(p[0], p[1], p[2], p[2], ink);
  }
}
static void fill(P a, P b, P c, U ink) {
  if (a.z < 0 || b.z < 0 || c.z < 0) return;
  put_quad(a, b, c, c, ink);
}
static void quad(V a, V b, V c, V d, U ink) {
  P A = project(a), B0 = project(b), C = project(c), D = project(d);
  if (A.z > 0 && B0.z > 0 && C.z > 0 && D.z > 0) {
    if (lift > 1) put_detail(A, B0, C, D, ink);
    else {
      put_quad(A, B0, C, D, ink);
      if (shading) return;
      memcpy(under[turn ^= 1], (P[]){A, B0, C, D}, sizeof *under);
    }
    return;
  }
  if (A.z < 0 && B0.z < 0 && C.z < 0 && D.z < 0) return;
  V pts[] = {a, b, c, d};
  P ring[8];
  int n = 0;
  loop(i, 4) { /* cut at 0.21 m, as raster.h does */
    V u = pts[i], w = pts[(i + 1) % 4];
    float x = dot(sub(u, cam), look), y = dot(sub(w, cam), look);
    if (x >= .21f) ring[n++] = project(u);
    if ((x < .21f) != (y < .21f)) ring[n++] = project(between(u, w, (.21f - x) / (y - x)));
  }
  for (int i = 2; i < n; i++) fill(ring[0], ring[i - 1], ring[i], ink);
}
/* Faint strokes among the ships leave no depth, so smoke painted later covers them even
 * from behind. All ink is drawn last here: move them behind that smoke instead. */
static unsigned weak[1024], weak_count;
static int racing;
/* The second of two strokes along one path, such as a spark's bright middle, stays on top. */
static P stroke[2];
static float stroke_lift;
static void line(P a, P b, U c, float w, float opacity) {
  if (min(a.z, b.z) < 0 || max(a.x, b.x) < -w || min(a.x, b.x) > W + w || max(a.y, b.y) < -UP - w || min(a.y, b.y) > H + w || opacity <= 0) return;
  stroke_lift = a.x == stroke[0].x && a.y == stroke[0].y && b.x == stroke[1].x && b.y == stroke[1].y ? stroke_lift + RAISED - 1 : 1;
  stroke[0] = a; stroke[1] = b;
  if (racing && opacity <= .56f && weak_count < COUNT(weak)) weak[weak_count++] = scene_stats.inks;
  if (ROOM(inks, INKS)) inks[scene_stats.inks++] = (Stroke){{a.x, a.y, a.z * stroke_lift}, {b.x, b.y, b.z * stroke_lift}, w, (c & 0xffffff) | (U)ri(255 * sat(opacity)) << 24};
}
static void dab(int x, int y, float z, U c, float a) { /* one pixel: a line with no length */
  P p = {x, y, z * (1 / 1.0045f)};
  line(p, p, c, 1, a);
}
static Puff cloud[256];
/* Fire from the front of the list, balls from its end: each kind has its own shader. */
static void put_puff(Puff p, int flat, const U *tone, int n) {
  if (!ROOM(puffs, PUFFS)) return;
  unsigned at = flat ? PUFFS - ++scene_stats.balls : scene_stats.puffs - scene_stats.balls;
  scene_stats.puffs++;
  puffs[at] = p;
  memcpy(tones + FIRE_ROWS * TONES + at * 16, tone, (size_t)n * sizeof *tone);
  loop(i, (int)weak_count) {
    Stroke *l = &inks[weak[i]];
    float z = p.near * (.999f / 1.0045f);
    if (max(l->a[0], l->b[0]) < p.x - p.rx || min(l->a[0], l->b[0]) > p.x + p.rx || max(l->a[1], l->b[1]) < p.y - p.ry || min(l->a[1], l->b[1]) > p.y + p.ry) continue;
    l->a[2] = min(l->a[2], z); l->b[2] = min(l->b[2], z);
  }
}
static void ball(P p, float rx, float ry, U c, U edge, float thick) {
  if (p.z < 0 || p.x < -rx || p.x > W + rx || p.y < -UP - ry || p.y > H + ry || rx <= 0 || ry <= 0) return;
  put_puff((Puff){p.x, p.y, rx, ry, p.z, 0, 0, thick}, 1, (U[]){c, edge}, 2);
}
static void nimbus(V a, float radius, float aspect, int fire, float luminous) {
  P p = project(a);
  if (p.z < 0 || p.z > 1.f / (radius * 1.28f)) return;
  float rx = focus * radius * p.z, ry = rx * aspect, light = sat(luminous);
  if (p.x + rx < 0 || p.x - rx >= W || p.y + ry < -UP || p.y - ry >= H || rx < 1) return;
  Puff puff = {p.x, p.y, rx, ry, p.z, radius * p.z * p.z, luminous, 0};
  if (!fire) { if (ROOM(clouds, COUNT(cloud))) cloud[scene_stats.clouds++] = puff; return; }
  /* The fire's five tones after cooling, cut also where the cooling changes; then the same behind the outline. */
  static const U hot[5] = {0x55263a, 0xe15633, 0xff952c, 0xffdec0, 0xfff5e3}, cold[7] = {0x3a2337, 0x3a2337, 0x3a2337, 0x3a2337, 0x654358, 0xae7173, 0xae7173};
  static const B step[7] = {0, 1, 2, 3, 3, 3, 4};
  U tone[16] = {0};
  float cool = ramp(-.07f, -.51f, luminous);
  loop(i, 7) {
    U c = step[i] < 3 ? blend(hot[step[i]], hot[step[i] + 2], light) : hot[step[i]];
    if (cool > 0) c = blend(c, cold[i], cool);
    tone[i] = c;
    tone[i + 8] = blend(0x503b46, c, .29f);
  }
  tone[7] = blend(hot[0], hot[2], light); /* hatching */
  put_puff(puff, 0, tone, 16);
}
/* A cloud's tones by light, below and above its middle, for the two banks clouds() draws. */
static void cloud_tones(void) {
  static const U white[5] = {0xaa9dba, 0xbcbccf, 0xe2dfe4, 0xf5f2f4, 0xfffffb};
  loop(row, SKY_ROW) loop(i, TONES) {
    float light = row < 2 ? .44f : .05f, d = (i + .5f) / CLOUD_SCALE - 1.2f;
    int n = d < -.87f ? 0 : d < -.48f ? 1 : d < -.21f ? 2 : d < .36f ? 3 : 4;
    U c = n < 3 ? blend(white[n], white[n + 2], light) : white[n];
    tones[row * TONES + i] = blend(c, blend(0xdad7e2, 0xffffff, light), row % 2 && d < .14f ? .40f : .82f);
  }
  loop(i, TONES) { /* which of nimbus()'s seven tones, in red */
    float d = (i + .5f) / CLOUD_SCALE - 1.2f;
    tones[STEP_ROW * TONES + i] = (U)((d >= -.87f) + (d >= -.48f) + (d >= -.21f) + (d >= -.19f) + (d >= .14f) + (d >= .36f)) << 16;
  }
  vg_region_dirty(R_TONES, 0, FIRE_ROWS * TONES * sizeof *tones);
}
/* The sky's colour on each row of the glass. */
static void put_sky(void) {
  U *row = tones + SKY_ROW * TONES;
  loop(y, VG_H) row[y] = blend(0x53b3d1, 0xbde3cb, ramp(-.31f * hz, hz, y - UP));
  vg_region_dirty(R_TONES, SKY_ROW * TONES * 4, VG_H * 4);
}

/* vapor.h plume(): the same bent jet, as a ribbon of quads instead of dots. */
typedef struct { Gas at[2][3]; } Slice;
static void ribbon(const Slice *a, const Slice *b) {
  loop(s, 2) loop(k, 2) {
    if (!ROOM(gas, GAS)) return;
    Gas *g = gases + 4 * scene_stats.gas++;
    g[0] = a->at[s][k]; g[1] = a->at[s][k + 1]; g[2] = b->at[s][k + 1]; g[3] = b->at[s][k];
  }
}
static void plume(int j) {
  Racer *r = &team[j];
  Frame f = pose(behind(r, 0));
  P p = project(at(f, 0, 0, -2.798f));
  if (p.z < .004f || p.z > .19f || p.x < -W * .5f || p.x > W * 1.5f) return;
  float now = fl(clockT * 32) * .03125f + 2.5f * j, m = r->thrust;
  float size = (5.15f + m * 2.35f + .53f * r->charge + .26f * sn(43 * now)) * (j ? .84f : 1);
  P q = project(at(f, -r->steer * .48f, .27f, -2.8f - size));
  if (q.z < 0) return;
  float dx = q.x - p.x, dy = q.y - p.y, length = root(dx * dx + dy * dy);
  if (length < 1.1f) { ball(p, .39f * p.z * focus, .38f * p.z * focus, 0xc1ffff, 0x1b84ff, .6f); return; }
  dx /= length; dy /= length;
  float radius = focus * p.z * .39f, stride = max(1, (length + radius) / 160);
  static const float across[3] = {0, .8f, 1.1f};
  Slice before, slice;
  for (float u = -radius;; u += stride) {
    u = min(u, length);
    float t = sat(u / length), iz = mix(p.z, q.z, t), phase = t * 15 - 36 * now;
    float bend = t * t * (.085f * sn(phase) + .058f * sn(phase * 1.56f + .7f)) + .029f * t * sn(phase - 2);
    float offset = bend * focus * iz, width = (.393f + .17f * sn(t * PI) + .084f * m) * (1 - t * t) * focus * iz;
    if (u < 0) width = radius * root(sat(1 - sq(u / radius)));
    float sx = p.x + dx * u - dy * offset, sy = p.y + dy * u + dx * offset, shock = .06f * sn(t * 22 - 11 * now);
    loop(s, 2) {
      int way = s * 2 - 1;
      float curl = sn(phase + way * 1.8f) + .56f * sn(t * 52 - 56 * now + way * 2.41f);
      float reach = width * (1 + curl * (.043f + t * .13f));
      loop(k, 3) {
        float b = across[k], out = b * reach * way;
        slice.at[s][k] = (Gas){sx - dy * out, sy + dx * out, iz * (1 + width / focus * root(sat(1 - b * b))), t, b, curl, shock, 0};
      }
    }
    if (u > -radius) ribbon(&before, &slice);
    before = slice;
    if (u >= length) break;
  }
  loop(i, j ? 7 : 37) {
    float t = rand01(i * 213u) + now * 1.82f;
    t -= fl(t);
    float a = rand01(i * 17 + 41) * TAU, out = .48f + .56f * rand01(i * 43) * t;
    float x = out * sn(a) - .47f * r->steer * t * t, y = out * cs(a) + .26f * t, z = -3.15f - t * size * .91f;
    line(project(at(f, x, y, z)), project(at(f, x * .83f, y * .92f, z + .19f + .59f * rand01(i * 5))), i % 4 ? 0x67ecff : 0xffffff, inkWidth * (i % 3 ? .94f : 1.74f), sn(PI * t));
  }
}

static void type(const char *s, float x, float y, float h, float gap, int align, U col, int split) {
  float span = 0, k = h / (split ? 102 : 94), b = split ? 12.48f : 7.7f;
  for (const char *t = s; *t; t++) span += (!narrow(*t) ? (*t == ' ' ? 35 : 60) : 0) * k + 2 * b * k + gap;
  x -= (span - gap) * align * .5f;
  int bordered = col == slate && (mode == RUN || mode == COUNTDOWN);
  for (; *s; s++) {
    int g = glyph(*s), thin = narrow(*s);
    if (g >= 0 && ROOM(sheets, SHEETS))
      sheets[scene_stats.sheets++] = (Sheet){x + (b - 16 - (thin ? 30 : 0)) * k, y - 56 * k, k, b, col,
          split ? SHEET_SPLIT : bordered ? SHEET_BORDER : SHEET_PLAIN, (U)g, 1.02f * unit + .5f};
    x += (thin ? 0 : *s == ' ' ? 35 : 60) * k + 2 * b * k + gap;
  }
}
static void wash(U c, float t) {
  float n = fl(256 * sat(t)) * (1 / 256.f);
  if (n > 0 && ROOM(sheets, SHEETS)) sheets[scene_stats.sheets++] = (Sheet){0, 0, 0, 0, c, SHEET_WASH, 0, n};
}

/* planet.h satellite(): where the moon is. moon.frag draws it. */
static int satellite(View *o) {
  float rise = ramp(2820, 3840, cam.z);
  P p = project(add(cam, v(1910, 1900 + 650 * rise, 10000)));
  if (rise <= 0 || p.z <= 0) return 0;
  o->moon[0] = p.x; o->moon[1] = p.y; o->moon[2] = 1390 * focus * p.z; o->moon[3] = .000012f * cam.z;
  o->moon_rise = rise;
  return !off_screen((P[]){{p.x - o->moon[2], p.y - o->moon[2]}, {p.x + o->moon[2], p.y + o->moon[2]}}, 2);
}

/* ---- Fixed data ---- */
enum { I_QUADS = 0, I_QUADS_N = BATCH * 2 * 6, I_STRIP = I_QUADS_N, I_STRIP_N = 160 * 6, I_FAN = I_STRIP + I_STRIP_N, I_FAN_N = 18, I_END = I_FAN + I_FAN_N };
static struct { int gap, first, rows; } spans[4];
static struct { float z; int gap, first; } strip[ROWS];
static int strips, heights;
/* For each column of tiles, the first row the ground may reach and the first it surely covers whole.
 * The reference paints the ground over its clouds, even those nearer than the last ridges. */
static int skyline[TILES_X], covered[TILES_X];
static void put_ground(void) {
  Row *row = vg_region(R_ROWS);
  U *shade = vg_region(R_SHADES);
  int pitch = (int)vg_region_pitch(R_SHADES) / 4, k = 0, n = 0, span = -1;
  float before = 1;
  for (float z = 1.8f; z < 1850; z += .195f + z * .058f, k++) {
    int gap = z < 20 ? 24 : z < 130 ? 14 : z < 520 ? 8 : 5;
    if (span < 0 || spans[span].gap != gap) { spans[++span].gap = gap; spans[span].first = k; }
    spans[span].rows++;
    strip[k].z = z; strip[k].gap = gap; strip[k].first = n;
    row[k] = (Row){z, before, z / before - 1, 1.f / gap, 1 / z / 8, (1 / before - 1 / z) / 8, n, gap}; /* 8: DEEP in world.glsl */
    if (k) { row[k].before_first = row[k - 1].first; row[k].before_gap = row[k - 1].gap; row[k].before_last = (W - 1) / (int)row[k - 1].gap; row[k].overlap = row[k - 1].gap != gap ? 6 : 0; }
    U base = blend(blend(soil, sandLight, ramp(52, 210, z) * .76f), farSoil, ramp(120, 1100, z));
    loop(i, SHADES) {
      int dark = i < SHADE_0;
      U c = blend(base, dark ? 0x69283c : 0xff9c82, min(256, dark ? SHADE_0 - i : i - SHADE_0) * (1 / 256.f));
      shade[k * pitch + i] = blend(blend(c, haze, .55f * ramp(730, 3620, z)), 0xd98584, alpine * .23f * ramp(140, 640, z));
    }
    n += (W + gap - 1) / gap + 1;
    before = z;
  }
  strips = k; heights = n;
  vg_region_dirty(R_ROWS, 0, sizeof(Row) * ROWS);
  vg_region_dirty(R_SHADES, 0, (uint32_t)(pitch * k * 4));
}
/* planet.h land(), line for line, up to the height and light of each sample. columns.comp does the rest. */
static void put_heights(void) {
  float (*out)[2] = vg_region(R_HEIGHTS);
  float tops[COUNT(spans)][W / 5 + 2]; /* the highest of each sample, strips of one gap together */
  int group = 0;
  loop(c, TILES_X) skyline[c] = covered[c] = TILES_Y;
  loop(s, (int)COUNT(spans)) loop(i, W / 5 + 2) tops[s][i] = H;
  loop(k, strips) {
    if (k == spans[group].first + spans[group].rows) group++;
    float z = strip[k].z, f = focus / z;
    V mid = along(cam, look, z);
    for (int i = 0; i < W + strip[k].gap; i += strip[k].gap) {
      V p = along(mid, axis, (i - cx) / f);
      float h = terrain(p.x, p.z);
      float s = bounded(3 * (terrain(p.x + 2.1f, p.z + .7f) - h) * .38f, -1, 1);
      float l = s * (.42f + alpine * .46f) + .21f * sn(p.x * .05f + h * .2f + p.z * .009f) + .12f * sn(p.x * .014f - p.z * .025f);
      int sector = fl(p.z / 1760);
      float loc = p.z - sector * 1760 - 1515;
      if (p.z > 0 && loc >= 0 && loc <= 147 && hasShelf(p.z - loc + 21 * fl(loc / 21))) {
        float span = margin(p.z), reach = .55f + .44f * sn(.54f * loc / 21), width = span - (sector % 2 ? -1 : 1) * (p.x - channel(p.z));
        l -= .93f * ramp(.41f, .51f, narrows(p.z)) * ramp(2 * span * reach + 2, 2 * span * reach - 2, width) * ramp(0, 4, loc) * ramp(147, 141, loc);
      }
      if (p.z > 1290) {
        Reach a = reachAt(p.z);
        if (a.kind == VAULT) {
          int arch = ri(p.z / 268);
          float offset = p.z - archZ(arch) - .19f * (p.x - channel(p.z)) - 9;
          if (absf(offset) < 35 && reachAt(archZ(arch)).strength >= .44f) l -= a.strength * .86f * ramp(35, 19, absf(offset));
        } else if (a.kind == GORGE && a.strength > .51f) {
          float bar = p.z - 320 * fl(p.z / 320);
          l -= .85f * ramp(0, 10, bar) * ramp(192, 182, bar);
        } else if (a.kind == STEPS) l += a.strength * .18f * sn(2.1f * h + .014f * p.x);
      }
      (*out)[0] = hz + (i - cx) * twist + (cam.y - h) * f;
      tops[group][i / strip[k].gap] = min(tops[group][i / strip[k].gap], (*out)[0]);
      (*out++)[1] = l;
    }
    if (z < 300) continue;
    /* From a strip's own line down, the ground is at least as near as that strip. */
    float (*at)[2] = out - (W + strip[k].gap - 1) / strip[k].gap - 1;
    loop(c, TILES_X) {
      float y = -UP;
      for (int i = c * TILE / strip[k].gap; i * strip[k].gap < (c + 1) * TILE + strip[k].gap; i++) y = max(y, at[i][0]);
      covered[c] = min(covered[c], -fl(-(y + 1 + UP) / TILE));
      for (int row = -fl(-(y + 1 + UP) / TILE); row < TILES_Y && front[row][c] < 1 / z; row++) front[row][c] = 1 / z;
    }
  }
  loop(s, (int)COUNT(spans)) for (int gap = spans[s].gap, i = 0; i * gap < W + gap; i++) {
    int row = max(0, fl((tops[s][i] - 1 + UP) / TILE)); /* a sample bends the line as far as the next one on either side */
    for (int c = max(0, (i - 1) * gap / TILE); c <= min(TILES_X - 1, (i + 1) * gap / TILE); c++) skyline[c] = min(skyline[c], row);
  }
  vg_region_dirty(R_HEIGHTS, 0, (uint32_t)heights * 8);
}
/* The samples of each strip between which it may show: solid things hide the ends of most, and all of many far ones. */
static void trim_ground(void) {
  float (*at)[2] = vg_region(R_HEIGHTS), (*seen)[2] = at + SAMPLES - ROWS;
  for (int k = 1; k < strips; k++) {
    int gap = strip[k].gap, was = strip[k - 1].gap, lo = 0, hi = (W - 1) / gap + 1;
    float (*top)[2] = at + strip[k].first, (*low)[2] = at + strip[k - 1].first;
#define SEEN(i) ({ int x_ = (i) * gap, j_ = x_ / was; float end_ = low[j_][0]; \
    for (int e_ = min((x_ + gap - 1) / was, (W - 1) / was) + 1; ++j_ <= e_;) end_ = max(end_, low[j_][0]); \
    !hidden(x_ - 1, min(top[i][0], top[(i) + 1][0]) - 1, x_ + gap + 1, end_ + 1, 1 / strip[k - 1].z); })
    while (lo < hi && !SEEN(lo)) lo++;
    while (hi > lo && !SEEN(hi - 1)) hi--;
    seen[k][0] = lo; seen[k][1] = hi;
  }
  seen[0][1] = W;
  vg_region_dirty(R_HEIGHTS, (SAMPLES - ROWS) * 8, ROWS * 8);
}
/* maths.h noise() at whole numbers, for the moon. The picture repeats, so -1 is 255. */
static void put_rock(void) {
  int pitch = (int)vg_region_pitch(R_ROCK) / 2;
  loop(j, 256) loop(i, 256)
    ((int16_t *)vg_region(R_ROCK))[j * pitch + i] = (int16_t)ri(32767 * signedRand((U)(int8_t)i * 7919u + (U)(int8_t)j * 21587u));
  vg_region_dirty(R_ROCK, 0, (uint32_t)pitch * 256 * 2);
}
void scene_open(void) {
  size(720, 1528);
  boot(1, 0);
  puffs = vg_region(R_PUFFS); tones = vg_region(R_TONES); gases = vg_region(R_GAS); sheets = vg_region(R_SHEETS);
  put_ground();
  put_rock();
  cloud_tones();
  memcpy(vg_region(R_LETTERS), glyphs, sizeof glyphs);
  vg_region_dirty(R_LETTERS, 0, sizeof glyphs);
  uint16_t *ix = vg_range(VG_INDEX);
  loop(i, BATCH * 2) loop(k, 6) ix[I_QUADS + i * 6 + k] = (uint16_t)(i * 4 + "\0\1\2\2\3\0"[k]);
  loop(i, 160) loop(k, 6) ix[I_STRIP + i * 6 + k] = (uint16_t)(i * 2 + "\0\1\2\2\1\3"[k]);
  loop(i, 6) loop(k, 3) ix[I_FAN + i * 3 + k] = (uint16_t)(k ? i + k : 0);
  vg_dirty(VG_INDEX, 0, I_END * 2);
}

/* ---- One frame ---- */
static void render(void) {}
/* Batches must be whole: clear the unused end of the last one. */
static unsigned whole(void *data, unsigned n, unsigned size, unsigned most) {
  unsigned end = min(most, (n + BATCH - 1) / BATCH * BATCH);
  memset((char *)data + (size_t)n * size, 0, (size_t)(end - n) * size);
  return end;
}
/* Each puff as bands of whole tiles, cut to where neither the ground, a face nor a nearer puff hides it.
 * Bands of a puff nearer than the last strip that reach the skyline come last: cloud.frag trims those to it. */
static int by_nearness(const void *a, const void *b) { float x = ((const Puff *)a)->near, y = ((const Puff *)b)->near; return (x < y) - (x > y); }
static unsigned put_clouds(void) {
  static Run low[RUNS];
  Run *run = (Run *)(puffs + PUFFS);
  unsigned lows = 0;
  loop(c, TILES_X) for (int row = covered[c]; row < TILES_Y; row++) front[row][c] = 1;
  qsort(cloud, scene_stats.clouds, sizeof *cloud, by_nearness);
  loop(i, (int)scene_stats.clouds) {
    Puff p = cloud[i];
    unsigned first[2] = {scene_stats.runs, lows};
    for (int row = max(0, fl((p.y - p.ry - 1 + UP) / TILE)); row < TILES_Y && row * TILE - UP <= p.y + p.ry + 1; row++) {
      float top = row * TILE - UP - p.y, end = top + TILE - 1;
      float widest = p.rx * root(max(0, 1 - sq(max(0, max(top, -end)) / p.ry))) + 1, least = p.rx * root(max(0, 1 - max(sq(top), sq(end)) / sq(p.ry)));
      int left = max(0, fl(p.x - widest)), right = min(W, fl(p.x + widest) + 2);
      while (left < right && front[row][left / TILE] > p.near + p.deep) left = (left / TILE + 1) * TILE;
      while (left < right && front[row][(right - 1) / TILE] > p.near + p.deep) right = (right - 1) / TILE * TILE;
      hide_span(row, p.x - least, p.x + least, p.near);
      if (left >= right) continue;
      int trim = 0;
      if (p.near + p.deep >= 1 / strip[strips - 1].z) for (int c = left / TILE; c <= (right - 1) / TILE; c++) trim |= row >= skyline[c];
      Run *list = trim ? low : run, *last;
      unsigned *n = trim ? &lows : &scene_stats.runs;
      last = &list[*n - 1];
      if (*n > first[trim] && last->left == left && last->right == right && last->band + last->bands == row) { last->bands++; continue; }
      if (scene_stats.runs + lows >= RUNS - BATCH) { scene_stats.full = 1; return 0; }
      list[(*n)++] = (Run){p.x, p.y, p.rx, p.ry, p.near, p.deep, (int16_t)left, (int16_t)right, (B)row, 1, p.light > .2f, 0};
    }
  }
  unsigned end = whole(run, scene_stats.runs, sizeof *run, RUNS);
  memcpy(run + end, low, lows * sizeof *low);
  scene_stats.runs = end + lows;
  return end;
}
/* Everything about a line that does not differ between its corners, as ink.vert used to work it out for each. */
static uint16_t half(float x) { _Float16 h = (_Float16)x; uint16_t bits; memcpy(&bits, &h, 2); return bits; }
static unsigned pack_ink(unsigned from, unsigned end, unsigned at) {
  Ink *out = vg_region(R_INKS);
  for (unsigned i = from; i < end; i++) {
    Stroke l = inks[i];
    float r = 1.5f + l.width;
    if (hidden(min(l.a[0], l.b[0]) - r, min(l.a[1], l.b[1]) - r, max(l.a[0], l.b[0]) + r, max(l.a[1], l.b[1]) + r, max(l.a[2], l.b[2]) * 1.006f)) continue;
    int steep = absf(l.a[1] - l.b[1]) > absf(l.a[0] - l.b[0]), back = l.a[steep] > l.b[steep];
    const float *a = back ? l.b : l.a, *b = back ? l.a : l.b;
    float ax = a[steep], ay = a[!steep], bx = b[steep], dx = bx - ax, dy = b[!steep] - ay, scale = 1 / max(.001f, dx), slope = dy * scale;
    float outer = max(.38f, .5f * l.width * root(1 + slope * slope)) + .5f, opacity = (l.colour >> 24) * (1 / 255.f);
    float inner = opacity > .56f ? max(0, outer - .56f / opacity) : 0;
    int x0 = ri(bounded(ax, -30000, 30000)), x1 = ri(bounded(bx, -30000, 30000)) + 1;
    float t0 = (x0 - .5f - ax) * scale, t1 = (x1 - .5f - ax) * scale;
    out[at++] = (Ink){{ay + dy * t0, ay + dy * t1}, {mix(a[2], b[2], t0) * 1.0045f, mix(a[2], b[2], t1) * 1.0045f}, {(int16_t)x0, (int16_t)x1},
        {half(t0), half((x1 - .5f - bx) * scale)}, half(outer), (uint16_t)(half(inner) | steep << 15), l.colour};
  }
  return whole(out, at, sizeof *out, INKS);
}
static void send(unsigned slot, int region, void *data, unsigned n, unsigned size, unsigned most, unsigned first) {
  n = whole(data, n, size, most);
  vg_region_dirty(region, 0, n * size);
  vg_set_draw(slot, I_QUADS, BATCH * 6, first / BATCH, (n - first) / BATCH);
}
/* Faces that may show, by distance in steps of a half to a third, nearest first, so near ones hide far ones
 * before those are coloured. Faces in one step keep their order, and a face stays in the step of the one before it
 * if it is within half a step, so the faces of one shape that lie on each other are not swapped. */
static unsigned put_nearest_first(Quad *out) {
  enum { STEPS = 48 };
  static B step[QUADS];
  unsigned at[STEPS] = {0}, n = scene_stats.quads, sum = 0;
  int now = 0;
  loop(i, (int)n) {
    const Quad *q = &quads[i];
    step[i] = STEPS;
    float z = max(max(q->p[0][2], q->p[1][2]), max(q->p[2][2], q->p[3][2]));
    if (hidden(min(min(q->p[0][0], q->p[1][0]), min(q->p[2][0], q->p[3][0])) - 1, min(min(q->p[0][1], q->p[1][1]), min(q->p[2][1], q->p[3][1])) - 1,
               max(max(q->p[0][0], q->p[1][0]), max(q->p[2][0], q->p[3][0])) + 1, max(max(q->p[0][1], q->p[1][1]), max(q->p[2][1], q->p[3][1])) + 1, z)) continue;
    int bits;
    memcpy(&bits, &z, 4);
    bits -= 0x39800000;
    int past = bits - now * (1 << 22);
    if (past < -(1 << 21) || past >= 3 << 21) now = (int)bounded(bits >> 22, 0, STEPS - 1);
    at[step[i] = (B)(STEPS - 1 - now)]++;
  }
  loop(k, STEPS) { unsigned c = at[k]; at[k] = sum; sum += c; }
  loop(i, (int)n) if (step[i] < STEPS) out[at[step[i]]++] = quads[i];
  return whole(out, sum, sizeof *out, QUADS);
}
void scene_draw(const uint8_t *m) {
#define READ(name) memcpy(&name, m + AT_##name, sizeof name);
  STATE(READ)
  scene_stats = (SceneStats){0};
  memset(front, 0, sizeof front);
  camera();
  put_heights();
  put_sky();
  clouds();
  rubble();
  stones();
  unsigned marks = scene_stats.inks;
  course();
  racing = 1;
  racers();
  racing = weak_count = 0;
  dial();
  trim_ground();
  View *v = vg_region(R_VIEW);
  *v = (View){{cam.x, cam.y, cam.z}, focus, {look.x, look.z}, {axis.x, axis.z}, hz, twist, cx, inkWidth};
  int moon = satellite(v);
  vg_region_dirty(R_VIEW, 0, sizeof *v);
  Quad *sorted = vg_region(R_QUADS);
  unsigned solid = put_nearest_first(sorted);
  if (solid + scene_stats.shadows > QUADS) { scene_stats.full = 1; return; }
  memcpy(sorted + solid, shadows, scene_stats.shadows * sizeof *shadows);
  vg_set_draw(D_SOLID, I_QUADS, BATCH * 6, 0, solid / BATCH);
  send(D_SHADOW, R_QUADS, sorted, solid + scene_stats.shadows, sizeof *quads, QUADS, solid);
  unsigned ground_ink = pack_ink(0, marks, 0), all_ink = pack_ink(marks, scene_stats.inks, ground_ink);
  vg_region_dirty(R_INKS, 0, all_ink * sizeof(Ink));
  vg_set_draw(D_INK, I_QUADS, BATCH * 6, 0, ground_ink / BATCH);
  vg_set_draw(D_INK_EDGE, I_QUADS, BATCH * 12, 0, ground_ink / BATCH);
  vg_set_draw(D_INK2, I_QUADS, BATCH * 6, ground_ink / BATCH, (all_ink - ground_ink) / BATCH);
  vg_set_draw(D_INK2_EDGE, I_QUADS, BATCH * 12, ground_ink / BATCH, (all_ink - ground_ink) / BATCH);
  send(D_GAS, R_GAS, gases, scene_stats.gas, 4 * sizeof *gases, GAS, 0);
  send(D_SHEET, R_SHEETS, sheets, scene_stats.sheets, sizeof *sheets, SHEETS, 0);
  unsigned balls = scene_stats.balls, fires = scene_stats.puffs - balls;
  vg_region_dirty(R_PUFFS, 0, fires * sizeof *puffs);
  vg_region_dirty(R_PUFFS, (PUFFS - balls) * sizeof *puffs, balls * sizeof *puffs);
  vg_region_dirty(R_TONES, FIRE_ROWS * TONES * 4, fires * 64);
  vg_region_dirty(R_TONES, (FIRE_ROWS * TONES + (PUFFS - balls) * 16) * 4, balls * 64);
  vg_set_draw(D_FIRE, I_FAN, I_FAN_N, 0, fires);
  vg_set_draw(D_BALL, I_FAN, I_FAN_N, PUFFS - balls, balls);
  unsigned high = put_clouds();
  Run *run = (Run *)(puffs + PUFFS);
  unsigned runs = whole(run, scene_stats.runs, sizeof *run, RUNS);
  vg_region_dirty(R_PUFFS, PUFFS * sizeof *puffs, runs * sizeof *run);
  vg_set_draw(D_CLOUD, I_QUADS, BATCH * 6, 0, high / BATCH);
  vg_set_draw(D_CLOUD_LOW, I_QUADS, BATCH * 6, high / BATCH, (runs - high) / BATCH);
  loop(i, 4) vg_set_draw(D_GROUND + i, I_STRIP, (U)((W + spans[i].gap - 1) / spans[i].gap) * 6, (U)spans[i].first, (U)spans[i].rows);
  vg_set_draw(D_MOON, 0, moon ? 6 : 0, 0, 1);
  vg_set_draw(D_SKY, 0, 3, 0, 1);
}
