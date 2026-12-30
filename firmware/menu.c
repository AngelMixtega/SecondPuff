/* Lanzador "Cyber Core": tarjetas de neon con cada app viva adentro. Toque = siguiente; mantener ~1 s = abrir. */
#include "base.h"
#include "imagenes.h"
#define N (N_APPS - 1)
#define CX 80
#define CY 58
static uint16_t copias[3][W];                    /* una linea de la tarjeta, para encogerla y recortarla */
static int pos; static uint32_t t, t_sel, falla, ox; static uint8_t abre; static uint16_t espera;     /* pos en 1/256 de tarjeta */
static void abrir(void) { app_acuario.tarjeta(-1, 0); app_carta.tarjeta(-1, 0);      /* 0 = preparar */ for (int i = 0; i < 6; i++) if (aj.crece[i] > 100) aj.crece[i] = 45; if (aj.menu >= N) aj.menu = 0; pos = aj.menu * 256; abre = 0; t_sel = 0; }
static int cerca(int i) { int d = i * 256 - pos; if (d > N * 128) d -= N * 256; if (d < -N * 128) d += N * 256; return d; }
static int avanzar(uint32_t dt) {
    t += dt + !t; t_sel += dt;
    if (abre) { if (espera > dt) { espera = (uint16_t)(espera - dt); return 0; } abre = 0; return aj.menu + 2; }
    if (g.ev_toque) { aj.menu = (uint8_t)(aj.menu < N - 1 ? aj.menu + 1 : 0); t_sel = 0; falla = 150; }
    if (g.ev_medio) { abre = 1; espera = 260; }
    int d = cerca(aj.menu), p = d * (int)dt / 90; if (!p && d) p = d > 0 ? 1 : -1; if (abs_(p) > abs_(d)) p = d;
    pos += p; if (pos < 0) pos += N * 256; if (pos >= N * 256) pos -= N * 256;
    ox = (t / 110 + (uint32_t)pos * 5 / (N * 4)) % 320;
    if (falla > dt) falla -= dt; else falla = azar() % 160 == 0 ? 120 : 0;
    for (int i = 0; i < N; i++) if (abs_(cerca(i)) < 400) apps[i + 1]->tarjeta(-1, t);
    return 0;
}
/* Nubes que derivan despacio y se recorren al cambiar de tarjeta; la imagen de 320 se repite sin costura */

