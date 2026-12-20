/* MiniCraft DC - juego tipo Minecraft para Dreamcast (KallistiOS)
   Creativo / Survival, 1-2 jugadores (pantalla dividida).
   Controles (mando Dreamcast; en la Game Stick el mando se mapea a este):
   Stick = mover | Cruceta = mirar | A = saltar (creativo: doble toque = volar)
   X = romper / golpear | B = colocar | L / R = bloque anterior / siguiente
   Y = crafteo (survival) / bajar (volando) | Start = reaparecer */
#include <kos.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

KOS_INIT_FLAGS(INIT_DEFAULT);

#define WX 96
#define WY 32
#define WZ 96
#define SEA 9
#define NEAR 0.15f
#define PI 3.14159265f

enum { AIR, GRASS, DIRT, STONE, COBBLE, SAND, SANDSTONE, LOG, LEAVES, PLANKS, GLASS,
       BRICK, COAL, IRON, GOLD, DIAMOND, SNOW, WATER, CACTUS, BEDROCK, WOOL_R, WOOL_B,
       OBSIDIAN, NB };

typedef struct { uint8_t t[3], s[3], b[3]; int hard; } BI;
#define K(r,g,b) {r,g,b}
static const BI BT[NB] = {
 {K(0,0,0),K(0,0,0),K(0,0,0),0},
 {K(90,170,60),K(118,98,60),K(110,80,50),20},      /* GRASS */
 {K(115,85,55),K(115,85,55),K(115,85,55),15},      /* DIRT */
 {K(125,125,125),K(120,120,120),K(115,115,115),60},/* STONE */
 {K(105,105,105),K(98,98,98),K(92,92,92),60},      /* COBBLE */
 {K(219,207,150),K(215,203,146),K(210,198,140),12},/* SAND */
 {K(215,200,140),K(200,185,125),K(190,175,115),40},/* SANDSTONE */
 {K(150,115,70),K(95,70,40),K(150,115,70),45},     /* LOG */
 {K(45,125,40),K(40,115,36),K(35,105,32),6},       /* LEAVES */
 {K(170,135,80),K(165,130,76),K(160,125,72),35},   /* PLANKS */
 {K(190,225,235),K(180,215,228),K(175,210,222),10},/* GLASS */
 {K(150,70,60),K(140,64,54),K(130,58,50),70},      /* BRICK */
 {K(85,85,90),K(80,80,85),K(75,75,80),60},         /* COAL */
 {K(175,145,125),K(165,135,115),K(155,125,105),80},/* IRON */
 {K(225,195,60),K(215,185,55),K(205,175,50),80},   /* GOLD */
 {K(80,215,215),K(70,200,200),K(60,190,190),100},  /* DIAMOND */
 {K(240,245,250),K(225,230,240),K(115,85,55),8},   /* SNOW */
 {K(40,90,200),K(35,80,185),K(30,70,170),0},       /* WATER */
 {K(60,135,60),K(40,112,50),K(40,112,50),15},      /* CACTUS */
 {K(50,50,50),K(45,45,45),K(40,40,40),255},        /* BEDROCK */
 {K(200,40,40),K(190,36,36),K(180,32,32),12},      /* WOOL_R */
 {K(50,70,200),K(46,64,190),K(42,58,180),12},      /* WOOL_B */
 {K(30,15,50),K(26,12,44),K(22,10,40),120},        /* OBSIDIAN */
};

static uint8_t W[WX][WY][WZ];
static uint8_t TOP[WX][WZ];
static uint32_t SEED = 1337;

static inline uint32_t hsh(int x, int y, int z) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u + SEED * 911u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
static inline float rnd(int x, int y, int z) { return (hsh(x, y, z) & 0xFFFF) / 65535.0f; }
static float noise2(float x, float z) {
  int xi = (int)floorf(x), zi = (int)floorf(z);
  float fx = x - xi, fz = z - zi;
  fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
  float a = rnd(xi, 7, zi), b = rnd(xi + 1, 7, zi), c = rnd(xi, 7, zi + 1), d = rnd(xi + 1, 7, zi + 1);
  return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}

static inline int inb(int x, int y, int z) { return x >= 0 && x < WX && y >= 0 && y < WY && z >= 0 && z < WZ; }
static inline int get(int x, int y, int z) {
  if (y < 0) return BEDROCK;
  if (y >= WY) return AIR;
  if (x < 0 || x >= WX || z < 0 || z >= WZ) return BEDROCK;
  return W[x][y][z];
}
static inline int solid(int b) { return b != AIR && b != WATER; }
static void coltop(int x, int z) { int y = WY - 1; while (y > 0 && W[x][y][z] == AIR) y--; TOP[x][z] = y; }
static void setb(int x, int y, int z, int b) { if (!inb(x, y, z)) return; W[x][y][z] = b; coltop(x, z); }

