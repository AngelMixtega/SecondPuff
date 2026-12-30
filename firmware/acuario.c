/* Acuario: 8 especies que se turnan y guardan distancia. Toque corto = dar de comer; mantener ~1 s = salir al menu. */
#include "base.h"
#define PECES 6
#define ESPECIES 8
#define BURBUJAS 9
typedef struct { int32_t x, y, vx, vy; int16_t tx, ty, giro; uint16_t fase; int16_t x0, x1, y0, y1, du, vs; uint8_t esp, largo; } pez_t;
typedef struct { int32_t y; uint8_t x, r; } burb_t;
typedef struct { uint8_t rayo[108], alto[ESPECIES][32], roca[80]; uint16_t pal[2][16][2]; pez_t pez[PECES]; burb_t burb[BURBUJAS]; } mem_t;
#define mem (*(mem_t *)(void *)mem_app)
_Static_assert(sizeof(mem_t) <= sizeof mem_app, "acuario no cabe");
#define pez mem.pez
#define burb mem.burb
#define SUELO 100
enum { PAYASO, AZUL, AMARILLO, ANGEL, GLOBO, BETTA, NEON, LORO };

static uint32_t reloj;                      /* ms de vida del acuario */
static uint16_t mitad(uint32_t a, uint32_t b) { return (uint16_t)(((a ^ b) & 0xF7DE) >> 1) + (uint16_t)(a & b); }

/* ---------- peces ----------
 * Cada pez es una silueta de 64 pasos (nariz 0, cola 63) que ondula; el color se calcula punto por punto. */
static const uint8_t perfil[ESPECIES][17] = {      /* medio alto del cuerpo, cada 4 pasos */
    {1,5,8,10,12,13,13,13,12,11,9,7,5,8,10,10,6},       /* payaso */
    {1,6,10,13,15,16,16,16,15,13,11,7,3,8,13,17,18},  /* cirujano azul */
    {1,3,7,12,16,18,19,19,18,16,13,8,3,7,11,14,15},   /* cirujano amarillo */
    {1,5,10,15,19,22,23,23,21,18,13,8,4,7,10,12,13},  /* angel */
    {4,10,15,19,21,22,22,21,19,16,12,8,4,5,6,7,6},    /* globo */
    {1,4,7,8,9,9,9,8,7,6,5,5,10,16,20,22,20},         /* betta */
    {1,4,6,7,8,8,8,7,6,5,4,3,3,5,8,9,8},              /* neon */
    {2,7,10,12,13,13,13,12,11,10,8,6,5,8,10,11,9},    /* loro */
};
static const uint8_t aleta[ESPECIES] = {6, 5, 9, 17, 4, 14, 5, 6};
static const uint8_t mide[ESPECIES] = {16, 16, 15, 14, 13, 16, 10, 17};      /* tamano de la especie, en 1/16 */
static const uint8_t plano[PECES][2] = {{17,5},{19,4}, {27,2},{29,2}, {41,0},{44,0}};   /* largo y niebla, de lejos a cerca */
#define COMIDAS 4
static struct { int32_t x, y; uint8_t viva; } comida[COMIDAS];

