/* Flappy. Cada toque (al bajar el dedo) aletea; mantener ~1 s = salir. El record se guarda. */
#include "base.h"
#define TUBOS 3
#define HUECO 46
#define PISO 116
#define PX 42
enum { LISTO, VUELA, CAE };
typedef struct { forma_t f[8]; part_t p[16]; struct { int32_t x; int16_t y; uint8_t ya; } tubo[TUBOS]; } mem_t;
#define mem (*(mem_t *)(void *)mem_app)
static uint8_t estado, nuevo; static uint16_t puntos_; static int32_t py, vy; static uint32_t t, t_est, mundo; static uint8_t flash;
struct { uint16_t puntos; uint8_t estado; int16_t y, hueco; } flappy_ver __attribute__((used));       /* para las pruebas */
static void tubo_nuevo(int i, int32_t x) { mem.tubo[i].x = x; mem.tubo[i].y = (int16_t)(18 + azar() % (PISO - HUECO - 34)); mem.tubo[i].ya = 0; }
static void reiniciar(void) { estado = LISTO; puntos_ = 0; py = 54 * 256; vy = 0; t_est = 0; nuevo = 0; for (int i = 0; i < TUBOS; i++) tubo_nuevo(i, (190 + i * 82) * 256); }
static void abrir(void) { for (int i = 0; i < 16; i++) mem.p[i].vida = 0; reiniciar(); }
static void pajaro(forma_t *f, int x, int y, int inc, uint32_t aleteo) {   /* x, y en 1/16 px */
    uint32_t a = (uint32_t)inc; int c = cs_(a), s = sn(a);
    #define P(dx, dy) x + (((dx) * c - (dy) * s) >> 3), y + (((dx) * s + (dy) * c) >> 3)
    forma(f, P(-8, 0), 70, 40, a + 20, RGB(230,150,20), PLANA);
    forma(f + 1, P(0, 0), 142, 108, a, RGB(255,210,50), VOLUMEN);
    forma(f + 2, P(1, 3), 100, 52, a, RGB(255,240,190), PLANA);
    forma(f + 3, P(4, -3), 52, 52, 0, 0xFFFF, PLANA); forma(f + 4, P(5, -3), 20, 26, 0, 0, PLANA);
    forma(f + 5, P(9, 1), 76, 30, a, RGB(255,110,40), VOLUMEN);
    forma(f + 6, P(-4, 1), 78, 40, a + (uint32_t)(sn(aleteo) / 3), RGB(255,250,220), VOLUMEN);
}
static void morir(void) { estado = CAE; t_est = 0; flash = 5; vy = -90 * 256; part_nueva(mem.p, 16, PX, (int)(py >> 8), 90, RGB(255,220,80), 3); nuevo = puntos_ > aj.flappy; if (nuevo) aj.flappy = puntos_; }
static int avanzar(uint32_t dt) {
    if (g.ev_medio) return 1;
    t += dt; t_est += dt; if (flash) flash--;
    int d = (int)dt;
    if (estado == LISTO) { py = (54 + (sn(t / 6) >> 5)) * 256; if (g.ev_baja) { estado = VUELA; vy = -128 * 256; g.t_pista = 9999; } }
    else if (estado == VUELA) {
        if (g.ev_baja) vy = -128 * 256;
        vy += 400 * 256 / 1000 * d; py += vy * d / 1000; if (py < 5 * 256) { py = 5 * 256; vy = 0; }
        int v = 50 + (puntos_ > 30 ? 30 : puntos_); mundo += (uint32_t)(v * d);
        for (int i = 0; i < TUBOS; i++) {
            mem.tubo[i].x -= v * d * 256 / 1000; int x = (int)(mem.tubo[i].x >> 8), y = (int)(py >> 8);
            if (!mem.tubo[i].ya && x + 13 < PX) { mem.tubo[i].ya = 1; puntos_++; }
            if (x < -30) tubo_nuevo(i, mem.tubo[i].x + 82 * TUBOS * 256);
            if (x - 13 < PX + 6 && x + 13 > PX - 6 && (y - 5 < mem.tubo[i].y || y + 5 > mem.tubo[i].y + HUECO)) { morir(); break; }
        }
        if (estado == VUELA && py > (PISO - 6) * 256) morir();
    } else {
        vy += 500 * 256 / 1000 * d; py += vy * d / 1000; if (py > (PISO - 5) * 256) { py = (PISO - 5) * 256; vy = 0; }
        if (t_est > 700 && g.ev_baja) reiniciar();
    }
    part_mover(mem.p, 16, d, 120);
    int inc = estado == LISTO ? 0 : (int)(vy / 256) / 4; if (inc < -20) inc = -20; if (inc > 60) inc = 60; if (estado == CAE) inc = 60;
    pajaro(mem.f, PX * 16, (int)(py >> 4), inc, estado == CAE ? 0 : t / (vy < 0 ? 1 : 3));
    flappy_ver.puntos = puntos_; flappy_ver.estado = estado; flappy_ver.y = (int16_t)(py >> 8); flappy_ver.hueco = 60; int32_t m = 1 << 30;
    for (int i = 0; i < TUBOS; i++) if (mem.tubo[i].x > (PX - 22) * 256 && mem.tubo[i].x < m) { m = mem.tubo[i].x; flappy_ver.hueco = (int16_t)(mem.tubo[i].y + HUECO / 2); }
    return 0;
}
static void fondo(int y, int w, uint32_t av, int piso, int noche) {
    uint16_t c = noche ? mezcla(RGB(14,14,56), RGB(90,40,120), (uint32_t)(y * 32 / piso)) : mezcla(RGB(70,170,240), RGB(210,240,250), (uint32_t)(y * 32 / piso));
    for (int x = 0; x < w; x++) linea[x] = c;
    uint32_t av2 = av / 1000; if (y >= piso) { for (int x = 0; x < w; x++) linea[x] = y < piso + 4 ? ((x + (int)av2 + y) & 7) < 4 ? RGB(130,210,70) : RGB(90,170,50) : y == piso + 4 ? RGB(80,120,40) : RGB(222,200,130); return; }
    int k = piso - y; if (k > 42) return;
    uint32_t A = av / 7000, n = A / 13, q = A - n * 13, B = av / 3000, z = n * 2654435761u >> 27; int fila = y % 5 < 2; uint16_t *l = linea;
    for (int x = 0; x < w; x++) {
        uint32_t b = (uint32_t)x + B; int v = fila && (q & 3) == 2;
        if (k < 10 + (int)z) l[x] = noche ? (v ? RGB(255,220,110) : RGB(40,34,90)) : v ? RGB(190,225,235) : RGB(150,205,220);
        if (++q == 13) { q = 0; z = ++n * 2654435761u >> 27; }
        if (k < 15 && k < 9 + (sn(b * 5) >> 5) + (sn(b * 11) >> 6)) l[x] = noche ? RGB(20,60,70) : RGB(100,190,110);
    }
}
static void tubo(int y, int x, int hy, int hueco, int piso, int w) {
    if (y >= piso || (y >= hy && y < hy + hueco)) return;
    int boca = (y >= hy - 8 && y < hy) || (y >= hy + hueco && y < hy + hueco + 8), m = boca ? 13 : 11;
    int borde = boca && (y == hy - 8 || y == hy - 1 || y == hy + hueco || y == hy + hueco + 7);
    for (int i = -m; i < m; i++) if ((unsigned)(x + i) < (unsigned)w) linea[x + i] = borde || i == -m || i == m - 1 ? RGB(30,70,20) : i < -m + 4 ? RGB(190,245,110) : i < 2 ? RGB(120,205,60) : i < m - 4 ? RGB(90,180,50) : RGB(60,130,40);
}
static void pintar(int y) {
    if (flash > 3) { bloque(y, 0, 0, W, H, 0xFFFF); return; }
    fondo(y, W, mundo, PISO, puntos_ / 10 & 1);
    for (int i = 0; i < TUBOS; i++) tubo(y, (int)(mem.tubo[i].x >> 8), mem.tubo[i].y, HUECO, PISO, W);
    formas_linea(mem.f, 7, y); part_linea(mem.p, 16, y);
    if (estado == VUELA) { const char *s = entero(puntos_, 1); int x = 80 - largo(s) * 9; for (; *s; s++, x += 18) { numero_g(y, x + 1, 6, 16, 24, *s - '0', RGB(30,30,40)); numero_g(y, x, 4, 16, 24, *s - '0', 0xFFFF); } }
    if (estado == LISTO) { centrado(y, 81, 21, "FLAPPY", RGB(60,40,30), 4); centrado(y, 80, 20, "FLAPPY", RGB(255,240,120), 4); if (t & 512) centrado(y, 84, 86, "TOCA PARA VOLAR", 0xFFFF, 2); }
    if (estado == CAE && t_est > 500) {
        bloque(y, 26, 30, 108, 62, RGB(80,50,30)); bloque(y, 28, 32, 104, 58, RGB(240,220,160));
        centrado(y, 80, 37, nuevo ? "NUEVO RECORD!" : "FIN DEL VUELO", nuevo ? RGB(230,60,40) : RGB(110,70,40), 2);
        texto(y, 36, 54, "PUNTOS", RGB(110,70,40), 2); texto(y, 100, 53, entero(puntos_, 1), RGB(230,90,40), 3);
        texto(y, 36, 74, "RECORD", RGB(110,70,40), 2); texto(y, 100, 73, entero(aj.flappy, 1), RGB(60,130,60), 3);
        if (t & 512) centrado(y, 80, 99, "TOCA: OTRA VEZ", 0xFFFF, 2);
    }
}
static void tarjeta(int y, uint32_t r) {
    forma_t *f = (forma_t *)(void *)(mem_app + 656);
    if (y < 0) { pajaro(f, 34 * 16, (29 + (sn(r / 5) >> 4)) * 16, sn(r / 5 + 60) >> 3, r); return; }
    fondo(y, TW, r * 40, 53, 0); tubo(y, 104 - (int)(r / 24 % 130), 14, 32, 53, TW); formas_linea(f, 7, y);
}
const app_t app_flappy = {"FLAPPY", abrir, avanzar, pintar, tarjeta, 33, 1, RGB(255,220,60), {0, 0}};