static void gen(void) {
  memset(W, 0, sizeof W);
  for (int x = 0; x < WX; x++) for (int z = 0; z < WZ; z++) {
    float n = noise2(x * .045f, z * .045f) * .62f + noise2(x * .11f, z * .11f) * .28f + noise2(x * .3f, z * .3f) * .10f;
    int h = 4 + (int)(n * 17); if (h > WY - 8) h = WY - 8;
    float bio = noise2(x * .018f + 40, z * .018f + 40);
    int top = GRASS;
    if (h <= SEA + 1 || bio < .33f) top = SAND; else if (bio > .72f || h > 17) top = SNOW;
    for (int y = 0; y <= h; y++) {
      int b;
      if (y == 0) b = BEDROCK;
      else if (y < h - 3) {
        float r = rnd(x, y, z); b = STONE;
        if (y < 8 && r < .004f) b = DIAMOND;
        else if (y < 12 && r < .012f) b = GOLD;
        else if (y < 16 && r < .03f) b = IRON;
        else if (r < .06f) b = COAL;
        else if (y < 5 && r > .995f) b = OBSIDIAN;
      } else if (y < h) b = (top == SAND) ? ((y < h - 1) ? SANDSTONE : SAND) : DIRT;
      else b = top;
      W[x][y][z] = b;
    }
    for (int y = h + 1; y <= SEA; y++) W[x][y][z] = WATER;
  }
  for (int x = 0; x < WX; x++) for (int z = 0; z < WZ; z++) coltop(x, z);
  srand(SEED);
  for (int i = 0; i < 70; i++) { /* cuevas */
    int cx = rand() % WX, cy = 3 + rand() % 10, cz = rand() % WZ, r = 2 + rand() % 2;
    for (int dx = -r; dx <= r; dx++) for (int dy = -r; dy <= r; dy++) for (int dz = -r; dz <= r; dz++) {
      int x = cx + dx, y = cy + dy, z = cz + dz;
      if (dx * dx + dy * dy + dz * dz > r * r || !inb(x, y, z) || y < 1) continue;
      if (y >= TOP[x][z] - 3) continue;
      if (W[x][y][z] != BEDROCK && W[x][y][z] != WATER) W[x][y][z] = AIR;
    }
  }
  for (int x = 3; x < WX - 3; x++) for (int z = 3; z < WZ - 3; z++) {
    int y = TOP[x][z], b = W[x][y][z];
    if ((b == GRASS && rnd(x, 99, z) < .012f) || (b == SNOW && rnd(x, 99, z) < .005f)) { /* arboles */
      int th = 4 + (hsh(x, 3, z) & 1);
      for (int ly = th - 1; ly <= th + 1; ly++) {
        int r = (ly > th) ? 1 : 2;
        for (int dx = -r; dx <= r; dx++) for (int dz = -r; dz <= r; dz++) {
          if (r == 2 && abs(dx) == 2 && abs(dz) == 2) continue;
          if (y + 1 + ly < WY && W[x + dx][y + 1 + ly][z + dz] == AIR) W[x + dx][y + 1 + ly][z + dz] = LEAVES;
        }
      }
      for (int ly = 0; ly < th + 1 && y + 1 + ly < WY; ly++) W[x][y + 1 + ly][z] = LOG;
    } else if (b == SAND && y > SEA && rnd(x, 55, z) < .01f) { /* cactus */
      int ch = 1 + (hsh(x, 5, z) % 3);
      for (int ly = 1; ly <= ch && y + ly < WY; ly++) W[x][y + ly][z] = CACTUS;
    } else if (b == GRASS && rnd(x, 77, z) < .0012f) { /* mini torre de ladrillo y lana */
      for (int ly = 1; ly <= 3; ly++) W[x][y + ly][z] = (ly == 3) ? WOOL_R : BRICK;
    }
  }
  for (int x = 0; x < WX; x++) for (int z = 0; z < WZ; z++) coltop(x, z);
}

/* ---------- camara y render ---------- */
typedef struct { float x, y, z, cy, sy, cp, sp, vx, vy, vw, vh, f; } Cam;
typedef struct { float x, y, z, u, v; } V3;
typedef struct { float x, y, w, u, v; } V2;
static pvr_poly_hdr_t HDR, HDRT;
static uint32_t OARGB = 0;
static int g_tex = 0;
static float SKY[3] = {.5f, .7f, 1.f};
static float LIGHT = 1.0f, HUDZ = 100.0f;

