/* Replays a recorded session through the real rules and the real renderer.
 *   run state  EVENTS            each frame's raw state on stdout, for check.py
 *   run sound  EVENTS            16-bit stereo, 800 samples a frame, on stdout
 *   run draw   EVENTS OUT LIST   pictures of the frames in LIST: "50,110,2000-2599"
 *   run time   EVENTS            CPU time and the largest counts of the whole session
 *   run saves  EVENTS            a record survives a restart; bad files, lost focus and the pause menu
 * EVENTS: the number of frames, then lines "frame kind x y" in game pixels. */
#include "../game-kit/vg.h"
#include "addresses.h"
#include "regions.h"
#include "scene.h"
#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define TICK (1000. / 60)
static struct { int frame, kind; float x, y; } events[4096];
static int count, frames;
static int load(const char *path) {
  FILE *f = fopen(path, "r");
  if (!f || fscanf(f, "%d", &frames) != 1) return -1;
  while (count < 4096 && fscanf(f, "%d %d %f %f", &events[count].frame, &events[count].kind, &events[count].x, &events[count].y) == 4) count++;
  fclose(f);
  return 0;
}
static int step(int f) {
  static int next;
  for (; next < count && events[next].frame == f; next++) sim_touch(events[next].kind, events[next].x, events[next].y);
  return sim_frame(f * TICK, 0);
}
static int listed(const char *list, int f) {
  for (char *end; *list; list = *end ? end + 1 : end) {
    int a = (int)strtol(list, &end, 10), b = a;
    if (*end == '-') b = (int)strtol(end + 1, &end, 10);
    if (f >= a && f <= b) return 1;
  }
  return 0;
}
static double ms(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }
static int by_value(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static void show(const char *name, double *t, int n) {
  double sum = 0;
  for (int i = 0; i < n; i++) sum += t[i];
  qsort(t, (size_t)n, sizeof *t, by_value);
  printf("%-10s mean %.3f  p50 %.3f  p95 %.3f  p99 %.3f  worst %.3f ms\n", name, sum / n, t[n / 2], t[n * 95 / 100], t[n * 99 / 100], t[n - 1]);
}
static int fail(int f) { fprintf(stderr, "frame %d: %s\n", f, scene_stats.full ? "a list is full" : vg_problem()); return 1; }
#define EXPECT(x) do { if (!(x)) { fprintf(stderr, "test.c:%d: %s\n", __LINE__, #x); return 1; } } while (0)
static int saves(void) {
  unsigned n;
  int32_t kept[3], bad[3] = {0x53554e32, -1, 7};
  float before, after;
  for (int f = 1; f <= frames; f++) step(f);
  memcpy(kept, sim_save(&n), sizeof kept);
  EXPECT(n == sizeof kept && ((float *)kept)[1] > 0);
  EXPECT(!sim_open(kept, n) && !memcmp(sim_save(&n), kept, n));
  EXPECT(!sim_open(bad, n) && ((const float *)sim_save(&n))[1] == 0 && ((const int *)sim_save(&n))[2] == 0);
  double t = 1;
  sim_touch(1, 360, 900); /* a finger on the title starts the flight and keeps steering */
  for (int i = 0; i < 400; i++) sim_frame(t += TICK, 1);
  EXPECT(sim_mode() == MODE_RUN);
  sim_pause();
  memcpy(&before, sim_memory() + AT_raceTime, 4);
  for (int i = 0; i < 60; i++) sim_frame(t += TICK, 1);
  memcpy(&after, sim_memory() + AT_raceTime, 4);
  EXPECT(sim_mode() == MODE_PAUSED && before == after);
  for (int b = 3; b <= 7; b++) { /* resume, restart, sound, title, Home: press each where it is drawn */
    float at[2];
    if (!sim_button(b, at)) continue;
    sim_touch(1, at[0], at[1]);
    int used = sim_touch(3, at[0], at[1]);
    sim_frame(t += TICK, 1);
    EXPECT(used == b);
    if (b == 5) EXPECT(sim_muted());
    else if (b == 3) EXPECT(sim_mode() == MODE_RUN);
    else if (b == 4) EXPECT(sim_mode() == MODE_COUNTDOWN);
    else if (b == 6) EXPECT(sim_mode() == MODE_TITLE);
    printf("button %d works\n", b);
    if (b == 3 || b == 4) sim_pause();
  }
  return 0;
}
int main(int argc, char **argv) {
  if (argc < 3 || load(argv[2]) || sim_open(NULL, 0)) return 2;
  const uint8_t *m = sim_memory();
  if (!strcmp(argv[1], "state") || !strcmp(argv[1], "sound")) {
    static int16_t pcm[1600];
    static const struct { uint32_t at, bytes; } keep[] = {{AT_W, 0x70}, {AT_team, 0x3144}, {AT_hitSide, 0x6f80}}; /* as the reference's log */
    for (int f = 1; f <= frames; f++) {
      step(f);
      if (argv[1][1] == 't') for (int i = 0; i < 3; i++) fwrite(m + keep[i].at, 1, keep[i].bytes, stdout);
      else { sim_sound(pcm, 800); fwrite(pcm, 4, 800, stdout); }
    }
    return fflush(stdout) != 0;
  }
  if (!strcmp(argv[1], "saves")) return saves();
  if (vg_open()) return 1;
  scene_open();
  if (!strcmp(argv[1], "draw") && argc == 5) {
    uint8_t *shot = malloc(VG_W * VG_H * 4);
    char path[1024];
    for (int f = 1; f <= frames; f++) {
      step(f);
      if (!listed(argv[4], f)) continue;
      scene_draw(m);
      if (scene_stats.full || vg_seal() || vg_submit(shot)) return fail(f);
      snprintf(path, sizeof path, "%s/%05d.bgra", argv[3], f);
      FILE *o = fopen(path, "wb");
      if (!o || fwrite(shot, 4, VG_W * VG_H, o) != VG_W * VG_H || fclose(o)) { perror(path); return 1; }
    }
    return 0;
  }
  double *rules = calloc((size_t)frames, sizeof(double)), *scene = calloc((size_t)frames, sizeof(double)), *sound = calloc((size_t)frames, sizeof(double)), *all = calloc((size_t)frames, sizeof(double));
  static int16_t pcm[1600];
  SceneStats most = {0};
  double bytes = 0;
  unsigned heaviest = 0;
  double total_work = 0;
  int n = 0, mode, next = 0;
  for (int f = 1; f <= frames; f++) {
    for (; next < count && events[next].frame == f; next++) sim_touch(events[next].kind, events[next].x, events[next].y);
    double a = ms();
    if (!sim_frame(f * TICK, 1)) continue;
    double b = ms();
    scene_draw(m);
    double c = ms();
    mode = sim_mode();
    if (mode == MODE_COUNTDOWN || mode == MODE_RUN || mode == MODE_COAST) sim_sound(pcm, 800);
    double d = ms();
    rules[n] = b - a; scene[n] = c - b; sound[n] = d - c; all[n++] = d - a;
    for (unsigned r = 0; r < VG_RANGES; r++) for (unsigned i = 0; i < vg_frame_dirty.count[r]; i++) bytes += vg_frame_dirty.span[r][i].end - vg_frame_dirty.span[r][i].offset;
    const VgDraw *draws = vg_range(VG_DRAW);
    unsigned work = 0;
    for (int i = 0; i < D_COUNT; i++) work += draws[i].count * draws[i].instances;
    if (work > heaviest) heaviest = work;
    total_work += work;
#define MOST(x) if (scene_stats.x > most.x) most.x = scene_stats.x;
    MOST(quads) MOST(inks) MOST(puffs) MOST(gas) MOST(sheets)
    if (scene_stats.full || vg_seal()) return fail(f);
    memset(&vg_frame_dirty, 0, sizeof vg_frame_dirty);
  }
  printf("%d frames drawn of %d, CPU time of the one game thread\n", n, frames);
  show("rules", rules, n); show("scene", scene, n); show("sound", sound, n); show("total", all, n);
  printf("most in a frame: %u faces, %u ink lines, %u puffs, %u exhaust quads, %u letters; %u vertex runs (%.0f on average) in %d draws\n", most.quads, most.inks, most.puffs, most.gas, most.sheets, heaviest, total_work / n, D_COUNT);
  printf("sent to the GPU: %.0f KB a frame\n", bytes / n / 1024);
  return 0;
}
