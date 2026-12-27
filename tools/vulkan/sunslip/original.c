/* The reference's own drawing, pixel loops and all, for a picture 72 rows taller: the true look of what
 * lies under the status icons. check.py moves the top edge of its loops from row 0 to row -UP and links
 * this with test.c in place of the renderer, so both draw the same moments of the same rules. */
#include "../game-kit/vg.h"
#include "scene.h"
#include "addresses.h"
#include <string.h>
enum { UP = VG_H - 1528 };
#include "engine.c"

SceneStats scene_stats;
VgDirty vg_frame_dirty;
void scene_open(void) { size(720, 1528); boot(1, 0); }
void scene_draw(const uint8_t *m) {
#define READ(name) memcpy(&name, m + AT_##name, sizeof name);
  STATE(READ)
  render();
}
int vg_open(void) { return 0; }
int vg_seal(void) { return 0; }
int vg_submit(void *bgra) { memcpy(bgra, tall, sizeof(U) * VG_W * VG_H); return 0; }
const char *vg_problem(void) { return ""; }
void *vg_range(unsigned range) { static VgDraw none[VG_DRAWS]; return none; }
