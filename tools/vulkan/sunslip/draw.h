/* The reference's drawing calls, provided by scene.c as GPU data. Included by
 * the reference's own scene code in place of its pixel loops. */
static void line(P a, P b, U c, float w, float opacity);
static void dab(int x, int y, float z, U c, float a);
static void fill(P a, P b, P c, U ink);
static void quad(V a, V b, V c, V d, U ink);
static void ball(P p, float rx, float ry, U c, U edge, float thick);
static void nimbus(V a, float radius, float aspect, int fire, float luminous);
static void plume(int j);
static void type(const char *s, float x, float y, float h, float gap, int align, U col, int split);
static void wash(U c, float t);
static void render(void);
/* Marks prepare.py puts before single calls. */
#define RAISED 1.00002f
static int once;
static float lift;   /* above 1 while drawing a detail painted on the face before it */
static int shading;  /* a shadow on the ground, drawn over the ground's own ink */
#define DETAIL for (lift = RAISED, once = 1; once; lift = 1, once = 0)
#define SHADOW for (shading = 1; shading; shading = 0)