static V3 xf(const Cam *c, float wx, float wy, float wz) {
  float dx = wx - c->x, dy = wy - c->y, dz = wz - c->z;
  float cx = dx * c->cy - dz * c->sy, z0 = dx * c->sy + dz * c->cy;
  V3 r; r.u = 0; r.v = 0; r.x = cx; r.y = dy * c->cp - z0 * c->sp; r.z = dy * c->sp + z0 * c->cp; return r;
}
static void sub(const V2 *p, int n, float r, float g, float b) {
  pvr_vertex_t v; v.argb = PVR_PACK_COLOR(1.0f, r, g, b); v.oargb = OARGB;
  int lo = 1, hi = n - 1, idx;
  for (int k = 0; k < n; k++) {
    if (k == 0) idx = 0; else if (k & 1) idx = lo++; else idx = hi--;
    v.flags = (k == n - 1) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
    v.x = p[idx].x; v.y = p[idx].y; v.z = p[idx].w; v.u = p[idx].u / p[idx].w; v.v = p[idx].v / p[idx].w;
    pvr_prim(&v, sizeof(v));
  }
}
static int clip2d(const V2 *in, int n, V2 *out, int ax, float bd, int sg) {
  int m = 0;
  for (int i = 0; i < n; i++) {
    V2 p = in[i], q = in[(i + 1) % n];
    float pv = ((ax ? p.y : p.x) - bd) * sg, qv = ((ax ? q.y : q.x) - bd) * sg;
    int pi = pv >= 0, qi = qv >= 0;
    if (pi) out[m++] = p;
    if (pi != qi) { float t = pv / (pv - qv); V2 r; r.x = p.x + (q.x - p.x) * t; r.y = p.y + (q.y - p.y) * t; r.w = p.w + (q.w - p.w) * t; r.u = p.u + (q.u - p.u) * t; r.v = p.v + (q.v - p.v) * t; out[m++] = r; }
  }
  return m;
}
static void poly(const Cam *c, float q[4][3], const float uv[4][2], float r, float g, float b) {
  V3 cv[4], a[8]; int n = 0;
  for (int i = 0; i < 4; i++) { cv[i] = xf(c, q[i][0], q[i][1], q[i][2]); cv[i].u = uv ? uv[i][0] : 0; cv[i].v = uv ? uv[i][1] : 0; }
  for (int i = 0; i < 4; i++) {
    V3 p = cv[i], s = cv[(i + 1) & 3];
    int pin = p.z >= NEAR, sin_ = s.z >= NEAR;
    if (pin) a[n++] = p;
    if (pin != sin_) { float t = (NEAR - p.z) / (s.z - p.z); V3 m = { p.x + (s.x - p.x) * t, p.y + (s.y - p.y) * t, NEAR, p.u + (s.u - p.u) * t, p.v + (s.v - p.v) * t }; a[n++] = m; }
  }
  if (n < 3) return;
  V2 s1[8], b1[16], b2[16];
  for (int i = 0; i < n; i++) { s1[i].x = c->vx + c->vw * .5f + a[i].x / a[i].z * c->f; s1[i].y = c->vy + c->vh * .5f - a[i].y / a[i].z * c->f; s1[i].w = 1.0f / a[i].z; s1[i].u = a[i].u * s1[i].w; s1[i].v = a[i].v * s1[i].w; }
  float x0 = c->vx, x1 = c->vx + c->vw, y0 = c->vy, y1 = c->vy + c->vh;
  n = clip2d(s1, n, b1, 0, x0, 1); if (n < 3) return;
  n = clip2d(b1, n, b2, 0, x1, -1); if (n < 3) return;
  n = clip2d(b2, n, b1, 1, y0, 1); if (n < 3) return;
  n = clip2d(b1, n, b2, 1, y1, -1); if (n < 3) return;
  sub(b2, n, r, g, b);
}
static const int FV[6][4][3] = {
  {{1,0,0},{1,1,0},{1,1,1},{1,0,1}}, {{0,0,1},{0,1,1},{0,1,0},{0,0,0}},
  {{0,1,0},{0,1,1},{1,1,1},{1,1,0}}, {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
  {{1,0,1},{1,1,1},{0,1,1},{0,0,1}}, {{0,0,0},{0,1,0},{1,1,0},{1,0,0}} };
static const int DX[6] = {1,-1,0,0,0,0}, DY[6] = {0,0,1,-1,0,0}, DZ[6] = {0,0,0,0,1,-1};
static const float SH[6] = {.82f,.82f,1.0f,.5f,.7f,.7f};

static void box_face(const Cam *c, float ox, float oy, float oz, float sx, float sy, float sz, int f, float r, float g, float b) {
  float q[4][3];
  for (int i = 0; i < 4; i++) { q[i][0] = ox + FV[f][i][0] * sx; q[i][1] = oy + FV[f][i][1] * sy; q[i][2] = oz + FV[f][i][2] * sz; }
  float s = SH[f] * LIGHT;
  poly(c, q, NULL, r * s, g * s, b * s);
}
static void box(const Cam *c, float ox, float oy, float oz, float sx, float sy, float sz, int R, int G, int B) {
  for (int f = 0; f < 6; f++) box_face(c, ox, oy, oz, sx, sy, sz, f, R / 255.f, G / 255.f, B / 255.f);
}

/* ---------- texturas generadas por codigo (atlas 256x128, tiles 16x16) ---------- */
static uint16_t TX[128 * 256] __attribute__((aligned(32)));
static inline uint16_t p565(int r, int g, int b) {
  if (r < 0) r = 0; if (r > 255) r = 255; if (g < 0) g = 0; if (g > 255) g = 255; if (b < 0) b = 0; if (b > 255) b = 255;
  return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
static void maketex(void) {
  for (int t = 1; t < NB; t++) for (int k = 0; k < 3; k++) {
    int idx = t * 3 + k, tx0 = (idx & 15) * 16, ty0 = (idx >> 4) * 16;
    const uint8_t *bc = k == 0 ? BT[t].t : k == 2 ? BT[t].b : BT[t].s;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
      int r = bc[0], g = bc[1], b = bc[2];
      uint32_t h = hsh(x + t * 31, y + k * 17, t);
      int nz = (int)(h & 31) - 16, dk = 0;
      switch (t) {
        case GRASS: if (k == 1) { if (y < 3 + (int)((h >> 8) & 1)) { r = 90; g = 170; b = 60; } } else if (k == 0 && ((h >> 6) & 7) == 0) g += 25; break;
        case SNOW: if (k == 1 && y >= 4 + (int)((h >> 8) & 1)) { r = 115; g = 85; b = 55; } break;
        case STONE: if ((h & 63) == 0) dk = 28; break;
        case COBBLE: if (x % 8 == 0 || (y + (x / 8) * 4) % 8 == 0) dk = 40; break;
        case BRICK: if (y % 4 == 3 || (x + ((y / 4) % 2) * 4) % 8 == 7) { r = 190; g = 185; b = 175; nz /= 2; } break;
        case PLANKS: if (y % 4 == 3) dk = 40; if ((x + (y / 4) * 5) % 16 == 0) dk = 30; break;
        case LOG:
          if (k == 1) { if (x % 4 < 2) dk = 18; if ((h & 15) == 0) dk = 35; }
          else { int dx = x - 8, dy = y - 8, d = (int)sqrtf(dx * dx + dy * dy + .5f); if (d % 3 == 0) dk = 22; if (d > 6) { r = 95; g = 70; b = 40; } }
          break;
        case LEAVES: if ((h & 7) < 2) dk = 40; else if ((h & 7) == 7) dk = -20; break;
        case COAL: case IRON: case GOLD: case DIAMOND: {
          r = 125; g = 125; b = 125;
          if ((hsh((x & ~1) + t * 7, y & ~1, t + k) & 7) < 3) {
            if (t == COAL) { r = 45; g = 45; b = 48; } else if (t == IRON) { r = 215; g = 170; b = 140; } else { r = bc[0]; g = bc[1]; b = bc[2]; }
          }
        } break;
        case GLASS:
          if (x == 0 || y == 0 || x == 15 || y == 15) { r = 235; g = 250; b = 255; }
          else if ((x == y || x == y + 1) && x < 7) { r = 245; g = 252; b = 255; } else nz = 0;
          break;
        case WATER: if (((x + y * 2 + (int)((h >> 10) & 3)) % 8) < 2) { r += 30; g += 40; b += 30; } break;
        case CACTUS:
          if (k == 1) { if (x % 5 == 2) dk = 25; if ((h & 31) == 0) { r = 230; g = 230; b = 200; } }
          else if (x == 0 || y == 0 || x == 15 || y == 15) dk = 25;
          break;
        case WOOL_R: case WOOL_B: if ((x + y) & 1) dk = 14; break;
        case OBSIDIAN: if ((h & 31) == 0) { r += 50; g += 25; b += 90; } break;
        case BEDROCK: nz *= 2; break;
        case SANDSTONE: if (k == 1 && y % 5 == 4) dk = 18; break;
        default: break;
      }
      int m = nz / 2 - dk;
      TX[(ty0 + y) * 256 + tx0 + x] = p565(r + m, g + m, b + m);
    }
  }
}
static void tface(const Cam *c, int x, int y, int z, int f, int t, float br) {
  int idx = t * 3 + (f == 2 ? 0 : f == 3 ? 2 : 1);
  float u0 = (idx & 15) / 16.f + .003f, v0 = (idx >> 4) / 8.f + .003f, du = 1 / 16.f - .006f, dv = 1 / 8.f - .006f;
  float q[4][3], uv[4][2];
  for (int i = 0; i < 4; i++) {
    int cx = FV[f][i][0], cy = FV[f][i][1], cz = FV[f][i][2];
    q[i][0] = x + cx; q[i][1] = y + cy; q[i][2] = z + cz;
    float uu = (f < 2) ? cz : cx, vv = (f == 2 || f == 3) ? cz : 1 - cy;
    uv[i][0] = u0 + uu * du; uv[i][1] = v0 + vv * dv;
  }
  if (!g_tex) { const uint8_t *col = (f == 2) ? BT[t].t : (f == 3) ? BT[t].b : BT[t].s; poly(c, q, NULL, col[0] / 255.f * br, col[1] / 255.f * br, col[2] / 255.f * br); return; }
  poly(c, q, uv, br, br, br);
}

static void draw_world(const Cam *c, int R) {
  int px = (int)c->x, pz = (int)c->z;
  int x0 = px - R < 0 ? 0 : px - R, x1 = px + R >= WX ? WX - 1 : px + R;
  int z0 = pz - R < 0 ? 0 : pz - R, z1 = pz + R >= WZ ? WZ - 1 : pz + R;
  for (int x = x0; x <= x1; x++) for (int z = z0; z <= z1; z++) {
    int dd = (x - px) * (x - px) + (z - pz) * (z - pz);
    if (dd > R * R) continue;
    if (c->cp > 0.6f) { float zz = (x + .5f - c->x) * c->sy + (z + .5f - c->z) * c->cy; if (zz < -2.5f) continue; }
    int yt = TOP[x][z];
    float fg = (sqrtf((float)dd) - R * .55f) / (R * .45f); if (fg < 0) fg = 0; if (fg > 1) fg = 1;
    OARGB = PVR_PACK_COLOR(1.0f, SKY[0] * fg, SKY[1] * fg, SKY[2] * fg);
    for (int y = 0; y <= yt; y++) {
      int b = W[x][y][z]; if (!b) continue;
      float v = .90f + .10f * ((hsh(x, y, z) & 255) / 255.f);
      for (int f = 0; f < 6; f++) {
        int nb = get(x + DX[f], y + DY[f], z + DZ[f]);
        if (!(nb == AIR || (nb == WATER && b != WATER) || (nb == GLASS && b != GLASS))) continue;
        tface(c, x, y, z, f, b, v * SH[f] * LIGHT * (1.f - fg));
      }
    }
  }
}

/* ---------- jugadores y mobs ---------- */
typedef struct {
  float x, y, z, vy, yaw, pitch, hp, hpt, prog, lastA, bk;
  int on, fly, sel, inv[NB], tx, ty, tz, mining;
  uint32_t pb; int pl, pr;
} P;
typedef struct { int alive; float x, y, z, vy, hp, cd, hurt; } Z;
static P Pl[2]; static int g_np = 1, g_surv = 0, g_ctl = 0; static Z Zs[8];
static float g_time = 60;
static float spx, spz;

static int coll(float x, float y, float z) {
  static const float oy[3] = {0, .9f, 1.75f};
  for (int i = 0; i < 3; i++) for (int a = -1; a <= 1; a += 2) for (int c = -1; c <= 1; c += 2)
    if (solid(get((int)floorf(x + a * .3f), (int)floorf(y + oy[i]), (int)floorf(z + c * .3f)))) return 1;
  return 0;
}
static void move_body(float *x, float *y, float *z, float *vy, float vx, float vz, float dt, int *on, float *land, int *blocked) {
  float nx = *x + vx * dt, nz = *z + vz * dt; *blocked = 0;
  if (!coll(nx, *y, *z)) *x = nx; else *blocked = 1;
  if (!coll(*x, *y, nz)) *z = nz; else *blocked = 1;
  float ny = *y + *vy * dt; *land = 0; *on = 0;
  if (!coll(*x, ny, *z)) *y = ny;
  else { if (*vy < 0) { *land = -*vy; *y = floorf(ny) + 1.002f; *on = 1; } *vy = 0; }
}
static int stepsel(const P *p, int from, int dir) {
  for (int k = 1; k <= NB; k++) {
    int t = (((from - 1 + dir * k) % (NB - 1)) + (NB - 1)) % (NB - 1) + 1;
    if (t == WATER) continue;
    if (!g_surv || p->inv[t] > 0) return t;
  }
  return 0;
}
static int ray(const P *p, int *hx, int *hy, int *hz, int *qx, int *qy, int *qz) {
  float ex = p->x, ey = p->y + 1.6f, ez = p->z, cp = cosf(p->pitch);
  float dx = sinf(p->yaw) * cp, dy = sinf(p->pitch), dz = cosf(p->yaw) * cp;
  int lx = (int)floorf(ex), ly = (int)floorf(ey), lz = (int)floorf(ez);
  for (float t = .05f; t < 5.0f; t += .04f) {
    int x = (int)floorf(ex + dx * t), y = (int)floorf(ey + dy * t), z = (int)floorf(ez + dz * t);
    if (x == lx && y == ly && z == lz) continue;
    int b = get(x, y, z);
    if (b != AIR && b != WATER) { *hx = x; *hy = y; *hz = z; *qx = lx; *qy = ly; *qz = lz; return b; }
    lx = x; ly = y; lz = z;
  }
  return 0;
}
static int player_in_cell(int x, int y, int z) {
  for (int i = 0; i < g_np; i++) {
    P *p = &Pl[i];
    if (p->x + .3f > x && p->x - .3f < x + 1 && p->z + .3f > z && p->z - .3f < z + 1 && p->y + 1.8f > y && p->y < y + 1) return 1;
  }
  return 0;
}
static void respawn(P *p, int i, int clear) {
  int x = (int)spx + i * 2, z = (int)spz;
  p->x = x + .5f; p->z = z + .5f; p->y = TOP[x][z] + 1.5f; p->vy = 0; p->hp = 10; p->fly = 0;
  if (clear) memset(p->inv, 0, sizeof p->inv);
}
static void craft(P *p) {
  int s = p->sel;
  if (s == LOG && p->inv[LOG] >= 1) { p->inv[LOG]--; p->inv[PLANKS] += 4; }
  else if (s == SAND && p->inv[SAND] >= 1 && p->inv[COAL] >= 1) { p->inv[SAND]--; p->inv[COAL]--; p->inv[GLASS]++; }
  else if (s == COBBLE && p->inv[COBBLE] >= 4) { p->inv[COBBLE] -= 4; p->inv[BRICK] += 3; }
  else if (s == SAND && p->inv[SAND] >= 4) { p->inv[SAND] -= 4; p->inv[SANDSTONE] += 4; }
  else if (s == LEAVES && p->inv[LEAVES] >= 4) { p->inv[LEAVES] -= 4; p->inv[WOOL_B] += 1; }
  if (g_surv && (p->sel == 0 || p->inv[p->sel] == 0)) p->sel = stepsel(p, p->sel ? p->sel : 1, 1);
}
static int hit_zombie(P *p) {
  float cp = cosf(p->pitch), dx = sinf(p->yaw) * cp, dy = sinf(p->pitch), dz = cosf(p->yaw) * cp;
  for (int i = 0; i < 8; i++) if (Zs[i].alive) {
    float vx = Zs[i].x - p->x, vy = Zs[i].y + .9f - (p->y + 1.6f), vz = Zs[i].z - p->z;
    float d = sqrtf(vx * vx + vy * vy + vz * vz);
    if (d < 3.3f && d > .01f && (vx * dx + vy * dy + vz * dz) / d > .82f) {
      Zs[i].hp -= 2; Zs[i].vy = 5; Zs[i].hurt = .3f; Zs[i].x += vx / d * .6f; Zs[i].z += vz / d * .6f; return 1;
    }
  }
  return 0;
}

static void upd_player(P *p, cont_state_t *st, float dt, float now) {
  if (!st) return;
  uint32_t b = st->buttons, pr = b & ~p->pb; p->pb = b;
  int look = g_ctl ? 1 : (st->rtrig > 140);
  if (look) {
    if (b & CONT_DPAD_LEFT) p->yaw -= 2.2f * dt;
    if (b & CONT_DPAD_RIGHT) p->yaw += 2.2f * dt;
    if (b & CONT_DPAD_UP) p->pitch += 1.5f * dt;
    if (b & CONT_DPAD_DOWN) p->pitch -= 1.5f * dt;
  }
  if (p->pitch > 1.4f) p->pitch = 1.4f; if (p->pitch < -1.4f) p->pitch = -1.4f;
  float fy = abs(st->joyy) > 14 ? -st->joyy / 128.f : 0, sx = abs(st->joyx) > 14 ? st->joyx / 128.f : 0;
  if (!g_ctl && !look) {
    if (b & CONT_DPAD_UP) fy = 1; else if (b & CONT_DPAD_DOWN) fy = -1;
    if (b & CONT_DPAD_RIGHT) sx = 1; else if (b & CONT_DPAD_LEFT) sx = -1;
  }
  int inw = get((int)floorf(p->x), (int)floorf(p->y + .3f), (int)floorf(p->z)) == WATER;
  float spd = p->fly ? 9.f : inw ? 2.5f : 4.3f, sy = sinf(p->yaw), cy = cosf(p->yaw);
  float mx = (fy * sy + sx * cy) * spd, mz = (fy * cy - sx * sy) * spd;
  if ((pr & CONT_A) && !g_surv) { if (now - p->lastA < .3f) { p->fly = !p->fly; p->vy = 0; } p->lastA = now; }
  if (p->fly) p->vy = ((b & CONT_A) ? 7.f : 0) - ((g_ctl ? (b & CONT_Y) : (st->ltrig > 140)) ? 7.f : 0);
  else {
    p->vy -= 28.f * dt; if (p->vy < -40) p->vy = -40;
    if (inw) { if (b & CONT_A) p->vy = 3.2f; else if (p->vy < -2.5f) p->vy = -2.5f; }
    else if ((b & CONT_A) && p->on) p->vy = 8.6f;
  }
  float land, ox = p->x, oz = p->z; int blk;
  move_body(&p->x, &p->y, &p->z, &p->vy, mx, mz, dt, &p->on, &land, &blk);
  if (g_np == 2) { /* limite de distancia entre jugadores: 20 bloques */
    P *o = &Pl[p == &Pl[0]]; float dx = p->x - o->x, dz = p->z - o->z, odx = ox - o->x, odz = oz - o->z;
    if (dx * dx + dz * dz > 400.f && odx * odx + odz * odz < dx * dx + dz * dz) { p->x = ox; p->z = oz; }
  }
  if (g_surv && land > 14) p->hp -= (land - 13) * .45f;
  if (p->fly && p->on) p->fly = 0;
  /* seleccion */
  int lt = st->ltrig > 140, rt = st->rtrig > 140;
  int prv, nxt, both = (lt && rt) && !(p->pl && p->pr);
  if (g_ctl) { prv = lt && !p->pl; nxt = rt && !p->pr; } else { prv = lt && !p->pl && !p->fly && !rt; nxt = (pr & CONT_Y) != 0; }
  if (prv) p->sel = stepsel(p, p->sel ? p->sel : 1, -1);
  if (nxt) p->sel = stepsel(p, p->sel ? p->sel : 0, 1);
  p->pl = lt; p->pr = rt;
  if (!p->sel) p->sel = g_surv ? 0 : GRASS;
  if (g_surv && p->sel && p->inv[p->sel] == 0) p->sel = stepsel(p, p->sel, 1);
  if ((g_ctl ? (pr & CONT_Y) : (pr & CONT_START)) && g_surv) craft(p);
  if (g_ctl ? (pr & CONT_START) : both) respawn(p, p == &Pl[1], 0);
  /* interaccion */
  int hx, hy, hz, qx, qy, qz, bt = ray(p, &hx, &hy, &hz, &qx, &qy, &qz), mob = 0;
  if ((pr & CONT_X) && g_surv) mob = hit_zombie(p);
  if (bt && (b & CONT_X) && !mob) {
    if (!p->mining || p->tx != hx || p->ty != hy || p->tz != hz) { p->prog = 0; p->tx = hx; p->ty = hy; p->tz = hz; p->mining = 1; }
    p->prog += dt * 30.f;
    int need = g_surv ? BT[bt].hard : 5;
    if (bt != BEDROCK && p->prog >= need) {
      if (g_surv) { int d = (bt == STONE) ? COBBLE : (bt == GRASS) ? DIRT : (bt == LEAVES || bt == WATER) ? 0 : bt; if (d) p->inv[d]++; if (!p->sel) p->sel = d; }
      setb(hx, hy, hz, AIR); p->prog = 0;
    }
  } else { p->mining = 0; p->prog = 0; }
  p->bk -= dt;
  if (bt && (b & CONT_B) && ((pr & CONT_B) || p->bk <= 0) && p->sel && (!g_surv || p->inv[p->sel] > 0)) {
    if (inb(qx, qy, qz) && !solid(get(qx, qy, qz)) && !player_in_cell(qx, qy, qz)) {
      setb(qx, qy, qz, p->sel); if (g_surv) p->inv[p->sel]--; p->bk = .25f;
    }
  }
  if (g_surv) {
    if (p->hp < 10) { p->hpt += dt; if (p->hpt > 8) { p->hp += 1; p->hpt = 0; } }
    if (p->hp <= 0) respawn(p, p == &Pl[1], 1);
  }
}

static void upd_zombies(float dt) {
  static float spt = 0;
  int cnt = 0;
  for (int i = 0; i < 8; i++) if (Zs[i].alive) cnt++;
  spt += dt;
  if (g_surv && LIGHT < .5f && spt > 2.f && cnt < 2 + 2 * g_np) {
    spt = 0; P *t = &Pl[rand() % g_np];
    int x = (int)t->x + (rand() % 25) - 12, z = (int)t->z + (rand() % 25) - 12;
    if (x > 1 && x < WX - 1 && z > 1 && z < WZ - 1 && abs(x - (int)t->x) + abs(z - (int)t->z) > 9) {
      int y = TOP[x][z];
      if (solid(get(x, y, z))) for (int i = 0; i < 8; i++) if (!Zs[i].alive) { Zs[i] = (Z){1, x + .5f, y + 1.1f, z + .5f, 0, 6, 1, 0}; break; }
    }
  }
  for (int i = 0; i < 8; i++) {
    Z *e = &Zs[i]; if (!e->alive) continue;
    P *t = &Pl[0]; float bd = 1e9f;
    for (int j = 0; j < g_np; j++) { float d = fabsf(Pl[j].x - e->x) + fabsf(Pl[j].z - e->z); if (d < bd) { bd = d; t = &Pl[j]; } }
    float dx = t->x - e->x, dz = t->z - e->z, d = sqrtf(dx * dx + dz * dz);
    float vx = 0, vz = 0; if (d > .6f) { vx = dx / d * 2.3f; vz = dz / d * 2.3f; }
    e->vy -= 28.f * dt; int on, blk; float land;
    move_body(&e->x, &e->y, &e->z, &e->vy, vx, vz, dt, &on, &land, &blk);
    if (blk && on) e->vy = 8.f;
    e->cd -= dt; e->hurt -= dt;
    if (d < 1.1f && fabsf(t->y - e->y) < 1.6f && e->cd <= 0) { t->hp -= 1.5f; e->cd = 1.f; }
    if (LIGHT > .8f) e->hp -= dt * 1.5f;
    if (e->hp <= 0 || bd > 50) e->alive = 0;
  }
}

/* ---------- HUD ---------- */
static void rect(float x, float y, float w, float h, float r, float g, float b) {
  V2 q[4] = {{x, y, 0}, {x + w, y, 0}, {x + w, y + h, 0}, {x, y + h, 0}};
  HUDZ += .01f; for (int i = 0; i < 4; i++) q[i].w = HUDZ;
  sub(q, 4, r, g, b);
}
static void hud(const Cam *c, const P *p) {
  float cx = c->vx + c->vw * .5f, cyy = c->vy + c->vh * .5f;
  rect(cx - 8, cyy - 1, 16, 2, 1, 1, 1); rect(cx - 1, cyy - 8, 2, 16, 1, 1, 1);
  if (p->mining && p->prog > 0) { int need = g_surv ? BT[get(p->tx, p->ty, p->tz)].hard : 5; if (need < 1) need = 1; rect(cx - 20, cyy + 14, 40.f * (p->prog > need ? need : p->prog) / need, 3, 1, 1, .3f); }
  int slot[9] = {0}; slot[4] = p->sel;
  for (int dir = 1; dir >= -1; dir -= 2) {
    int prev = p->sel, stop = 0;
    for (int i = 1; i <= 4; i++) {
      int t = (stop || !prev) ? 0 : stepsel(p, prev, dir);
      if (t == p->sel) { t = 0; stop = 1; }
      slot[4 + dir * i] = t; if (t) prev = t;
    }
  }
  float y0 = c->vy + c->vh - 34;
  for (int i = 0; i < 9; i++) {
    float x0 = cx - 135 + i * 30;
    rect(x0, y0, 28, 28, i == 4 ? 1.f : .35f, i == 4 ? 1.f : .35f, i == 4 ? 1.f : .35f);
    rect(x0 + 2, y0 + 2, 24, 24, .12f, .12f, .12f);
    if (slot[i]) {
      const uint8_t *col = BT[slot[i]].t;
      rect(x0 + 4, y0 + 4, 20, 20, col[0] / 255.f, col[1] / 255.f, col[2] / 255.f);
      if (g_surv) { int n = p->inv[slot[i]]; rect(x0 + 4, y0 + 22, 20.f * (n > 64 ? 64 : n) / 64.f, 3, 1, 1, 0); }
    }
  }
  if (g_surv) for (int i = 0; i < 10; i++) { float on = p->hp > i; rect(c->vx + 8 + i * 15, c->vy + 8, 12, 12, on ? .9f : .25f, on ? .1f : .1f, on ? .1f : .1f); }
}

static void draw_entities(const Cam *c, int me) {
  for (int i = 0; i < 8; i++) if (Zs[i].alive) {
    Z *e = &Zs[i]; float h = e->hurt > 0;
    if (fabsf(e->x - c->x) + fabsf(e->z - c->z) > 26) continue;
    box(c, e->x - .25f, e->y, e->z - .12f, .5f, .7f, .24f, 40 + h * 200, 50, 140);
    box(c, e->x - .25f, e->y + .7f, e->z - .12f, .5f, .7f, .24f, 40 + h * 200, 130, 130);
    box(c, e->x - .22f, e->y + 1.4f, e->z - .22f, .44f, .44f, .44f, 60 + h * 190, 150, 60);
    box(c, e->x - .5f, e->y + .75f, e->z - .12f, .25f, .65f, .24f, 60 + h * 190, 150, 60);
    box(c, e->x + .25f, e->y + .75f, e->z - .12f, .25f, .65f, .24f, 60 + h * 190, 150, 60);
  }
  for (int j = 0; j < g_np; j++) if (j != me) {
    P *o = &Pl[j]; int r = j ? 60 : 210, g = j ? 120 : 110, b = j ? 220 : 50;
    box(c, o->x - .25f, o->y, o->z - .15f, .5f, .8f, .3f, 50, 50, 130);
    box(c, o->x - .25f, o->y + .8f, o->z - .15f, .5f, .6f, .3f, r, g, b);
    box(c, o->x - .22f, o->y + 1.4f, o->z - .22f, .44f, .44f, .44f, 230, 190, 150);
  }
}

static void render_view(int i, int R) {
  P *p = &Pl[i]; Cam c;
  c.x = p->x; c.y = p->y + 1.6f; c.z = p->z;
  c.cy = cosf(p->yaw); c.sy = sinf(p->yaw); c.cp = cosf(p->pitch); c.sp = sinf(p->pitch);
  c.vx = 0; c.vw = 640;
  if (g_np == 1) { c.vy = 0; c.vh = 480; c.f = 400; } else { c.vy = i ? 242 : 0; c.vh = 238; c.f = 290; }
  pvr_prim(&HDRT, sizeof(HDRT)); draw_world(&c, R); pvr_prim(&HDR, sizeof(HDR)); OARGB = 0; draw_entities(&c, i); hud(&c, p);
}

/* ---------- menu y main ---------- */
static cont_state_t *pad(int i) {
  maple_device_t *d = maple_enum_type(i, MAPLE_FUNC_CONTROLLER);
  return d ? (cont_state_t *)maple_dev_status(d) : NULL;
}
static void menu(void) {
  int sel = 0, warm = 90; uint32_t pb = 0;
  vid_set_mode(DM_640x480, PM_RGB565);
  for (;;) {
    cont_state_t *st = pad(0); uint32_t b = st ? st->buttons : 0, pr = b & ~pb; pb = b;
    if (warm > 0) { warm--; pr = 0; }
    if (pr & CONT_DPAD_DOWN) sel = (sel + 1) % 4;
    if (pr & CONT_DPAD_UP) sel = (sel + 3) % 4;
    if (pr & (CONT_DPAD_LEFT | CONT_DPAD_RIGHT)) { if (sel == 0) g_surv ^= 1; else if (sel == 1) g_np = 3 - g_np; else if (sel == 2) g_ctl ^= 1; else g_tex ^= 1; }
    if (pr & (CONT_A | CONT_START)) break;
    vid_waitvbl(); vid_clear(10, 25, 70);
    bfont_draw_str(vram_s + 60 * 640 + 200, 640, 0, "MINICRAFT DREAMCAST");
    bfont_draw_str(vram_s + 140 * 640 + 120, 640, 0, sel == 0 ? "> MODO:" : "  MODO:");
    bfont_draw_str(vram_s + 140 * 640 + 260, 640, 0, g_surv ? "SURVIVAL" : "CREATIVO");
    bfont_draw_str(vram_s + 180 * 640 + 120, 640, 0, sel == 1 ? "> JUGADORES:" : "  JUGADORES:");
    bfont_draw_str(vram_s + 180 * 640 + 300, 640, 0, g_np == 1 ? "1" : "2 (PANTALLA DIVIDIDA)");
    bfont_draw_str(vram_s + 220 * 640 + 120, 640, 0, sel == 2 ? "> CONTROL:" : "  CONTROL:");
    bfont_draw_str(vram_s + 220 * 640 + 260, 640, 0, g_ctl ? "CON STICK" : "SOLO CRUCETA");
    bfont_draw_str(vram_s + 260 * 640 + 120, 640, 0, sel == 3 ? "> GRAFICOS:" : "  GRAFICOS:");
    bfont_draw_str(vram_s + 260 * 640 + 280, 640, 0, g_tex ? "TEXTURAS (PRUEBA)" : "SIMPLES (SEGURO)");
    bfont_draw_str(vram_s + 300 * 640 + 60, 640, 0, "ARRIBA/ABAJO: OPCION  IZQ/DER: CAMBIAR  A: JUGAR");
    if (g_ctl) {
      bfont_draw_str(vram_s + 340 * 640 + 60, 640, 0, "STICK MOVER  CRUCETA MIRAR  A SALTAR");
      bfont_draw_str(vram_s + 370 * 640 + 60, 640, 0, "X ROMPER  B PONER  L/R BLOQUE  Y CRAFTEAR");
    } else {
      bfont_draw_str(vram_s + 340 * 640 + 60, 640, 0, "CRUCETA MOVER  R+CRUCETA MIRAR  A SALTAR");
      bfont_draw_str(vram_s + 370 * 640 + 60, 640, 0, "X ROMPER  B PONER  Y SIG.BLOQUE  L ANT.BLOQUE");
      bfont_draw_str(vram_s + 400 * 640 + 60, 640, 0, "START CRAFTEAR  L+R REAPARECER");
    }
  }
}

static void say(int line, const char *t) {
  bfont_draw_str(vram_s + (120 + line * 34) * 640 + 100, 640, 0, t);
  for (int i = 0; i < 40; i++) vid_waitvbl();
}

int main(int argc, char **argv) {
  menu();
  vid_clear(10, 25, 70);
  say(0, "1. GENERANDO MUNDO...");
  gen();
  say(1, "2. MUNDO LISTO");
  if (g_tex) { say(2, "3. CREANDO TEXTURAS..."); maketex(); say(3, "4. TEXTURAS LISTAS"); }
  { int found = 0; for (int r = 0; r < 40 && !found; r++) for (int dx = -r; dx <= r && !found; dx++) for (int dz = -r; dz <= r && !found; dz++) {
      if (abs(dx) != r && abs(dz) != r) continue;
      int x = WX / 2 + dx, z = WZ / 2 + dz;
      if (TOP[x][z] > SEA + 1 && solid(W[x][TOP[x][z]][z]) && TOP[x + 2][z] > SEA + 1) { spx = x; spz = z; found = 1; } }
    if (!found) { spx = WX / 2; spz = WZ / 2; } }
  for (int i = 0; i < 2; i++) { memset(&Pl[i], 0, sizeof(P)); respawn(&Pl[i], i, 1); Pl[i].yaw = 0; Pl[i].sel = g_surv ? 0 : GRASS; }
  say(4, "5. INICIANDO VIDEO...");
  pvr_init_defaults();
  pvr_poly_cxt_t cxt; pvr_poly_cxt_col(&cxt, PVR_LIST_OP_POLY); cxt.gen.culling = PVR_CULLING_NONE; pvr_poly_compile(&HDR, &cxt);
  pvr_ptr_t tex = NULL;
  if (g_tex) tex = pvr_mem_malloc(256 * 128 * 2);
  if (tex) {
    pvr_txr_load(TX, tex, 256 * 128 * 2);
    pvr_poly_cxt_txr(&cxt, PVR_LIST_OP_POLY, PVR_TXRFMT_RGB565 | PVR_TXRFMT_NONTWIDDLED, 256, 128, tex, PVR_FILTER_NEAREST);
    cxt.gen.culling = PVR_CULLING_NONE; cxt.gen.specular = 1; pvr_poly_compile(&HDRT, &cxt);
  } else { g_tex = 0; HDRT = HDR; }
  uint64_t last = timer_ms_gettime64();
  for (;;) {
    uint64_t nowms = timer_ms_gettime64(); float dt = (nowms - last) / 1000.f; last = nowms;
    if (dt < .016f) dt = .016f; if (dt > .1f) dt = .1f;
    g_time += dt;
    float ph = sinf(g_time * 2 * PI / 240.f);
    LIGHT = .55f + .5f * ph; if (LIGHT < .22f) LIGHT = .22f; if (LIGHT > 1) LIGHT = 1;
    for (int i = 0; i < g_np; i++) upd_player(&Pl[i], pad(i), dt, g_time);
    upd_zombies(dt);
    float k = (LIGHT - .22f) / .78f;
    SKY[0] = .02f + .43f * k; SKY[1] = .03f + .69f * k; SKY[2] = .08f + .92f * k;
    pvr_set_bg_color(SKY[0], SKY[1], SKY[2]);
    pvr_wait_ready(); pvr_scene_begin(); pvr_list_begin(PVR_LIST_OP_POLY);
    pvr_prim(&HDR, sizeof(HDR)); HUDZ = 100.f;
    for (int i = 0; i < g_np; i++) render_view(i, g_np == 1 ? 12 : 9);
    pvr_list_finish(); pvr_scene_finish();
  }
  return 0;
}
