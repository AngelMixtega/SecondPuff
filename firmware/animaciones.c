/* Las 5 animaciones. Toque corto = siguiente; mantener ~1 s = salir al menu. */
#include "base.h"
#define TITULO_MS 700
#define NE 48
typedef struct { int8_t x, y; uint8_t z, px, py, s; uint16_t c; } estrella_t;
static union { uint8_t b[1280]; estrella_t est[NE]; struct { int16_t gota[20]; uint8_t semilla[20], vel[20]; } ll; } *const u = (void *)mem_app;
_Static_assert(sizeof *u <= sizeof mem_app, "animaciones no cabe");
#define cual aj.anim
static uint32_t t_titulo, t;

/* 1. Plasma */
static uint16_t plasma_color(int x, int y, uint32_t p) {
    uint32_t X = (uint32_t)x, Y = (uint32_t)y;
    return arco((uint32_t)(sn(Y * 2 + p) + sn(p * 2 - Y) + sn(X * 3 / 2 + p) + sn(X + Y - p) + 512) >> 2 & 63);
}
static uint16_t tabla[64];
static void plasma(int y) {
    uint32_t p = t / 11, Y = (uint32_t)y; int a = sn(Y * 2 + p) + sn(p * 2 - Y);
    if (!y) for (int i = 0; i < 64; i++) tabla[i] = arco((uint32_t)i);
    uint16_t *l = linea;
    for (uint32_t x = 0; x < W; x += 2) l[x] = l[x + 1] = tabla[(uint32_t)(a + sn(x * 3 / 2 + p) + sn(x + Y - p) + 512) >> 2 & 63];
}
/* 2. Estrellas */
static void nueva(int i, int z) { u->est[i].x = (int8_t)azar(); u->est[i].y = (int8_t)azar(); u->est[i].z = (uint8_t)z; }
static void estrellas_mover(void) {
    for (int i = 0; i < NE; i++) {
        estrella_t *e = &u->est[i];
        if (e->z < 10) nueva(i, 250);
        e->z = (uint8_t)(e->z - 4);
        int z = e->z, x = W / 2 + e->x * 80 / z, y = H / 2 + e->y * 80 / z, s = z < 60 ? 3 : z < 130 ? 2 : 1; uint32_t b = (uint32_t)(255 - z);
        if (x < 0 || y < 0 || x > W - s || y > H - s) { nueva(i, 250); e->s = 0; continue; }
        e->px = (uint8_t)x; e->py = (uint8_t)y; e->s = (uint8_t)s; e->c = RGB(b, b, 255);
    }
}
static void estrellas(int y) {
    bloque(y, 0, 0, W, H, 0);
    for (int i = 0; i < NE; i++) if ((unsigned)(y - u->est[i].py) < u->est[i].s) bloque(y, u->est[i].px, u->est[i].py, u->est[i].s, u->est[i].s, u->est[i].c);
}
/* 3. Fuego */
static void fuego_mover(void) {
    for (int i = 40; i < 1280; i++) {
        uint32_t r = azar(); int d = i - 40 + (int)(r & 1) - (int)(r >> 1 & 1), v = u->b[i] - (int)(r >> 2 & 3) - (int)(r >> 4 & 1);
        u->b[d < 0 ? 0 : d] = (uint8_t)(v < 0 ? 0 : v);
    }
    for (int i = 1240; i < 1280; i++) u->b[i] = 63;
}
static void fuego(int y) {
    for (int x = 0; x < 40; x++) {
        uint32_t v = u->b[(y >> 2) * 40 + x], r = v * 10, k = v > 20 ? (v - 20) * 6 : 0, b = v > 48 ? (v - 48) * 12 : 0;
        uint16_t c = RGB(r > 255 ? 255 : r, k > 255 ? 255 : k, b), *l = linea + x * 4;
        l[0] = l[1] = l[2] = l[3] = c;
    }
}
/* 4. Cubo 3D: bitmap de 96x96 */
static void punto(int x, int y) { if ((unsigned)x < 96 && (unsigned)y < 96) u->b[y * 12 + (x >> 3)] |= (uint8_t)(0x80 >> (x & 7)); }
static void raya(int x0, int y0, int x1, int y1) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        punto(x0, y0); punto(x0 + 1, y0); punto(x0, y0 + 1);
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static void cubo_mover(void) {
    int px[8], py[8]; uint32_t a = t / 16, b = t / 11;
    for (int i = 0; i < 1152; i++) u->b[i] = 0;
    for (int i = 0; i < 8; i++) {
        int x = i & 1 ? 26 : -26, y = i & 2 ? 26 : -26, z = i & 4 ? 26 : -26;
        int x2 = (x * sn(a + 64) - z * sn(a)) / 127, z2 = (x * sn(a) + z * sn(a + 64)) / 127;
        int y2 = (y * sn(b + 64) - z2 * sn(b)) / 127, z3 = (y * sn(b) + z2 * sn(b + 64)) / 127;
        px[i] = 47 + x2 * 150 / (170 + z3); py[i] = 47 + y2 * 150 / (170 + z3);
    }
    for (int i = 0; i < 8; i++) for (int k = 1; k < 8; k <<= 1) if (!(i & k)) raya(px[i], py[i], px[i | k], py[i | k]);
}
static void cubo(int y) {
    bloque(y, 0, 0, W, H, 0);
    if (y < 16 || y >= 112) return;
    uint16_t c = arco((uint32_t)y / 2 + t / 33);
    for (int x = 0; x < 96; x++) if (u->b[(y - 16) * 12 + (x >> 3)] & (0x80 >> (x & 7))) linea[32 + x] = c;
}
/* 5. Lluvia de numeros */
static void gota(int c) { u->ll.gota[c] = (int16_t)-(int)(azar() % 500); u->ll.semilla[c] = (uint8_t)azar(); u->ll.vel[c] = (uint8_t)(8 + azar() % 9); }
static void lluvia_mover(void) { for (int c = 0; c < 20; c++) { u->ll.gota[c] = (int16_t)(u->ll.gota[c] + u->ll.vel[c]); if (u->ll.gota[c] > 1900) gota(c); } }
static void lluvia(int y) {
    int f = (y + 8) / 12;
    bloque(y, 0, 0, W, H, 0);
    for (int c = 0; c < 20; c++) {
        int q = (u->ll.gota[c] >> 6) - 4 - f; if (q < 0 || q > 8 || u->ll.gota[c] < 0) continue;
        char s[2] = {(char)('0' + (uint32_t)(c * 7 + f * 13 + u->ll.semilla[c]) % 10), 0};
        texto(y, c * 8 + 1, f * 12 - 7, s, q == 0 ? 0xFFFF : RGB(0, 250 - q * 26, 20), 2);
    }
}
static const struct { const char *n; void (*mover)(void), (*pintar)(int); } A[5] = {
    {"PLASMA", 0, plasma}, {"ESTRELLAS", estrellas_mover, estrellas}, {"FUEGO", fuego_mover, fuego}, {"CUBO", cubo_mover, cubo}, {"LLUVIA", lluvia_mover, lluvia}};
