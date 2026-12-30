/* Acuario marino. Toque corto = dar de comer; mantener 2 s = encender/apagar. */
#include <stdint.h>
#define CUADRO_MS 40
#define PECES 9
#define BURBUJAS 9
typedef struct { int32_t x, y, vx, vy; int16_t tx, ty, giro; uint16_t fase; int16_t x0, x1, y0, y1, du, vs; } pez_t;
typedef struct { int32_t y; uint8_t x, r; } burb_t;
typedef struct { uint16_t linea[320]; uint8_t rayo[108], alto[3][32], roca[80]; uint16_t pal[2][16][2]; pez_t pez[PECES]; burb_t burb[BURBUJAS]; } mem_t;
#define SOLO_NUMEROS
#define CON_DMA
#include "comun.h"
#define pez mem.pez
#define burb mem.burb
#define SUELO 100

static uint32_t reloj;                      /* ms de vida del acuario */
static uint16_t mitad(uint32_t a, uint32_t b) { return (uint16_t)(((a ^ b) & 0xF7DE) >> 1) + (uint16_t)(a & b); }

/* ---------- peces ----------
 * Cada pez es una silueta de 64 pasos (nariz 0, cola 63) que ondula; el color se calcula punto por punto. */
PREPARA_DATOS static const uint8_t perfil[3][17] = {      /* medio alto del cuerpo, cada 4 pasos */
    {1,5,8,10,12,13,13,13,12,11,9,7,5,8,10,10,6},       /* payaso */
    {1,6,10,13,15,16,16,16,15,13,11,7,3,8,13,17,18},  /* cirujano azul */
    {1,3,7,12,16,18,19,19,18,16,13,8,3,7,11,14,15},   /* cirujano amarillo */
};
static const uint8_t aleta[3] = {6, 5, 9};
typedef struct { uint8_t esp, largo, niebla; } tipo_t;
static const tipo_t tipo[PECES] = {         /* de lejos a cerca */
    {1,15,5},{1,14,5},{1,16,5},{1,14,5}, {2,30,3},{0,28,2}, {1,46,1},{2,42,0},{0,44,0}};
#define COMIDAS 4
static struct { int32_t x, y; uint8_t viva; } comida[COMIDAS];