static RAPIDA void fondo(int y) {
    static uint8_t cielo[8][81]; const uint8_t *b = cielo[y & 7]; const uint16_t *p = pal_nubes[(y > 92) + (y > 112)];     /* de noche abajo, para leer el nombre */
    if (!(y & 7)) for (int i = 0; i < 8; i++) {         /* 8 renglones por viaje: cada lectura espera a la pantalla */
        uint32_t x = ox >> 1, n = 160 - x, dir = NUBES + (uint32_t)(y + i) * 160; if (n > 81) n = 81; if (n == 80) n = 79;     /* de a 2 bytes o mas */
        imagen(dir + x, cielo[i], n < 2 ? 2 : n); if (n < 81) imagen(dir, cielo[i] + n, 81 - n);
    }
    uint32_t v = *b++; uint16_t *l = linea, *f = l + W;
    if (ox & 1) while (l < f) { *l++ = p[v & 15]; v = *b++; *l++ = p[v >> 4]; }
    else while (l < f) { *l++ = p[v >> 4]; *l++ = p[v & 15]; v = *b++; }
}
static RAPIDA void carta(int y, int i, int d) {
    int a = abs_(d), s = 256 - (a > 256 ? 256 : a) * 80 / 256, cx = CX + d * 82 / 256; if (abre) s += (int)(260 - espera) / (d ? -3 : 3); if (s < 40) return;
    int ty = CY + (a > 256 ? 256 : a) * 5 / 256, dy = y - ty, hh = (TH / 2) * s >> 8, m = (TW / 2) * s >> 8; const app_t *p = apps[i + 1];
    if (dy < -hh - 4 || dy > hh + 4) return;
    int brillo = a < 128 ? 32 - a / 6 : 11; uint16_t c = mezcla(RGB(20,20,44), p->color, (uint32_t)brillo);
    int e = abs_(dy) - (hh - 7), corte = e > 0 ? e : 0, x0 = cx - m - 3 + (dy < 0 ? corte : 0), x1 = cx + m + 3 - (dy > 0 ? corte : 0);        /* esquinas cortadas en diagonal */
    if (a < 128) for (int k = 1; k < 5; k++) { uint32_t n = (uint32_t)(10 - k * 2); if ((unsigned)(x0 - k) < W) linea[x0 - k] = mezcla(linea[x0 - k], c, n); if ((unsigned)(x1 + k - 1) < W) linea[x1 + k - 1] = mezcla(linea[x1 + k - 1], c, n); }
    if (abs_(dy) > hh) { if (abs_(dy) < hh + 3) bloque(y, x0, y, x1 - x0, 1, c); else if (a < 128) for (int x = x0 < 0 ? 0 : x0; x < x1 && x < W; x++) linea[x] = mezcla(linea[x], c, 8); return; }
    int py = dy * 256 / s + TH / 2, paso = 65536 / s; if (py < 0) py = 0; if (py >= TH) py = TH - 1;
    uint16_t *l = linea, *copia = copias[a < 128 ? 0 : d < 0 ? 1 : 2];
    if (a < 128 || !(y & 1) || dy <= 1 - hh) { linea = copia; p->tarjeta(py, t); linea = l; }     /* las de los lados, un renglon si y otro no */
    int f = falla && a < 200 && ((uint32_t)(y / 4 + (int)(t >> 5) * 13) * 2654435761u >> 29) == 0 ? 7 : 0, u = 0, x = cx - m;
    for (; x < cx + m; x++, u += paso) {
        int q = u >> 8; if (q >= TW) q = TW - 1; if ((unsigned)x >= W || x < x0 + 2 || x >= x1 - 2) continue;
        uint16_t k = copia[f && q + f < TW ? q + f : q]; if (a >= 128) k = k >> 1 & 0x7BEF; if (y & 1) k = (uint16_t)(k - (k >> 3 & 0x18E3));
        l[x] = k;
    }
    bloque(y, x0, y, 2, 1, c); bloque(y, x1 - 2, y, 2, 1, c);
    if (!a || a < 40) { int bar = (int)(t / 14 % 200) - 40; if (abs_(dy - bar + hh) < 2) for (int k = x0 + 2; k < x1 - 2; k++) if ((unsigned)k < W) l[k] = mezcla(l[k], p->color, 9); }        /* barrido */
}
static void pintar(int y) {
    const app_t *p = apps[aj.menu + 1]; uint16_t c = p->color;
    fondo(y);
    if (y > 14 && y < 100) {
        for (int i = 0; i < N; i++) { int d = cerca(i); if (abs_(d) < 400 && abs_(d) >= 128) carta(y, i, d); }
        for (int i = 0; i < N; i++) { int d = cerca(i); if (abs_(d) < 128) carta(y, i, d); }
    }
    int f = falla ? 2 : 0;
    texto(y, 5 - f, 4, "CYBER", RGB(255,0,120), 2); texto(y, 5 + f / 2, 4, "CYBER", 0xFFFF, 2); texto(y, 48, 4, "CORE", c, 2);
    if (y >= 95 && y < 110) {               /* el nombre se descifra letra por letra */
        char s[14]; int n = largo(p->nombre), v = (int)(t_sel / 28); for (int i = 0; i < n; i++) s[i] = i < v ? p->nombre[i] : (char)('A' + (uint32_t)(i * 7 + (int)(t >> 4)) % 26); s[n] = 0;
        if (f) { centrado(y, 78, 95, s, RGB(255,0,120), 3); centrado(y, 83, 95, s, RGB(0,220,255), 3); }
        centrado(y, 80, 95, s, 0xFFFF, 3);
    }
    if (y >= 113) {
        static char q[6] = "00/00"; q[0] = (char)('0' + (aj.menu + 1) / 10); q[1] = (char)('0' + (aj.menu + 1) % 10); q[3] = '0' + N / 10; q[4] = '0' + N % 10;
        texto(y, 5, 116, q, c, 2);
        for (int i = 0; i < N; i++) bloque(y, 52 + i * 6, 118, 4, i == aj.menu ? 6 : 3, i == aj.menu ? c : RGB(70,70,110));
        if (g.hora_ok) { uint32_t m = g.hora / 60000; static char h[6] = "00:00"; h[0] = (char)('0' + m / 600); h[1] = (char)('0' + m / 60 % 10); h[3] = (char)('0' + m % 60 / 10); h[4] = (char)('0' + m % 10); texto(y, 118, 116, h, 0xFFFF, 2); }
        else for (int i = 0; i < 13; i++) bloque(y, 120 + i * 3, 116, 1 + ((0x15B3 >> i) & 1), 9, RGB(90,90,140));
        if (pomo_falta()) bloque(y, 0, 126, (int)(t / 20 % 160), 2, RGB(255,100,80));
    }
    if (abre && espera < 110) for (int x = 0; x < W; x++) linea[x] = mezcla(linea[x], y & 2 ? c : 0xFFFF, (uint32_t)(110 - espera) / 4);
}
const app_t app_menu = {"MENU", abrir, avanzar, pintar, 0, 40, 1, RGB(0,220,255), {0, 0}};