static void empezar(void) {
    if (cual > 4) cual = 0;
    t_titulo = TITULO_MS;
    for (unsigned i = 0; i < sizeof *u; i++) u->b[i] = 0;
    if (cual == 1) for (int i = 0; i < NE; i++) nueva(i, 20 + (int)(azar() % 230));
    if (cual == 4) for (int c = 0; c < 20; c++) gota(c);
}
static int avanzar(uint32_t dt) {
    if (g.ev_medio) return 1;
    if (g.ev_toque) { cual = (uint8_t)(cual < 4 ? cual + 1 : 0); empezar(); return 0; }
    if (t_titulo) { t_titulo = t_titulo > dt ? t_titulo - dt : 0; return 0; }
    t += dt;
    if (A[cual].mover) A[cual].mover();
    return 0;
}
static void pintar(int y) {
    if (!t_titulo) { A[cual].pintar(y); return; }
    bloque(y, 0, 0, W, H, 0);
    texto(y, (W - largo(A[cual].n) * 16) / 2 + 2, 54, A[cual].n, 0xFFFF, 4);
}
static void tarjeta(int y, uint32_t r) { if (y >= 0) for (int i = 0; i < TW; i += 2) linea[i] = linea[i + 1] = plasma_color(i * 2, (y & ~1) * 2, r / 11); }
const app_t app_anim = {"ANIMACIONES", empezar, avanzar, pintar, tarjeta, 33, 1, RGB(210,120,255), {0, 0}};