static void destino(int i) {
    if (i && i < 4) { pez[i].tx = (int16_t)(pez[0].tx + (i & 1 ? 14 : -10) * i / 2); pez[i].ty = (int16_t)(pez[0].ty + i * 6 - 10); return; }
    pez[i].tx = (int16_t)(azar() % 200) - 20; pez[i].ty = (int16_t)(24 + azar() % 66);
}
PREPARA static void iniciar(void) {
    for (int e = 0; e < 3; e++) for (int u = 0; u < 32; u++) {
        int k = u >> 1, f = (u & 1) * 2 + 1;
        mem.alto[e][u] = (uint8_t)((perfil[e][k] * (4 - f) + perfil[e][k + 1] * f + 2) >> 2);
    }
    for (int x = 0; x < W; x += 2) {        /* dos monticulos de roca con bordes irregulares */
        int a = x - 22, b = x - 138, h = 34 - a * a / 22, g = 24 - b * b / 26;
        if (g > h) h = g;
        h += (sn((uint32_t)x * 13) + sn((uint32_t)x * 29) / 2) / 40;
        mem.roca[x >> 1] = (uint8_t)(h > 0 ? SUELO + 10 - h : 200);
    }
    for (int i = 0; i < PECES; i++) { destino(i); pez[i].x = pez[i].tx * 256; pez[i].y = pez[i].ty * 256; destino(i); pez[i].giro = 64; pez[i].vx = pez[i].vy = 0; }
    for (int i = 0; i < BURBUJAS; i++) { burb[i].y = (int32_t)(azar() & 0x7FFF); burb[i].x = (uint8_t)(i * 17); burb[i].r = (uint8_t)(1 + (i & 1)); }
}
static int abs_(int v) { return v < 0 ? -v : v; }
static void avanzar(uint32_t dt) {
    reloj += dt;
    if (ev_toque) for (int i = 0, x = 30 + (int)(azar() % 90); i < COMIDAS; i++) { comida[i].x = (x + i * 5) * 256; comida[i].y = (-i * 4) * 256; comida[i].viva = 1; }
    ev_toque = ev_medio = ev_baja = 0;
    int f = -1;
    for (int i = 0; i < COMIDAS; i++) if (comida[i].viva) {
        comida[i].y += (int32_t)dt * 3; comida[i].x += sn(reloj / 8 + (uint32_t)i * 60) / 8;
        if (comida[i].y > (SUELO + 14) * 256) comida[i].viva = 0; else f = i;
    }
    for (int i = 0; i < PECES; i++) {
        int L = tipo[i].largo, X = pez[i].x >> 8, Y = pez[i].y >> 8, tx = pez[i].tx, ty = pez[i].ty, prisa = 5;
        if (f >= 0 && i > 3) {              /* hay comida: van con la boca hacia ella */
            int k = (i + f) % COMIDAS; if (!comida[k].viva) k = f;
            int cx = comida[k].x >> 8, cy = comida[k].y >> 8;
            tx = cx + (X > cx ? L / 2 : -L / 2); ty = cy; prisa = 14;
            if (abs_(tx - X) < 6 && abs_(ty - Y) < 6) comida[k].viva = 0;
        } else if (abs_(tx - X) < 12 && abs_(ty - Y) < 10) destino(i);
        int dx = tx - X, dy = ty - Y, m = L / 3 + prisa * 2;    /* velocidad en 1/256 px por ms */
        int qx = dx > 12 ? m : dx < -12 ? -m : dx * m / 12, qy = dy > 12 ? m / 3 : dy < -12 ? -m / 3 : dy * m / 36;
        pez[i].vx += (qx * 256 - pez[i].vx) * (int)dt / 700; pez[i].vy += (qy * 256 - pez[i].vy) * (int)dt / 700;
        pez[i].x += pez[i].vx * (int)dt / 1024; pez[i].y += pez[i].vy * (int)dt / 1024;
        pez[i].fase = (uint16_t)(pez[i].fase + dt * (uint32_t)(24 + abs_(pez[i].vx) / 90));
        int g = pez[i].giro, o = pez[i].vx > 300 ? 64 : pez[i].vx < -300 ? -64 : g < 0 ? -64 : 64, s = (int)dt / 6 + 1;
        g = o > g ? (g + s > o ? o : g + s) : (g - s < o ? o : g - s);
        pez[i].giro = (int16_t)g;
        int c = abs_(g) < 12 ? 12 : abs_(g), a = L * c / 128; if (a < 2) a = 2;
        X = pez[i].x >> 8; Y = pez[i].y >> 8;
        pez[i].x0 = (int16_t)(X - a); pez[i].x1 = (int16_t)(X + a); pez[i].du = (int16_t)(64 * 128 / a);
        pez[i].vs = (int16_t)(64 * 256 / L); int h = L * (tipo[i].esp == 2 ? 29 : 23) / 64;
        pez[i].y0 = (int16_t)(Y - h); pez[i].y1 = (int16_t)(Y + h);
    }
    for (int i = 0; i < BURBUJAS; i++) {
        burb[i].y -= (int32_t)dt * (5 + burb[i].r * 2);
        if (burb[i].y < -1000) { burb[i].y = (90 + (int)(azar() % 40)) * 256; burb[i].x = (uint8_t)(i & 1 ? 40 + azar() % 6 : 8 + azar() % 144); burb[i].r = (uint8_t)(1 + azar() % 3); }
    }
    uint32_t t = reloj >> 6;                /* rayos de luz que entran por la superficie */
    for (uint32_t i = 0; i < 108; i++) {
        int v = sn(i * 6 + t) + (sn(i * 14 - t * 2) >> 1) + (sn(i * 26 + t * 3) >> 2) + 60;
        mem.rayo[i] = (uint8_t)(v < 0 ? 0 : v > 255 ? 15 : v >> 4);
    }
}
static void pez_linea(int i, int y) {
    int e = tipo[i].esp, nb = tipo[i].niebla, izq = pez[i].giro < 0, L = pez[i].x1 - pez[i].x0;
    int vq = ((y - (pez[i].y >> 8)) * pez[i].vs) >> 8, du = pez[i].du, uq = izq ? 0 : L * du, x = pez[i].x0, x1 = pez[i].x1;
    if (!izq) du = -du;
    if (x < 0) { uq -= x * du; x = 0; }
    if (x1 > W) x1 = W;
    uint32_t fase = pez[i].fase >> 6;
    for (; x < x1; x++, uq += du) {
        int u = uq >> 8; if ((unsigned)u > 63) continue;
        int v = vq - ((u * u * sn(fase - (uint32_t)u * 2)) >> 17), a = v < 0 ? -v : v, h = mem.alto[e][u >> 1];
        int r, g, b, luz = 128 - v * 5, borde = 0;
        if (a > h) {                        /* aletas: translucidas y con radios */
            int k = u - (v < 0 ? 14 : 28), q = 47 - u; if (q * 2 < k) k = q * 2;
            if (k > aleta[e]) k = aleta[e];
            if (k <= 0 || a > h + k) continue;
            borde = 1; luz = u & 2 ? 120 : 90;
            if (a >= h + k - 1) luz = 40;
        } else if (a >= h - 1) { luz -= 24; borde = a == h; }
        if (u > 57 && a < (u - 57) * (e ? 2 : 0)) continue;     /* cola ahorquillada */
        if (e == 0) {
            r = 250; g = 104; b = 14;
            int w = u + a / 4, d = w > 40 ? abs_(w - 48) : w > 26 ? abs_(w - 33) + (v < 2 && v > -5 ? -1 : 0) : abs_(w - 18);
            if (d < 3) { r = 240; g = 244; b = 250; } else if (d < 5) { r = 20; g = 14; b = 16; }
            if (u > 60) r = g = b = 20;
        } else if (e == 1) {
            r = 18; g = 74; b = 226;
            if (nb > 4) { r = 60; g = 130; b = 190; }
            else if (u > 49) { r = 250; g = 206; b = 20; if (a > h - 3) { r = 16; g = 20; b = 60; } }
            else if (u > 14 && v < 3 - (u > 36 ? 0 : 2) && v > -h + 3 && !((unsigned)(u - 22) < 13 && (unsigned)(v + 7) < 6)) { r = 8; g = 12; b = 44; }
        } else { r = 252; g = 214; b = 16; if (u > 44 && u < 49 && a < 2) r = g = b = 250; }
        if (u < 50 && !borde) {
            if ((u + (v & 2)) & 2) luz += 7;                    /* escamas */
            if (v * 3 < -h && v * 4 > -h * 3) luz += 22;        /* brillo del lomo */
            if (u == 15 + a / 4 && v > -6) luz -= 34;           /* branquia */
            int k = u - 21, al = sn(fase) >> 5;
            if (k > 0 && k < 11 && v >= 2 && v <= 3 + (k * (6 + al) * 21 >> 8)) luz = k & 2 ? 150 : 112;   /* aleta pectoral */
            int p = u - 9, q = v + 3, d = p * p + q * q;
            if (d < 10) { if (d < 5) { r = g = b = 8; luz = 128; } else if (e != 1 || d < 8) { r = 236; g = 190; b = 90; } if (p == -1 && q == -1) r = g = b = 255; }
        }
        r = (r * luz) >> 7; g = (g * luz) >> 7; b = (b * luz) >> 7;
        if (nb) { r += ((14 - r) * nb) >> 3; g += ((104 - g) * nb) >> 3; b += ((150 - b) * nb) >> 3; }
        int dz = (x ^ y) & 1 ? 4 : 0; r += dz; g += dz >> 1; b += dz;
        if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255;
        if (r < 0) r = 0; if (g < 0) g = 0; if (b < 0) b = 0;
        uint16_t c = RGB(r, g, b);
        linea[x] = borde ? mitad(c, linea[x]) : c;
    }
}
/* Algas y corales: x, alto, ancho, clase (0 verde, 1 verde lejana, 2 coral rosa, 3 coral morado) */
static const uint8_t alga[][4] = {
    {60,44,3,1},{67,58,3,1},{104,50,3,1},{111,36,3,1}, {10,30,3,2},{15,38,3,2},{20,33,3,2},{26,28,3,2},{132,24,3,3},{137,31,3,3},{143,26,3,3},
    {48,70,5,0},{54,52,5,0},{120,40,5,0},{151,78,5,0},{156,60,5,0}};