static int alto_de(int i) { int e = pez[i].esp; uint32_t m = 0; for (int k = 0; k < 17; k++) if (perfil[e][k] > m) m = perfil[e][k]; return pez[i].largo * (int)(m + aleta[e] / 2) / 64; }
static void especie(int i) {                /* una que no este ya a la vista */
    int e = (int)(azar() & 7);
    for (int k = 0; k < PECES; k++) if (k != i && pez[k].esp == e) { e = (e + 1) & 7; k = -1; }
    pez[i].esp = (uint8_t)e; pez[i].largo = (uint8_t)(plano[i][0] * mide[e] >> 4);
}
/* Entre varios lugares al azar elige el mas despejado, contando a donde van los demas */
static void destino(int i) {
    int mejor = -1, L = pez[i].largo, x0 = pez[i].x >> 8;
    for (int n = 0; n < 7; n++) {
        int x = azar() % 5 < 2 ? 20 + (int)(azar() % 120) : azar() & 1 ? -L : W + L, y = 24 + (int)(azar() % 66), d = 999;
        if (abs_(x - x0) < 40) continue;
        for (int k = 0; k < PECES; k++) if (k != i) {
            int a = abs_(y - pez[k].ty) * 3, b = abs_(x - pez[k].tx), c = abs_(y - (pez[k].y >> 8)) * 3;
            if (b > a) a = b; 
            if (a < d) d = a;
            if (c < d) d = c;
        }
        if (d > mejor) { mejor = d; pez[i].tx = (int16_t)x; pez[i].ty = (int16_t)y; }
    }
}
static void abrir(void) {
    for (int i = 0; i < COMIDAS; i++) comida[i].viva = 0;
    for (int e = 0; e < ESPECIES; e++) for (int u = 0; u < 32; u++) {
        int k = u >> 1, f = (u & 1) * 2 + 1;
        mem.alto[e][u] = (uint8_t)((perfil[e][k] * (4 - f) + perfil[e][k + 1] * f + 2) >> 2);
    }
    for (int x = 0; x < W; x += 2) {        /* dos monticulos de roca con bordes irregulares */
        int a = x - 22, b = x - 138, h = 34 - a * a / 22, g = 24 - b * b / 26;
        if (g > h) h = g;
        h += (sn((uint32_t)x * 13) + sn((uint32_t)x * 29) / 2) / 40;
        mem.roca[x >> 1] = (uint8_t)(h > 0 ? SUELO + 10 - h : 200);
    }
    static const uint8_t px[PECES] = {130, 20, 110, 35, 70, 125}, py[PECES] = {24, 58, 84, 90, 44, 58};
    for (int i = 0; i < PECES; i++) pez[i].esp = 99;
    for (int i = 0; i < PECES; i++) { especie(i); pez[i].x = px[i] * 256; pez[i].y = py[i] * 256; pez[i].tx = px[i]; pez[i].ty = py[i]; pez[i].giro = i & 1 ? 64 : -64; pez[i].vx = pez[i].vy = 0; }
    for (int i = 0; i < PECES; i++) destino(i);
    for (int i = 0; i < BURBUJAS; i++) { burb[i].y = (int32_t)(azar() & 0x7FFF); burb[i].x = (uint8_t)(i * 17); burb[i].r = (uint8_t)(1 + (i & 1)); }
}
static int avanzar(uint32_t dt) {
    if (g.ev_medio) return 1;
    reloj += dt;
    if (g.ev_toque) for (int i = 0, x = 30 + (int)(azar() % 90); i < COMIDAS; i++) { comida[i].x = (15 + (x - 30) / 3 + i * 34) * 256; comida[i].y = (-i * 5) * 256; comida[i].viva = 1; }
    for (int i = 0; i < COMIDAS; i++) if (comida[i].viva) {
        comida[i].y += (int32_t)dt * 3; comida[i].x += sn(reloj / 8 + (uint32_t)i * 60) / 8;
        if (comida[i].y > (SUELO + 14) * 256) comida[i].viva = 0;
    }
    int de[PECES], usado = 0;               /* cada bolita la persigue el pez libre mas cercano: no se amontonan */
    for (int i = 0; i < PECES; i++) de[i] = -1;
    for (int k = 0; k < COMIDAS; k++) if (comida[k].viva) {
        int m = 9999, q = -1;
        for (int i = 0; i < PECES; i++) if (!(usado >> i & 1)) {
            int d = abs_((comida[k].x - pez[i].x) >> 8) + abs_((comida[k].y - pez[i].y) >> 8) * 2 + (i < 2 ? 60 : 0);
            if (d < m) { m = d; q = i; }
        }
        if (q >= 0) { de[q] = k; usado |= 1 << q; }
    }
    for (int i = 0; i < PECES; i++) {
        int L = pez[i].largo, X = pez[i].x >> 8, Y = pez[i].y >> 8, tx = pez[i].tx, ty = pez[i].ty, prisa = 5;
        if (de[i] >= 0) {                   /* hay comida: va con la boca hacia ella */
            int k = de[i];
            int cx = comida[k].x >> 8, cy = comida[k].y >> 8;
            tx = cx + (X > cx ? L / 2 : -L / 2); ty = cy; prisa = 14;
            if (abs_(tx - X) < 6 && abs_(ty - Y) < 6) comida[k].viva = 0;
        } else if (abs_(tx - X) < 12 && abs_(ty - Y) < 14) {
            if (X < -L / 2 - 4 || X > W + L / 2 + 4) { especie(i); L = pez[i].largo; }      /* salio de cuadro: regresa otro distinto */
            destino(i);
        }
        int dx = tx - X, dy = ty - Y, m = L / 3 + prisa * 2;    /* velocidad en 1/256 px por ms */
        int qx = dx > 12 ? m : dx < -12 ? -m : dx * m / 12, qy = dy > 12 ? m / 3 : dy < -12 ? -m / 3 : dy * m / 36;
        for (int k = 0; k < PECES; k++) if (k != i) {               /* cada quien guarda su distancia */
            int ex = X - (pez[k].x >> 8), ey = Y - (pez[k].y >> 8), sx = (L + pez[k].largo) / 2 + 12, sy = alto_de(i) + alto_de(k) + 5;
            if (abs_(ex) >= sx || abs_(ey) >= sy) continue;
            int s = (ey ? ey > 0 : i > k) ? 1 : -1; if (Y < 24) s = 1; else if (Y > 94) s = -1;
            qy += s * (4 + (sy - abs_(ey)) / 2); if (de[i] < 0) qx = qx * 3 / 4 + (ex > 0 ? 3 : -3);
        }
        pez[i].vx += (qx * 256 - pez[i].vx) * (int)dt / 700; pez[i].vy += (qy * 256 - pez[i].vy) * (int)dt / 700;
        pez[i].x += pez[i].vx * (int)dt / 1024; pez[i].y += pez[i].vy * (int)dt / 1024;
        if (pez[i].y < 14 * 256) pez[i].y = 14 * 256;
        if (pez[i].y > 104 * 256) pez[i].y = 104 * 256;
        pez[i].fase = (uint16_t)(pez[i].fase + dt * (uint32_t)(24 + abs_(pez[i].vx) / 90));
        int g = pez[i].giro, o = pez[i].vx > 300 ? 64 : pez[i].vx < -300 ? -64 : g < 0 ? -64 : 64, s = (int)dt / 6 + 1;
        g = o > g ? (g + s > o ? o : g + s) : (g - s < o ? o : g - s);
        pez[i].giro = (int16_t)g;
        int c = abs_(g) < 12 ? 12 : abs_(g), a = L * c / 128; if (a < 2) a = 2;
        X = pez[i].x >> 8; Y = pez[i].y >> 8;
        pez[i].x0 = (int16_t)(X - a); pez[i].x1 = (int16_t)(X + a); pez[i].du = (int16_t)(64 * 128 / a);
        pez[i].vs = (int16_t)(64 * 256 / L); int h = L * (24 + aleta[pez[i].esp]) / 64;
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
    return 0;
}
static RAPIDA void pez_linea(int i, int y) {
    int e = pez[i].esp, nb = plano[i][1], izq = pez[i].giro < 0, L = pez[i].x1 - pez[i].x0;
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
            int k = u - (v < 0 ? 14 : 28), q = 47 - u;
            if (e == GLOBO) { k = u & 3 ? 0 : 4; if (q < 0) k = 0; }
            else if (e == BETTA) { if (v > 0) k = u - 16; if (q * 4 < k) k = q * 4; }
            else if (q * 2 < k) k = q * 2;
            if (k > aleta[e]) k = aleta[e];
            if (k <= 0 || a > h + k) continue;
            borde = 1; luz = u & 2 ? 120 : 90;
            if (a >= h + k - 1) luz = 40;
        } else if (a >= h - 1) { luz -= 24; borde = a == h; }
        if (u > 57 && a < (u - 57) * (e && e != GLOBO && e != BETTA ? 2 : 0)) continue;     /* cola ahorquillada */
        if (e == 0) {
            r = 250; g = 104; b = 14;
            int w = u + a / 4, d = w > 40 ? abs_(w - 48) : w > 26 ? abs_(w - 33) + (v < 2 && v > -5 ? -1 : 0) : abs_(w - 18);
            if (d < 3) { r = 240; g = 244; b = 250; } else if (d < 5) { r = 20; g = 14; b = 16; }
            if (u > 60) r = g = b = 20;
        } else if (e == 1) {
            r = 18; g = 74; b = 226;
            if (u > 49) { r = 250; g = 206; b = 20; if (a > h - 3) { r = 16; g = 20; b = 60; } }
            else if (u > 14 && v < 3 - (u > 36 ? 0 : 2) && v > -h + 3 && !((unsigned)(u - 22) < 13 && (unsigned)(v + 7) < 6)) { r = 8; g = 12; b = 44; }
        } else if (e == ANGEL) {
            r = 226; g = 230; b = 236; int w = u + a / 6;
            if (v < -6) { g = 214; b = 130; }
            if (abs_(w - 11) < 2 || abs_(w - 26) < 4 || abs_(w - 43) < 3) r = g = b = 26;
        } else if (e == GLOBO) {
            r = 226; g = 186; b = 92;
            if (v > 5) { r = 250; g = 246; b = 226; } else if (((u * 5 ^ v * 3) & 12) == 0) { r = 120; g = 80; b = 40; }
        } else if (e == BETTA) {
            r = 70 + u * 3; g = 20; b = 210 - u * 2; if (borde || u > 47) { r = 236; g = 30 + (u & 3) * 14; b = 90; }
        } else if (e == NEON) {
            r = 150; g = 170; b = 176;
            if (v < 1 && v > -5 && u > 8 && u < 50) { r = 40; g = 240; b = 255; } else if (v > 0 && u > 28) { r = 250; g = 40; b = 50; }
        } else if (e == LORO) {
            r = 30; g = 200; b = 170; if ((u + a) % 11 < 3) { r = 250; g = 110; b = 170; }
            if (u < 7) { r = 250; g = 220; b = 120; } else if (u > 50) { r = 60; g = 120; b = 240; }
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
/* Medusa translucida que sube y baja despacio al fondo */
static void medusa_linea(int y) {
    uint32_t t = reloj >> 5; int late = sn(t * 4) / 32, cx = (int)((reloj / 90) % 260) - 50, d = y - (46 + sn(t / 3) / 6);
    if (d < -13 || d > 30) return;
    if (d < 0) {
        int m = (13 + late) * circulo((uint32_t)-d * 32 / 13) >> 8;
        for (int x = cx - m; x <= cx + m; x++) if ((unsigned)x < W) linea[x] = mezcla(linea[x], RGB(230,170,250), abs_(x - cx) >= m - 1 || d < -11 ? 20 : ((x - cx) & 7) == 0 ? 15 : 9);
    } else for (int i = -2; i <= 2; i++) {
        int x = cx + i * 5 + (sn((uint32_t)(d * 9 + i * 40) - t * 4) * d >> 11), n = d < 30 - abs_(i) * 5 ? 14 - d / 3 : 0;
        for (int k = 0; k < 2; k++) if ((unsigned)(x + k) < W && n > 0) linea[x + k] = mezcla(linea[x + k], RGB(240,190,255), (uint32_t)n);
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
static RAPIDA void pintar(int y) {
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
    medusa_linea(y);
    for (int i = 0; i < 2; i++) if (y >= pez[i].y0 && y <= pez[i].y1) pez_linea(i, y);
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
    for (int i = 2; i < 4; i++) if (y >= pez[i].y0 && y <= pez[i].y1) pez_linea(i, y);
    algas_linea(y, 11, 13);
    for (int i = 4; i < PECES; i++) if (y >= pez[i].y0 && y <= pez[i].y1) pez_linea(i, y);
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
/* Tarjeta del menu: un pez distinto cada pocos segundos */
static void tarjeta(int y, uint32_t t) {
    pez_t *p = &pez[PECES - 1]; const int L = 38;
    if (y < 0) {
        if (!t) abrir();                    /* cada vez que se abre el menu: otra app pudo usar esta memoria */
        p->esp = (uint8_t)(t / 2600 & 7); p->giro = 64; p->x0 = TW / 2 - L; p->x1 = TW / 2 + L; p->du = 64 * 128 / L; p->vs = 64 * 256 / 76;
        p->y = (31 + sn(t >> 5) / 30) * 256; p->fase = (uint16_t)(t * 24); return;
    }
    bloque(y, 0, y, TW, 1, RGB(20 + (60 - y) / 2, 90 + (60 - y), 150 + (60 - y)));
    for (int k = 0; k < 5; k++) bloque(y, 9 + k * 19, 58 - (int)((t / 24 + (uint32_t)k * 29) & 63), 2, 2, RGB(170, 220, 245));
    pez_linea(PECES - 1, y);
}
const app_t app_acuario = {"ACUARIO", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(80,200,240), {"TOCA: DAR DE COMER", "MANTEN 1 S: SALIR"}};
