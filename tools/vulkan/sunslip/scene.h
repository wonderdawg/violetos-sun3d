#pragma once
#include <stdint.h>
void scene_open(void);                   /* fixed data: ground strips, tones, letters, indices */
void scene_draw(const uint8_t *memory);  /* this moment of the simulation, as GPU data */
typedef struct { unsigned quads, shadows, inks, puffs, clouds, runs, balls, gas, sheets; int full; } SceneStats;
extern SceneStats scene_stats;
/* What the scene code reads. The module lays out each of these as C does here. */
#define STATE(X) X(mode) X(prior) X(hot) X(pressed) X(mute) X(file) X(team) X(peak) X(smashes) X(high) X(place) X(wingLost) \
  X(raceTime) X(stageTime) X(elapsed) X(clockT) X(shake) X(kick) X(checkT) X(hitT) X(white) X(hitSide) X(velCam) X(panCam) \
  X(bankCam) X(trackY) X(camSlope) X(placePulse) X(smashed) X(debris)