static const uint8_t tono[4][3] = {{44,150,50},{16,104,104},{236,96,130},{150,90,200}};
static void algas_linea(int y, int de, int a) {
    for (int i = de; i < a; i++) {
        int cl = alga[i][3], base = cl > 1 ? 92 : cl ? 104 : 118, k = base - y, h = alga[i][1];
        if (k < 0 || k >= h) continue;
        int x = alga[i][0] + ((sn((reloj >> 5) + alga[i][0] * 9u - (uint32_t)k * 2) * k) >> (cl > 1 ? 12 : 10));
        int an = alga[i][2]; if (k > h - 10) an = 1 + ((an - 1) * (h - k) * 26 >> 8);
        if (cl > 1) an += !((k + i) & 3);
        int l = 64 + k + (sn((uint32_t)k * 9 + alga[i][0]) >> 4);
        for (int j = 0; j < an; j++) if ((unsigned)(x + j) < W) {
            int q = l - j * 14 + (j == an / 2 ? 14 : 0);
            uint16_t c = RGB((tono[cl][0] * q) >> 7, (tono[cl][1] * q) >> 7, (tono[cl][2] * q) >> 7);
            linea[x + j] = c;
        }
    }
}
/* 16 niveles de brillo de un color, con tramado para que no se vean franjas. Sirve para dos renglones: el segundo la usa invertida */
static void paleta(int k, int r, int g, int b, int dr, int dg, int db) {
    for (int i = 0; i < 16; i++, r += dr, g += dg, b += db) for (int d = 0; d < 2; d++) {
        int R = (r >> 4) + d * 4, G = (g >> 4) + d * 2, B = (b >> 4) + d * 4;
        mem.pal[k][i][d] = RGB(R > 255 ? 255 : R, G > 255 ? 255 : G, B > 255 ? 255 : B);
    }
}
static void pintar(int y) {
    uint16_t *l = linea; uint32_t t = reloj >> 5; int o = y & 1;
    if (y < SUELO) {
        int q = SUELO - y;
        if (!o) paleta(0, 40 + q * 5, 700 + q * 14, 1360 + q * 13, q * 85 >> 8, 8 + (q * 85 >> 7), 10 + (q >> 1));
        const uint8_t *r = mem.rayo + (y >> 2);
        for (int x = 0; x < W; x += 2) { const uint16_t *c = mem.pal[0][*r++]; l[x] = c[o]; l[x + 1] = c[o ^ 1]; }
    } else {                                /* arena con reflejos de luz en movimiento */
        int q = y - SUELO; uint32_t z = (uint32_t)y * 7919;
        if (!o) paleta(0, 500 + q * 62, 1050 + q * 38, 1250 + q * 8, 50 + q, 50 + q, 40);
        uint32_t a = t * 2 + (uint32_t)q * 9, b = 0u - t * 3 + (uint32_t)q * 14, p = (uint32_t)(9 - (q >> 2));
        for (int x = 0; x < W; x += 2, a += p * 2, b += p * 2 + 6) {
            int v = sn(a) + sn(b); v = v < 0 ? -v : v; v = v < 56 ? (55 - v) >> 3 : 0;
            for (int j = 0; j < 2; j++) { z = z * 1103515245 + 12345; l[x + j] = mem.pal[0][2 + (z >> 29) + (uint32_t)v][j ^ o]; }
        }
    }
    algas_linea(y, 0, 4);
    for (int i = 0; i < 4; i++) if (y >= pez[i].y0 && y <= pez[i].y1) pez_linea(i, y);
    if (y > 63 && y < SUELO + 14) {         /* rocas */
        if (!o) paleta(1, 260, 420, 560, 90, 80, 74);
        for (int x = 0; x < W; x += 2) {
            if (x == 54) x = 110;
            int k = y - mem.roca[x >> 1]; if (k < 0) continue;
            if (y > SUELO + 8 + (sn((uint32_t)x * 5) >> 5)) continue;
            uint32_t z = ((uint32_t)(x >> 1) * 7919 + (uint32_t)(y >> 1) * 104729) * 2654435761u;
            int v = 9 - (k >> 2) + (int)(z >> 30) + ((sn((uint32_t)(x * 11 + y * 5)) + sn((uint32_t)(y * 17 - x * 7))) >> 6) + (k < 2 ? 3 : 0);
            const uint16_t *c = mem.pal[1][v < 0 ? 0 : v > 15 ? 15 : v]; l[x] = c[o]; l[x + 1] = c[o ^ 1];
        }
    }
    algas_linea(y, 4, 11);
    for (int i = 4; i < 6; i++) if (y >= pez[i].y0 && y <= pez[i].y1) pez_linea(i, y);
    algas_linea(y, 11, 13);
    for (int i = 6; i < PECES; i++) if (y >= pez[i].y0 && y <= pez[i].y1) pez_linea(i, y);
    algas_linea(y, 13, 16);
    for (int i = 0; i < COMIDAS; i++) if (comida[i].viva) {
        int d = y - (comida[i].y >> 8), x = comida[i].x >> 8;
        if (d >= 0 && d < 2 && x >= 0 && x < W - 1) { l[x] = 0xC3A6; l[x + 1] = 0x8A64; }
    }
    for (int i = 0; i < BURBUJAS; i++) {
        int r = burb[i].r, d = y - (burb[i].y >> 8), x = burb[i].x + (sn((uint32_t)burb[i].y >> 5) >> 5);
        if (d < -r || d > r) continue;
        for (int k = -r; k <= r; k++) {
            int m = k * k + d * d - r * r;
            if (m > r / 2 || (unsigned)(x + k) >= W) continue;
            if (m >= -r || (k == -1 && d == -1)) l[x + k] = mitad(l[x + k], k + d < 0 ? 0xFFFF : 0xAEDC);
        }
    }
}
