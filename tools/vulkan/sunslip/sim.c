#include "sim.h"
#include "addresses.h"
#include "sun.h"
#include <math.h>
#include <string.h>
#include <sys/mman.h>
#define WIDTH 720
#define HEIGHT 1528
static uint8_t *m;
static double last;
static int button, held, repaint = 1, shown = -1;
static int word(uint32_t at) { int v; memcpy(&v, m + at, 4); return v; }
int sim_mode(void) { return word(AT_mode); }
int sim_muted(void) { return word(AT_mute); }
int sim_event(int *kind) { *kind = word(AT_jolt); return word(AT_eventId); }
const uint8_t *sim_memory(void) { return m; }
const void *sim_save(unsigned *bytes) { *bytes = sun_bytes(m); return m + sun_storage(m); }

int sim_open(const void *save, unsigned bytes) {
  /* Most of this is the page and depth arrays, which nothing here touches. */
  size_t size = ((size_t)SUN_PAGES << 16) + 65536;
  uint8_t *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (p == MAP_FAILED) return -1;
  m = p + 65536;
  sun_start(m, SUN_PAGES);
  sun_size(m, WIDTH, HEIGHT);
  sun_boot(m, 1, 0);
  sun_studioMode(m, 0);
  if (save && bytes == sun_bytes(m)) { memcpy(m + sun_storage(m), save, bytes); sun_restore(m); }
  return 0;
}
static int inside(int i, float x, float y) {
  float w = sun_bounds(m, i, 2), left = sun_bounds(m, i, 0), top = sun_bounds(m, i, 1);
  return w && x >= left * WIDTH && x < (left + w) * WIDTH && y >= top * HEIGHT && y < (top + sun_bounds(m, i, 3)) * HEIGHT;
}
int sim_button(int i, float *centre) {
  for (int k = 0; k < 2; k++) centre[k] = (sun_bounds(m, i, k) + .5f * sun_bounds(m, i, k + 2)) * (k ? HEIGHT : WIDTH);
  return sun_bounds(m, i, 2) > 0;
}
int sim_touch(int kind, float x, float y) {
  int title = sim_mode() == MODE_TITLE;
  repaint = 1;
  if (kind == 1) {
    if (button || held) return 0; /* one finger flies */
    for (int i = title ? 2 : 1; i <= 8; i++)
      if (inside(i, x, y)) { button = i; sun_hover(m, i, 1); return 0; }
    if (title) last = 0;
    sun_contact(m, 1, x, y);
    held = 1;
  } else if (button) {
    if (kind != 3) return 0;
    int pressed = button;
    button = held = 0;
    sun_hover(m, 0, 0);
    if (inside(pressed, x, y)) { sun_trigger(m, pressed); last = 0; return pressed; }
  } else if (held) {
    sun_contact(m, kind, x, y);
    if (kind == 3) held = 0;
  }
  return 0;
}
void sim_pause(void) { sun_pauseGame(m); button = held = 0; repaint = 1; last = 0; }
int sim_frame(double now, int every) {
  int mode = sim_mode();
  double gone = last ? now - last : 16.7;
  if (!repaint && mode == shown && (mode >= MODE_RESULT || (!every && gone < (mode == MODE_TITLE ? 30 : 10)))) return 0;
  sun_advance(m, (float)fmin(.14, gone * .001));
  last = now;
  repaint = 0;
  shown = sim_mode();
  return 1;
}
void sim_sound(int16_t *stereo, int frames) {
  int16_t *mid = (int16_t *)(m + sun_audio(m, (uint32_t)frames, 48000)), *side = (int16_t *)(m + sun_pan(m));
  for (int i = 0; i < frames; i++) {
    int l = mid[i] - side[i], r = mid[i] + side[i];
    stereo[2 * i] = (int16_t)(l < -32768 ? -32768 : l > 32767 ? 32767 : l);
    stereo[2 * i + 1] = (int16_t)(r < -32768 ? -32768 : r > 32767 ? 32767 : r);
  }
}
