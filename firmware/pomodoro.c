/* Pomodoro. Elegir: toque = siguiente, mantener = aceptar. Corriendo: toque = pausa, mantener = salir sin detenerlo.
 * Sigue contando en otras apps y con la pantalla apagada; al terminar abre esta app. */
#include "base.h"
#define NP 56
#define mem ((part_t *)(void *)mem_app)
enum { ELEGIR, CORRE, PAUSA, FIN };
static const uint8_t plan[3][2] = {{25,5},{50,10},{15,3}};
static struct { uint8_t estado, descanso; uint32_t falta, total; } p __attribute__((used));
static uint8_t op; static uint32_t t, t_fin, t_lanza;
uint32_t pomo_falta(void) { return p.estado == CORRE ? p.falta : 0; }
void pomo_tiempo(uint32_t d) {
    if (p.estado != CORRE) return;
    if (p.falta > d) { p.falta -= d; return; }
    p.falta = 0; p.estado = FIN; g.llamar = 1; if (!p.descanso) aj.pomos++;
}
static void empezar(int descanso) { p.descanso = (uint8_t)descanso; p.total = p.falta = plan[aj.pomo][descanso] * 60000u; p.estado = CORRE; t = 0; }
static void abrir(void) { for (int i = 0; i < NP; i++) mem[i].vida = 0; if (aj.pomo > 2) aj.pomo = 0; op = aj.pomo; t_fin = t_lanza = 0; }
static int avanzar(uint32_t dt) {
    t += dt; t_fin += dt;
    g.ayuda = p.estado == ELEGIR && op < 3 ? "SUELTA: EMPEZAR" : p.estado == PAUSA ? "SUELTA: CANCELAR" : "SUELTA PARA SALIR";
    if (p.estado == ELEGIR) {
        if (g.ev_toque) op = (uint8_t)(op < 3 ? op + 1 : 0);
        if (g.ev_medio) { if (op == 3) return 1; aj.pomo = op; empezar(0); }
    } else if (p.estado == CORRE) { if (g.ev_toque) p.estado = PAUSA; if (g.ev_medio) return 1; }
    else if (p.estado == PAUSA) { if (g.ev_toque) p.estado = CORRE; if (g.ev_medio) { p.estado = ELEGIR; op = aj.pomo; } }
    else {
        if (t_lanza <= dt) {                /* fuegos artificiales */
            static uint8_t k; k = (uint8_t)((k + 1) % 4); t_lanza = 260 + azar() % 260;
            part_nueva(mem + k * 14, 14, 20 + (int)(azar() % 120), 18 + (int)(azar() % 50), 78, mezcla(arco(azar()), 0xFFFF, 8), 3);
        } else t_lanza -= dt;
        if (g.ev_toque) { for (int i = 0; i < NP; i++) mem[i].vida = 0; if (p.descanso) { p.estado = ELEGIR; p.descanso = 0; } else empezar(1); }
        if (g.ev_medio) { p.estado = ELEGIR; return 1; }
    }
    part_mover(mem, NP, (int)dt, 45);
    return 0;
}
static void tiempo_g(int y, int x, int ty, int w, int h, uint32_t ms_, uint16_t c) {
    uint32_t s = (ms_ + 999) / 1000, m = s / 60; s %= 60;
    if (y < ty || y >= ty + h) return;
    numero_g(y, x, ty, w, h, (int)(m / 10), c); numero_g(y, x + w + 2, ty, w, h, (int)(m % 10), c);
    numero_g(y, x + w * 2 + 9, ty, w, h, (int)(s / 10), c); numero_g(y, x + w * 3 + 11, ty, w, h, (int)(s % 10), c);
    bloque(y, x + w * 2 + 4, ty + h / 3, 3, 3, c); bloque(y, x + w * 2 + 4, ty + h * 2 / 3, 3, 3, c);
}
static void puntos(int y, int x, int ty) { for (int i = 0; i < 4; i++) { int l = i < (aj.pomos & 3) || (!(aj.pomos & 3) && aj.pomos && p.estado == FIN); bloque(y, x + i * 12, ty, 8, 5, l ? RGB(255,90,70) : RGB(70,50,80)); } }
/* Reloj de arena: la arena que queda arriba es el tiempo que falta */
static int cuello(int k) { return k < 0 || k > 41 ? 0 : k < 8 ? 24 : 24 - (k - 8) * 22 / 33; }       /* medio ancho a k del extremo */
static void arena(int y, int cx, int y0, uint32_t frac, int corre) {
    int r = y - y0, k = r < 42 ? r : 83 - r, m = cuello(k); if (r < -5 || r > 88) return;
    if (r < 0 || r > 83) { int e = r < -3 || r > 86 ? 26 : 28; for (int x = -e; x < e; x++) linea[cx + x] = mezcla(RGB(250,190,90), RGB(120,60,30), (uint32_t)(x + e) * 32 / (uint32_t)(e * 2)); return; }
    int arriba = 41 - (int)(raiz(frac * 1024) * 35 / 512), monte = 83 - (int)(raiz((256 - frac) * 1024) * 27 / 512);
    for (int x = -m; x <= m; x++) {
        uint32_t z = (uint32_t)((x + 40) * 7919 + (r - (r < 42 ? (int)((256 - frac) * 40 / 256) : 0)) * 104729) * 2654435761u >> 29;
        int ar = r < 42 ? r >= arriba + (corre ? (6 - abs_(x)) / 2 : 0) : r >= monte + abs_(x) * abs_(x) / 40 && frac < 256;
        uint16_t c = ar ? z < 2 ? RGB(255,236,150) : z > 6 ? RGB(220,130,40) : RGB(250,184,70) : mezcla(linea[cx + x], RGB(150,210,255), 5);
        if (!ar && corre && frac && r > 36 && abs_(x) < 2 && ((r * 5 - (int)(t >> 3) + x * 3) & 7) < 6) c = RGB(255,214,110);
        if (abs_(x) >= m - 1) c = mezcla(c, 0xFFFF, 18); else if (x == -m + 4) c = mezcla(c, 0xFFFF, 11);
        linea[cx + x] = c;
    }
}
static void enfoque(int y) {                /* nucleo de energia detras de la arena */
    for (int x = 0; x < W; x += 2) {
        int dx = x - 34, dy = y - 66, d = (dx * dx + dy * dy) >> 5, v = sn((uint32_t)d - (t >> 4)) + sn((uint32_t)(dx * 3 + (int)(t >> 6))) / 3;
        int n = 13 - d / 26; linea[x] = linea[x + 1] = mezcla(RGB(20,10,34), v > 0 ? RGB(230,70,60) : RGB(120,30,120), (uint32_t)(n < 0 ? 0 : v > 0 ? n * v / 127 : n / 3));
    }
    uint32_t f = p.falta / 256 * 65536 / (p.total / 256) >> 8;
    for (int i = 0; i < 10; i++) {          /* chispas que suben */
        uint32_t q = t / 20 + (uint32_t)i * 41; int v = 118 - (int)(q % 110), x = 34 + (sn(q * 2 + (uint32_t)i * 90) * (20 + i * 2) >> 7);
        if (y == v || y == v + 1) for (int k = 0; k < 2; k++) if ((unsigned)(x + k) < W) linea[x + k] = RGB(255,150,80);
    }
    arena(y, 34, 24, f, p.estado == CORRE);
}
static void descanso(int y) {               /* atardecer en el mar */
    int hz = 74;
    if (y < hz) {
        uint16_t c = y < 40 ? mezcla(RGB(50,30,110), RGB(230,80,130), (uint32_t)y * 32 / 40) : mezcla(RGB(230,80,130), RGB(255,190,90), (uint32_t)(y - 40) * 32 / 34);
        for (int x = 0; x < W; x++) linea[x] = c;
        int d = y - 66, m = abs_(d) < 24 ? 24 * circulo((uint32_t)abs_(d) * 32 / 24) >> 8 : 0; bloque(y, 118 - m, y, m * 2, 1, RGB(255,236,150));
        for (int i = 0; i < 3; i++) { int x = (int)((t / (50 + (uint32_t)i * 23) + (uint32_t)i * 80) % 220) - 30, v = 14 + i * 11 + (sn(t / 8 + (uint32_t)i * 70) >> 6), a = 3 + (sn(t / 3 + (uint32_t)i * 50) >> 5); if (abs_(y - v) < 7) for (int k = -6; k <= 6; k++) if (y == v - abs_(k) * a / 6 && (unsigned)(x + k) < W) linea[x + k] = RGB(50,20,60); }
        return;
    }
    int q = y - hz;
    for (int x = 0; x < W; x++) {
        int v = sn((uint32_t)(x * 200 / (q + 24)) + t / 14 + (uint32_t)q * 21) + sn((uint32_t)(x * 420 / (q + 24)) - t / 9 + (uint32_t)q * 47);
        uint16_t c = mezcla(RGB(200,80,120), RGB(24,30,90), (uint32_t)(q * 32 / 54 > 32 ? 32 : q * 32 / 54));
        int s = abs_(x - 118) < 8 + q / 2 + (v >> 4); linea[x] = v > 130 ? mezcla(c, RGB(255,230,200), s ? 26 : 10) : s && v > 0 ? mezcla(c, RGB(255,210,120), 14) : c;
    }
}
static void pintar(int y) {
    if (p.estado == ELEGIR) {
        for (int x = 0; x < W; x++) linea[x] = ((x + y + (int)(t >> 6)) & 31) < 2 ? RGB(60,20,40) : RGB(26,10,24);
        texto(y, 5, 4, "POMODORO", RGB(255,120,90), 2); puntos(y, 66, 6);
        if (op == 3) { icono(y, 60, 34, 12, 0xFFFF, 5); centrado(y, 80, 92, "SALIR", 0xFFFF, 3); }
        else {
            if (y > 21 && y < 82) for (int k = 0; k < 2; k++) { int n = plan[op][k], x = k ? 104 : 14, w = k ? 22 : 34, h = k ? 34 : 54, ty = k ? 44 : 24; uint16_t c = k ? RGB(110,230,190) : 0xFFFF; if (n > 9) numero_g(y, x, ty, w, h, n / 10, c); numero_g(y, x + w + 2, ty, w, h, n % 10, c); }
            texto(y, 16, 84, "ENFOQUE", RGB(255,150,120), 2); texto(y, 100, 84, "PAUSA", RGB(110,230,190), 2);
        }
        for (int i = 0; i < 4; i++) bloque(y, 58 + i * 12, 101, 7, 4, i == op ? RGB(255,120,90) : RGB(80,50,70));
        centrado(y, 80, 112, t & 2048 ? "TOCA: SIGUIENTE" : "MANTEN 1 S: ELEGIR", RGB(220,170,190), 2); return;
    }
    if (p.estado == FIN) {
        int luz = t_fin < 9000 && t_fin / 250 % 2 == 0;     /* destello para llamar la atencion */
        bloque(y, 0, 0, W, H, luz ? (p.descanso ? RGB(20,110,120) : RGB(150,40,50)) : RGB(8,6,24));
        part_linea(mem, NP, y); int b = sn(t_fin / 5) >> 5;
        centrado(y, 80, 44 + b, p.descanso ? "A DARLE!" : "LO LOGRASTE!", 0xFFFF, 3);
        centrado(y, 80, 70, p.descanso ? "TERMINO LA PAUSA" : "TERMINO EL ENFOQUE", RGB(255,220,120), 2); puntos(y, 58, 88);
        centrado(y, 80, 112, p.descanso ? "TOCA: OTRO POMODORO" : "TOCA: DESCANSAR", RGB(180,220,255), 2); return;
    }
    if (p.descanso) { descanso(y); tiempo_g(y, 8, 26, 22, 36, p.falta, 0xFFFF); texto(y, 6, 4, "DESCANSO", 0xFFFF, 2); }
    else { enfoque(y); tiempo_g(y, 68, 42, 19, 32, p.falta, 0xFFFF); texto(y, 5, 4, "ENFOQUE", RGB(255,170,130), 2); puntos(y, 90, 84); }
    if (p.estado == PAUSA && t & 512) texto(y, p.descanso ? 34 : 90, p.descanso ? 100 : 100, "EN PAUSA", RGB(255,240,120), 2);
}
static void tarjeta(int y, uint32_t r) {
    if (y < 0) { t = r; return; }
    for (int x = 0; x < TW; x++) linea[x] = mezcla(RGB(40,10,30), RGB(170,40,50), (uint32_t)((sn((uint32_t)(x * 3 + y * 2) + (r >> 5)) + 128) >> 4));
    int f = (int)(r / 20 % 256), yy = y * 88 / 60 - 1; arena(yy - 1, 24, 0, (uint32_t)(256 - f), 1);
    uint32_t m = p.estado == CORRE ? (p.falta + 59999) / 60000 : plan[aj.pomo > 2 ? 0 : aj.pomo][0];
    numero_g(y, 54, 20, 15, 24, (int)(m / 10), 0xFFFF); numero_g(y, 71, 20, 15, 24, (int)(m % 10), 0xFFFF);
}
const app_t app_pomo = {"POMODORO", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(255,100,80), {0, 0}};
