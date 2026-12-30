/* Dado 3D, moneda y oraculo. Toque = lanzar; dos toques = cambiar de modo; mantener ~1 s = salir. */
#include "base.h"
#define NP 22
#define mem ((part_t *)(void *)mem_app)
#define TIRO_MS 1300
enum { DADO, MONEDA, ORACULO };
static uint8_t modo, valor = 5, listo; static uint32_t t, t_tiro = 9999, espera; static int salto;
static int giro_x, giro_y, giro_z;
static int M[3][3];                         /* matriz de giro, 1.0 = 1024 */
static const char *const dice[] = {"SI", "NO", "CLARO QUE SI", "NI LO PIENSES", "TAL VEZ", "PREGUNTA LUEGO", "ES TU DIA", "MEJOR ESPERA", "HAZLO YA!", "NO LO CREO"};
/* cara al frente para 1..6: giros en x, y */
static const uint8_t frente[6][2] = {{0,0},{0,192},{64,0},{192,0},{0,64},{0,128}};
static void multi(int a[3][3], int b[3][3]) { int r[3][3]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i][j] = (a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j]) >> 10; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) a[i][j] = r[i][j]; }
static void girar(int m[3][3], int eje, uint32_t ang) {
    int s = sn(ang) * 129 / 16, c = cs_(ang) * 129 / 16, a = (eje + 1) % 3, b = (eje + 2) % 3, r[3][3] = {{1024,0,0},{0,1024,0},{0,0,1024}};
    r[a][a] = c; r[a][b] = -s; r[b][a] = s; r[b][b] = c; multi(m, r);
}
static void orientar(int gx, int gy, int gz, int v) {
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) M[i][j] = i == j ? 1024 : 0;
    girar(M, 0, 18); girar(M, 1, 236);      /* vista un poco desde arriba y de lado */
    girar(M, 2, (uint32_t)gz); girar(M, 0, (uint32_t)(gx + frente[v - 1][0])); girar(M, 1, (uint32_t)(gy + frente[v - 1][1]));
}
static void abrir(void) { for (int i = 0; i < NP; i++) mem[i].vida = 0; t_tiro = 9999; espera = 0; listo = 0; giro_x = giro_y = giro_z = salto = 0; orientar(0, 0, 0, valor); }
static void lanzar(void) {
    t_tiro = 0; listo = 0; uint32_t z = azar() >> 4;        /* 2^28 entre 6, 2 o 10: sesgo despreciable */
    valor = (uint8_t)(modo == DADO ? z % 6 + 1 : modo == MONEDA ? z >> 9 & 1 : z % 10);
}
static int avanzar(uint32_t dt) {
    if (g.ev_medio) return 1;
    t += dt; t_tiro += dt;
    if (g.ev_doble) { modo = (uint8_t)(modo < 2 ? modo + 1 : 0); valor = modo == DADO ? 5 : 0; t_tiro = 9999; listo = 0; espera = 0; g.t_pista = 9999; }
    else if (g.ev_toque && t_tiro > 500) espera = DOBLE_MS;  /* espera un instante por si viene el segundo toque */
    if (espera) { if (espera > dt) espera -= dt; else { espera = 0; lanzar(); } }
    int f = t_tiro < TIRO_MS ? (int)(TIRO_MS - t_tiro) : 0, q = f * f / TIRO_MS;       /* se frena al llegar */
    int b = t_tiro < TIRO_MS ? (int)t_tiro : TIRO_MS, h = b < 620 ? 30 * sn((uint32_t)b * 128 / 620) : b < 980 ? 15 * sn((uint32_t)(b - 620) * 128 / 360) : 6 * sn((uint32_t)(b - 980) * 128 / 320);
    salto = b == TIRO_MS ? 0 : h >> 7;
    if (modo == DADO) orientar(q * 5 / 6, q * 7 / 9, q / 3, valor);
    if (f == 0 && !listo && t_tiro < 5000) { listo = 1; part_nueva(mem, NP, 80, 78, 90, modo == DADO ? RGB(255,90,120) : modo == MONEDA ? RGB(255,220,90) : RGB(170,120,255), 3); }
    part_mover(mem, NP, (int)dt, 70);
    return 0;
}
/* Cada cara visible es un cuadrado girado: por pixel se deshace el giro para saber en que punto de la cara cae */
static RAPIDA void cubo(int y, int cx, int cy, int R) {
    static const uint8_t cara[3][2] = {{5,2},{4,3},{6,1}}; static const uint16_t puntos[7] = {0, 020, 0104, 0124, 0505, 0525, 0555};
    for (int e = 0; e < 3; e++) {
        int nz = M[2][e]; if (abs_(nz) < 40) continue;
        int s = nz > 0 ? 1 : -1, v = cara[e][s > 0], a = (e + 1) % 3, b = (e + 2) % 3;
        int ccx = cx + (s * M[0][e] * R >> 10), ccy = cy + (s * M[1][e] * R >> 10);
        int ux = M[0][a], uy = M[1][a], vx = M[0][b], vy = M[1][b], det = (ux * vy - uy * vx) >> 10; if (abs_(det) < 40) continue;
        int dy = y - ccy, ex = (abs_(ux) + abs_(vx)) * R >> 10, ey = (abs_(uy) + abs_(vy)) * R >> 10; if (abs_(dy) > ey) continue;
        int du = vy * 1024 / det / R, dv = -uy * 1024 / det / R, x = ccx - ex, x1 = ccx + ex;         /* 1024 = media cara */
        int u = -ex * du - dy * (vx * 1024 / det) / R, w = -ex * dv + dy * (ux * 1024 / det) / R;
        int luz = 14 - (s * (M[0][e] * -5 + M[1][e] * -11 + abs_(nz) * 0) >> 10) - (abs_(nz) >> 8); if (luz < 0) luz = 0;
        uint16_t base = mezcla(RGB(255,60,90), RGB(60,0,40), (uint32_t)luz), pip = mezcla(0xFFFF, RGB(90,60,90), (uint32_t)luz), filo = mezcla(base, 0xFFFF, 11);
        for (; x <= x1; x++, u += du, w += dv) {
            int au = abs_(u), aw = abs_(w); if (au > 1024 || aw > 1024 || au + aw > 1960 || (unsigned)x >= W) continue;
            int iu = u < -300 ? 0 : u > 300 ? 2 : 1, iw = w < -300 ? 0 : w > 300 ? 2 : 1, pu = (u - (iu - 1) * 580) >> 3, pw = (w - (iw - 1) * 580) >> 3, d = pu * pu + pw * pw;
            linea[x] = (puntos[v] >> (iw * 3 + iu) & 1) && d < 26 * 26 ? (d > 21 * 21 ? mezcla(pip, base, 16) : pip) : au > 930 || aw > 930 ? filo : base;
        }
    }
}
static void moneda(int y, int cx, int cy, int R, int ang, int v) {
    int c = cs_((uint32_t)ang), h = abs_(c) * R >> 7, cara = c > 0 ? v : !v, d = y - cy; if (h < 1) h = 1;
    for (int k = 6; k >= 0; k -= 2) {       /* canto: varias rodajas */
        int q = d - k; if (abs_(q) > h) continue;
        int m = R * circulo((uint32_t)(abs_(q) * 32 / (h + 1))) >> 8, Y = q * R / h;
        for (int x = -m; x <= m; x++) {
            int r2 = x * x + Y * Y; uint16_t p = k ? ((x & 3) ? RGB(170,110,20) : RGB(110,70,10)) : mezcla(RGB(255,210,70), RGB(200,130,30), (uint32_t)((x + Y + 64) >> 2) & 31);
            if (!k) {
                if (r2 > (R - 4) * (R - 4)) p = RGB(255,240,160);
                else if (!cara) {           /* cara: un rostro sonriente */
                    int ox = abs_(x) - R / 3, oy = Y + R / 5; if (ox * ox * 2 + oy * oy < R * R / 40) p = RGB(110,60,10);
                    if (Y > R / 8 && r2 > R * R / 4 && r2 < R * R * 25 / 64) p = RGB(110,60,10);
                } else if ((abs_(abs_(x) - abs_(Y)) < R / 7 && r2 < R * R / 2)) p = RGB(110,60,10);      /* cruz */
                if (((x + Y - (int)(t >> 3)) & 127) < 7) p = mezcla(p, 0xFFFF, 16);
            }
            if ((unsigned)(cx + x) < W) linea[cx + x] = p;
        }
    }
}
static void esfera(int y, int cx, int cy, int R, int ver) {
    int d = y - cy, rap = t_tiro < TIRO_MS ? 3 : 0; if (abs_(d) > R) return;
    int m = R * circulo((uint32_t)(abs_(d) * 32 / R)) >> 8;
    for (int x = -m; x <= m; x++) {
        int r2 = (x * x + d * d) * 64 / (R * R); uint32_t a = (uint32_t)(x * (90 + r2) / 40), b = (uint32_t)(d * (90 + r2) / 40), q = (t >> 4) * (uint32_t)(1 + rap);
        int v = sn(a * 2 + q + (uint32_t)(sn(b * 3 - q) >> 2)) + sn(b * 2 - q + (uint32_t)(sn(a * 2 + q) >> 2));
        uint16_t c = v > 40 ? mezcla(RGB(120,60,230), RGB(80,230,255), (uint32_t)(v - 40) / 7 & 31) : mezcla(RGB(30,10,80), RGB(120,60,230), (uint32_t)(v + 254) / 10 & 31);
        if (ver) c = mezcla(c, RGB(10,4,40), (uint32_t)(r2 < 40 ? 20 : 8));
        c = mezcla(c, 0, (uint32_t)(r2 > 44 ? (r2 - 44) * 3 / 4 : 0)); if (r2 > 60) c = mezcla(c, RGB(160,200,255), 14);
        int hx = x + R / 3, hy = d + R / 2; if (hx * hx + hy * hy * 2 < R * R / 22) c = mezcla(c, 0xFFFF, 22);
        if ((unsigned)(cx + x) < W) linea[cx + x] = c;
    }
}
static void pintar(int y) {
    static const uint16_t luz[3] = {RGB(110,20,60), RGB(100,70,10), RGB(60,20,130)}; static const char *const n[3] = {"DADO", "MONEDA", "ORACULO"};
    for (int x = 0, yy = (y - 92) * (y - 92) * 5; x < 80; x += 2) { int dx = x - 80, d = (dx * dx + yy) >> 8; uint16_t c = d > 31 ? RGB(10,8,22) : mezcla(luz[modo], RGB(10,8,22), (uint32_t)d); linea[x] = linea[x + 1] = linea[158 - x] = linea[159 - x] = c; }
    int s = y - 100, a = (modo == ORACULO ? 34 : 40) - salto / 3; if (abs_(s) < 7) { int m = a * circulo((uint32_t)abs_(s) * 32 / 7) >> 8; for (int x = 80 - m; x < 80 + m; x++) linea[x] = mezcla(linea[x], 0, 16); }
    int tiembla = modo == ORACULO && t_tiro < TIRO_MS ? sn(t * 2) * 4 >> 7 : 0;
    if (modo == DADO) cubo(y, 80, 66 - salto, 26);
    else if (modo == MONEDA) moneda(y, 80, 66 - salto, 32, t_tiro < TIRO_MS ? (int)(TIRO_MS - t_tiro) * 1536 / TIRO_MS : 10, valor);
    else esfera(y, 80 + tiembla, 60, 42, listo);
    part_linea(mem, NP, y); texto(y, 5, 4, n[modo], 0xFFFF, 2);
    if (listo) {
        int e = t_tiro - TIRO_MS < 160 ? 4 : 3;
        if (modo == DADO) centrado(y, 142, 100, entero(valor, 1), RGB(255,230,90), e + 1);
        else if (modo == MONEDA) centrado(y, 80, 108, valor ? "CRUZ" : "CARA", RGB(255,230,90), e);
        else { const char *q = dice[valor]; int l = largo(q); centrado(y, 80, 56, q, 0xFFFF, l < 5 ? e : l < 12 ? 2 : l * 8 < 116 ? 2 : 1); centrado(y, 80, 112, "HA HABLADO", RGB(170,150,255), 2); }
    } else if (t_tiro > TIRO_MS) centrado(y, 80, 112, modo == ORACULO ? "PIENSA Y TOCA" : "TOCA: LANZAR", RGB(200,190,230), 2);
}
static void tarjeta(int y, uint32_t r) {
    if (y < 0) { orientar((int)(r / 14), (int)(r / 10), 0, 1); return; }
    for (int x = 0; x < TW; x++) { int d = (abs_(x - 46) + abs_(y - 30)) / 3; linea[x] = mezcla(RGB(110,20,70), RGB(14,8,26), (uint32_t)(d > 32 ? 32 : d)); }
    cubo(y, 46, 30, 17);
}
const app_t app_dado = {"DADO", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(255,70,130), {"TOCA: LANZAR", "2 TOQUES: OTRO MODO"}};
