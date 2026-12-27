/* Sunslip on the phone: touch, sound, vibration, saves and the clock. */
#include "../game-kit/vg_app.h"
#include "scene.h"
#include "sim.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#ifndef SAVE /* must be /data/<installed app name> or /data/<name>.*: the system hides every other path */
#define SAVE "/data/sun3d"
#endif
#define REFRESH (1e6 / 60)
static int speaker = -1, buzzer = -1, leave, quiet, shown_mode = -1, shown_mute = -1, felt;
static uint64_t last;
static double clock_ms = 1, owed;
static uint8_t saved[64];

static void store(void) {
  unsigned n;
  const void *now = sim_save(&n);
  if (n > sizeof saved || !memcmp(now, saved, n)) return;
  FILE *f = fopen(SAVE ".new", "wb"); /* the old file stays whole until the new one is */
  if (!f) return;
  int bad = fwrite(now, 1, n, f) != n;
  bad |= fclose(f) != 0;
  if (bad || rename(SAVE ".new", SAVE)) unlink(SAVE ".new");
  else memcpy(saved, now, n);
}
/* As many samples as time has passed. Falls silent a moment after the run stops. */
static void play(double us) {
  static int16_t pcm[2 * 4800];
  int mode = sim_mode(), on = mode > MODE_TITLE && mode < MODE_RESULT && !sim_muted();
  if (on && quiet > 5) owed = 1920; /* 40 ms in hand rides out a late frame */
  quiet = on ? 0 : quiet + 1;
  if (speaker < 0 || quiet > 5) return;
  owed += us * .048;
  int n = owed > 4800 ? 4800 : (int)owed;
  owed = owed > 4800 ? 0 : owed - n;
  sim_sound(pcm, n);
  if (write(speaker, pcm, (size_t)n * 4) < 0) return; /* full: this moment is dropped */
}
static void feel(void) {
  int kind, count = sim_event(&kind);
  if (count == felt) return;
  felt = count;
  /* The page asks for 36 to 40 ms on a crash and 12 ms otherwise; the phone has named strengths. */
  const char *say = kind == 5 || kind == 8 ? "haptic commit\n" : "haptic press\n";
  if (buzzer >= 0 && write(buzzer, say, strlen(say)) < 0) { close(buzzer); buzzer = -1; }
}
int vg_app_open(void) {
  FILE *f = fopen(SAVE, "rb");
  size_t n = f ? fread(saved, 1, sizeof saved, f) : 0;
  if (f) fclose(f);
  if (sim_open(saved, (unsigned)n)) return 1;
  scene_open();
  felt = sim_event(&(int){0});
  quiet = 6;
  buzzer = open("/dev/violet/sys", O_RDWR | O_NONBLOCK | O_CLOEXEC);
  speaker = open("/dev/violet/audio", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
  uint32_t format[4] = {48000, 2, 1, 0};
  if (speaker >= 0 && ioctl(speaker, 0x5610, format) < 0) { close(speaker); speaker = -1; }
  return 0;
}
void vg_app_event(const VgEvent *e) {
#ifndef SUNSLIP_DEMO
  if (e->type >= VG_TOUCH_DOWN && e->type <= VG_TOUCH_UP && sim_touch(e->type, (float)e->x, (float)e->y) == BUTTON_HOME) leave = 1;
#endif
}
void vg_app_focus(int focused) {
  last = 0;
  if (!focused) { sim_pause(); store(); }
}
#ifdef SUNSLIP_DEMO
/* Plays the recorded session, one refresh a frame, to measure the phone on the reference's own scenes. */
#include "demo.h"
static void demo(void) {
  static int frame, next;
  for (frame++; next < DEMO_EVENTS && demo_events[next].frame == frame; next++) sim_touch(demo_events[next].kind, demo_events[next].x, demo_events[next].y);
  leave = frame >= DEMO_FRAMES;
}
#endif
int vg_app_frame(uint64_t now) {
  double gone = last ? (double)(now - last) : REFRESH, turns = (double)(int)(gone / REFRESH + .5);
#ifdef SUNSLIP_DEMO
  demo();
  turns = 1;
#endif
  last = now;
  /* Whole refreshes: a frame that woke a little early or late still moves by one. */
  clock_ms += (turns < 1 ? 1 : turns) * (REFRESH * 1e-3);
  if (sim_frame(clock_ms, 1)) scene_draw(sim_memory());
  play(gone > 1e5 ? REFRESH : gone);
  feel();
  if (sim_mode() != shown_mode || sim_muted() != shown_mute) { shown_mode = sim_mode(); shown_mute = sim_muted(); store(); }
  if (scene_stats.full) fprintf(stderr, "sunslip: a drawing list is full\n");
  return leave;
}
void vg_app_close(void) { store(); }
