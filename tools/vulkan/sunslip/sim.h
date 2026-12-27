/* The reference's rules, run by its own module (translated to C, same bits). */
#pragma once
#include <stdint.h>
int sim_open(const void *save, unsigned bytes);  /* save: 12 bytes, or none */
/* Kinds 1 down, 2 move, 3 up; game pixels. Follows the page: buttons act when released.
 * Returns the button that was used, if any. */
enum { BUTTON_HOME = 7 };
int sim_touch(int kind, float x, float y);
int sim_button(int i, float *centre);            /* where a button is, or 0 if it is not shown */
void sim_pause(void);                            /* lost focus */
/* The page's own frame step. every = 0 keeps the browser's 30 pictures a second
 * on the title; 1 draws the title at the display's rate. Returns 1 if time moved. */
int sim_frame(double now_ms, int every);
int sim_mode(void);
int sim_muted(void);
int sim_event(int *kind);                        /* a count that rises with each jolt */
const void *sim_save(unsigned *bytes);
void sim_sound(int16_t *stereo, int frames);     /* 48 kHz, left and right */
const uint8_t *sim_memory(void);
enum { MODE_TITLE, MODE_COUNTDOWN, MODE_RUN, MODE_COAST, MODE_RESULT, MODE_PAUSED };
