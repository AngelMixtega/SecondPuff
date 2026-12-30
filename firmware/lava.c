/* Lampara de lava. Toque = cambiar de color (y darle calor); mantener ~1 s = salir. */
#include "base.h"
#define N 7
typedef struct { int32_t x, y, vy; int16_t r, calor; } bola_t;
typedef struct { uint8_t caida[65]; uint8_t fila[W / 2]; bola_t b[N]; int32_t inv[N]; } mem_t;
#define mem (*(mem_t *)(void *)mem_app)
/* pares de tonos (cera, liquido) en el arcoiris de 64 */
static const uint8_t par[][2] = {{2,44},{54,34},{22,40},{12,60},{34,50},{60,8},{44,20}};
static uint32_t t, cera, liq; static uint16_t c_cera, c_liq, c_luz, brillo[14];
static uint32_t hacia(uint32_t v, uint32_t a, uint32_t dt) {    /* gira por el camino corto del arcoiris (en 1/256) */
    int d = (int)((a * 256 - v) & 16383); if (d > 8191) d -= 16384;
    return (v + (uint32_t)(d * (int)dt / 500)) & 16383;
}
static uint16_t tono(uint32_t v) { return mezcla(arco(v >> 8), arco((v >> 8) + 1), v >> 3 & 31); }
static void abrir(void) {
    if (aj.lava >= sizeof par / 2) aj.lava = 0;
    for (int i = 0; i <= 64; i++) { int k = 64 - i; mem.caida[i] = (uint8_t)(k * k * 255 / 4096); }
    for (int i = 0; i < N; i++) mem.b[i] = (bola_t){(int)(azar() % 24 - 12) * 256, (28 + i * 10) * 256, 0, (int16_t)(5 + i % 4 * 3 / 2), (int16_t)(azar() % 256)};
    cera = par[aj.lava][0] * 256u; liq = par[aj.lava][1] * 256u;
}
static int ancho(int y) { return y < 16 ? 0 : y < 100 ? 17 + (y - 16) * 19 / 84 : 0; }
static int avanzar(uint32_t dt) {
    if (g.ev_medio) return 1;
    t += dt;
    if (g.ev_toque) { aj.lava = (uint8_t)((aj.lava + 1) % (sizeof par / 2)); for (int i = 0; i < N; i++) { mem.b[i].calor = (int16_t)(mem.b[i].calor + 120); mem.b[i].vy -= (int)(azar() % 5000); } }
    uint32_t giro = (uint32_t)(sn(t / 160) + 127) >> 5;         /* y ademas el color respira solo */
    cera = hacia(cera, (par[aj.lava][0] + giro) & 63, dt); liq = hacia(liq, (par[aj.lava][1] + giro) & 63, dt);
    c_cera = tono(cera); c_liq = mezcla(tono(liq), 0, 17); c_luz = mezcla(c_cera, tono(liq), 10);
    for (uint32_t i = 0; i < 14; i++) brillo[i] = mezcla(RGB(18,14,30), c_luz, i);
    for (int i = 0; i < N; i++) {
        bola_t *b = &mem.b[i]; int y = b->y >> 8, d = (int)dt;
        b->calor = (int16_t)(b->calor + (y > 80 ? d * 2 / 3 : y < 40 ? -d / 2 : -(d / 20)));
        if (b->calor > 420) b->calor = 420; if (b->calor < -160) b->calor = -160;
        b->vy += ((130 - b->calor) * (60 - b->r) / 5 - b->vy) * d / 1400; b->y += b->vy * d / 900;
        if (b->y < 24 * 256) { b->y = 24 * 256; b->vy = 0; } if (b->y > 96 * 256) { b->y = 96 * 256; b->vy = 0; }
        b->x += (sn(t / 30 + (uint32_t)i * 77) * (ancho(y) - 6) * 2 - b->x) * d / 2600;
        for (int k = 0; k < i; k++) { int dx = b->x - mem.b[k].x, dy = b->y - mem.b[k].y; if (abs_(dx) < 2000 && abs_(dy) < 1800) { b->x += dx > 0 ? d * 3 : -d * 3; } }
        int R = b->r * 2; mem.inv[i] = 65536 / (R * R);
    }
    return 0;
}
/* suma de influencias de cada bola: donde pasa de cierto valor hay cera */
static RAPIDA void campo(int y, int m) {
    int dy[N]; for (int i = 0; i < N; i++) { int d = y - (mem.b[i].y >> 8); dy[i] = d * d; }
    int fondo = y > 92 ? (y - 92) * 22 : 0;
    for (int x = -m & ~1; x < m; x += 2) {
        int s = fondo;
        for (int i = 0; i < N; i++) { int d = x - (mem.b[i].x >> 8), q = (d * d + dy[i]) * mem.inv[i] >> 10; if (q < 64) s += mem.caida[q]; }
        mem.fila[(x + 80) >> 1] = (uint8_t)(s > 255 ? 255 : s);
    }
}
static RAPIDA void pintar(int y) {
    uint16_t *l = linea; int m = ancho(y), luz = 13 - abs_(y - 60) / 8;
    for (int x = 0; x < W; x += 2) {        /* resplandor en la pared */
        int q = luz - (abs_(x - 80) >> 3); if (q < 0) q = 0;
        l[x] = brillo[q]; l[x + 1] = brillo[(x + y) & 2 || !q ? q : q - 1];
    }
    if (y > 113) for (int x = 0; x < W; x++) l[x] = mezcla(RGB(60,38,34), c_luz, (uint32_t)(abs_(x - 80) < 60 ? (60 - abs_(x - 80)) / 5 : 0));
    if (y < 16 && y >= 3) { int a = 8 + (y - 3) * 9 / 13; for (int x = -a; x < a; x++) l[80 + x] = mezcla(RGB(190,194,206), RGB(50,50,66), (uint32_t)(abs_(x + a / 3) * 32 / (a + a / 2))); }
    if (y >= 100 && y < 121) {
        int a = y < 110 ? 36 - (y - 100) * 3 / 2 : 21 + (y - 110) * 2; for (int x = -a; x < a; x++) l[80 + x] = mezcla(y == 100 || y == 110 ? 0xFFFF : RGB(190,194,206), RGB(44,44,60), (uint32_t)(abs_(x + a / 3) * 32 / (a + a / 2)));
    }
    if (!m) return;
    if (!(y & 1)) campo(y, m);
    const uint16_t agua = mezcla(c_liq, c_luz, (uint32_t)(y > 60 ? (y - 60) / 3 : 0)), centro = mezcla(c_cera, 0xFFFF, 13);
    for (int x = -m; x < m; x++) {
        int k = (x + 80) >> 1, s = mem.fila[k]; if (x & 1 && x + 1 < m) s = (s + mem.fila[k + 1]) >> 1;
        uint16_t c = agua;
        if (s > 84) { int q = s - 84; uint16_t w = q > 100 ? centro : mez(c_cera, 0xFFFF, (uint32_t)q >> 3); c = q < 16 ? mez(c, w, (uint32_t)q * 2) : w; }
        else if (s > 40) c = mez(c, c_cera, (uint32_t)(s - 40) >> 2);
        int b = m - abs_(x);
        if (b < 3) c = mezcla(c, 0xFFFF, b == 1 ? 16 : 7); else if (x > -m + 5 && x < -m + 9 && y > 22) c = mezcla(c, 0xFFFF, 10);
        l[80 + x] = c;
    }
}
static void tarjeta(int y, uint32_t r) {
    if (y < 0) return;
    uint16_t c = arco(r >> 8), f = mezcla(arco((r >> 8) + 24), 0, 20);
    int m = 11 + y / 5;
    for (int x = 0; x < TW; x++) {
        int d = abs_(x - 46), v = 0;
        if (d >= m) { linea[x] = mezcla(RGB(16,12,28), c, (uint32_t)(d < 44 ? (44 - d) / 5 : 0)); continue; }
        for (int i = 0; i < 4; i++) { int bx = x - 46 - (sn(r / 28 + (uint32_t)i * 70) * 9 >> 7), by = y - 30 - (sn(r / 22 + (uint32_t)i * 91) * 25 >> 7), q = 150 - bx * bx - by * by; if (q > 0) v += q; }
        linea[x] = d == m - 1 ? mezcla(c, 0xFFFF, 16) : v > 76 ? mezcla(c, 0xFFFF, (uint32_t)(v > 260 ? 12 : v / 22)) : f;
    }
}
const app_t app_lava = {"LAVA LAMP", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(255,90,90), {"TOCA: OTRO COLOR", 0}};
