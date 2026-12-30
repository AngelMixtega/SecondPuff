/* Reloj: tarjetas que giran (flip) y ciberpunk. Toque = cambiar de estilo; la tercera pantalla pone la hora. */
#include "base.h"
enum { FLIP, CIBER, AJUSTE };
#define GIRO_MS 420
static uint8_t ver[6], antes[6], campo; static int16_t giro[6]; static uint32_t t, falla; static uint8_t dig[4];
static void digitos(uint8_t *d) { uint32_t s = g.hora / 1000, h = s / 3600, m = s / 60 % 60; s %= 60; d[0] = (uint8_t)(h / 10); d[1] = (uint8_t)(h % 10); d[2] = (uint8_t)(m / 10); d[3] = (uint8_t)(m % 10); d[4] = (uint8_t)(s / 10); d[5] = (uint8_t)(s % 10); }
static void abrir(void) { digitos(ver); for (int i = 0; i < 6; i++) { antes[i] = ver[i]; giro[i] = 0; } campo = 0; if (aj.reloj > 1) aj.reloj = 0; if (!g.hora_ok) aj.reloj = AJUSTE; }
static int avanzar(uint32_t dt) {
    uint8_t d[6];
    t += dt;
    if (campo) {                            /* poniendo la hora: toque suma 1, mantener pasa al siguiente numero */
        uint8_t *q = &dig[campo - 1]; int tope = campo == 1 ? 2 : campo == 2 ? (dig[0] == 2 ? 3 : 9) : campo == 3 ? 5 : 9;
        if (g.ev_toque) *q = (uint8_t)(*q < tope ? *q + 1 : 0);
        if (g.ev_medio) {
            if (dig[0] == 2 && dig[1] > 3) dig[1] = 3;
            if (++campo > 4) { campo = 0; g.hora = ((dig[0] * 10u + dig[1]) * 60 + dig[2] * 10u + dig[3]) * 60000u; g.hora_ok = 1; aj.reloj = FLIP; abrir(); }
        }
        g.ayuda = campo == 4 ? "SUELTA: LISTO" : "SUELTA: SIGUIENTE"; if (!campo) g.ayuda = "SUELTA PARA SALIR";
        return 0;
    }
    if (g.ev_medio) { if (aj.reloj != AJUSTE) return 1; digitos(d); for (int i = 0; i < 4; i++) dig[i] = d[i]; campo = 1; g.ayuda = "SUELTA: SIGUIENTE"; return 0; }
    if (g.ev_toque) { aj.reloj = (uint8_t)(aj.reloj < AJUSTE ? aj.reloj + 1 : 0); falla = 260; }
    g.ayuda = aj.reloj == AJUSTE ? "SUELTA: PONER HORA" : "SUELTA PARA SALIR";
    digitos(d);
    for (int i = 0; i < 6; i++) {
        if (giro[i] > 0) { giro[i] = (int16_t)(giro[i] - (int)dt); if (giro[i] < 0) giro[i] = 0; }
        if (d[i] != ver[i]) { antes[i] = ver[i]; ver[i] = d[i]; giro[i] = GIRO_MS; if (i < 4) falla = 200; }
    }
    if (falla > dt) falla -= dt; else falla = azar() % 130 == 0 ? 160 : 0;
    return 0;
}
/* Una tarjeta partida en dos: la mitad de arriba cae, y al pasar la bisagra se ve el numero nuevo */
static void tarjeta_flip(int y, int x, int ty, int w, int h, int i) {
    int r = y - ty, m = h / 2, abajo = r >= m, d = abajo && giro[i] ? antes[i] : ver[i], s = r, sombra = 0;
    if (r < 0 || r >= h) return;
    uint32_t base = abajo ? RGB(46,46,54) : RGB(34,34,42);
    if (giro[i]) {
        int f = 256 - giro[i] * 256 / GIRO_MS;
        if (f < 128) { int hf = m * cs_((uint32_t)f / 2) >> 7; if (!abajo && hf && r >= m - hf) { d = antes[i]; s = m - (m - r) * m / hf; sombra = f / 11; } }
        else { int hf = m * sn((uint32_t)(f - 128) / 2) >> 7; if (abajo && hf && r < m + hf) { d = ver[i]; s = m + (r - m) * m / hf; sombra = -(256 - f) / 14; } else if (abajo) sombra = 7; }
    }
    uint16_t c = mezcla(base, sombra < 0 ? 0xFFFF : 0, (uint32_t)abs_(sombra)); c = mezcla(c, 0xFFFF, (uint32_t)(abajo ? (h - r) * 4 / h : 3 - r * 6 / h > 0 ? 3 - r * 6 / h : 0));
    int e = r < 3 ? 3 - r : r >= h - 3 ? r - h + 4 : 0; if (e > 2) e = 3;
    bloque(y, x + e, y, w - e * 2, 1, c);
    int hd = h * 3 / 4, y0 = (h - hd) / 2;
    if (s >= y0 && s < y0 + hd) numero_fila(x + w / 8, w * 3 / 4, d, (s - y0) * 44 / hd, mezcla(RGB(250,246,236), 0, (uint32_t)(sombra > 0 ? sombra : 0)));
    if (r == m || r == m - 1) bloque(y, x, y, w, 1, r == m ? 0 : RGB(16,16,20));
    if (r >= m - 4 && r < m + 4) { bloque(y, x - 1, y, 3, 1, RGB(120,120,130)); bloque(y, x + w - 2, y, 3, 1, RGB(120,120,130)); }
}
static void flip(int y) {
    for (int x = 0; x < W; x++) linea[x] = mezcla(RGB(66,34,24), RGB(24,14,16), (uint32_t)((sn((uint32_t)(y * 9 + (sn((uint32_t)x) >> 4))) + 128) >> 4) + (uint32_t)y / 10);    /* madera */
    static const uint8_t px[4] = {5, 42, 84, 121};
    for (int i = 0; i < 4; i++) { bloque(y, px[i] + 2, 26, 34, 62, RGB(14,8,10)); tarjeta_flip(y, px[i], 22, 34, 62, i); }
    if (g.hora % 1000 < 500) { bloque(y, 78, 42, 4, 4, RGB(250,240,220)); bloque(y, 78, 58, 4, 4, RGB(250,240,220)); }
    tarjeta_flip(y, 118, 94, 17, 28, 4); tarjeta_flip(y, 137, 94, 17, 28, 5);
    texto(y, 6, 100, g.hora < 12 * 3600000u ? "AM" : "PM", RGB(255,200,120), 3);
    bloque(y, 6, 120, 100, 2, RGB(20,10,10)); bloque(y, 6, 120, (int)(g.hora / 600 % 100), 2, RGB(255,150,60));
    texto(y, 6, 4, "RELOJ", RGB(210,160,120), 2);
}
/* ciudad de neon: alturas de edificios por columna */
static int torre(int x, int k) { uint32_t z = (uint32_t)(x / (k ? 9 : 14) + k * 50) * 2654435761u; return (int)(z >> 27) + (k ? 6 : 14); }
static void ciber(int y) {
    int f = falla ? (int)(((uint32_t)(y / 5) * 2654435761u + (t >> 5) * 7919u) >> 29) - 3 : 0; if (falla && abs_(f) < 2) f = 0;
    int suelo = 98;
    uint16_t cielo = y < suelo ? mezcla(RGB(6,4,24), RGB(120,16,110), (uint32_t)(y * 26 / suelo)) : RGB(8,4,22);
    for (int x = 0; x < W; x++) linea[x] = cielo;
    if (y < suelo) {
        int d = y - 66; if (abs_(d) < 30 && (y < 66 || (y - 66) % 6 > 1)) { int m = 30 * circulo((uint32_t)abs_(d) * 32 / 30) >> 8; for (int x = 80 - m; x < 80 + m; x++) linea[x] = mezcla(linea[x], mezcla(RGB(255,220,80), RGB(255,40,140), (uint32_t)(d + 30) / 2), 17); }
        for (int k = 0; k < 2; k++) for (int x = 0; x < W; x++) if (suelo - y <= torre(x + (k ? 0 : (int)(t / 400)), k)) linea[x] = k ? ((x % 9) & 1) && (y & 1) && ((uint32_t)(x * 31 + y * 17) * 2654435761u >> 30) == 0 ? RGB(0,240,255) : RGB(10,8,34) : RGB(44,14,74);
    } else {                                /* piso en perspectiva */
        int z = y - suelo + 1; uint32_t lin = 6000u / (uint32_t)(z + 6) + t / 14; uint16_t n = RGB(230,30,190);
        if ((lin & 31) < 3) bloque(y, 0, y, W, 1, mezcla(cielo, n, (uint32_t)(8 + z / 2)));
        for (int i = -9; i < 10; i++) { int x = 80 + i * (8 + z); if ((unsigned)x < W) linea[x] = mezcla(cielo, n, (uint32_t)(10 + z / 2)); }
    }
    static const uint8_t px[4] = {6, 41, 87, 122};
    for (int i = 0; i < 4; i++) {
        numero_g(y, px[i] - 2 + f, 27, 32, 50, ver[i], RGB(255,0,130)); numero_g(y, px[i] + 2 + f, 25, 32, 50, ver[i], RGB(0,200,255));
        numero_g(y, px[i] + f, 26, 32, 50, ver[i], (y & 3) == 3 ? RGB(190,230,240) : 0xFFFF);
    }
    if (g.hora % 1000 < 500) { bloque(y, 78 + f, 40, 5, 5, RGB(0,240,255)); bloque(y, 78 + f, 58, 5, 5, RGB(255,0,130)); }
    texto(y, 5 + f, 4, "SISTEMA 05", RGB(0,240,255), 2);
    marco(y, 3, 21, 154, 61, falla ? RGB(255,0,130) : RGB(0,120,150)); bloque(y, 3, 21, 14, 2, RGB(0,240,255)); bloque(y, 143, 80, 14, 2, RGB(0,240,255));
    static char s[] = "SEG 00"; s[4] = (char)('0' + ver[4]); s[5] = (char)('0' + ver[5]);
    texto(y, 6, 86, s, RGB(255,230,60), 2);
    for (int i = 0; i < 20; i++) bloque(y, 60 + i * 5, 87, 3, 8, i < (int)(g.hora / 3000 % 20) ? RGB(255,230,60) : RGB(50,40,60));
}
static void ajuste(int y) {
    bloque(y, 0, 0, W, H, y & 1 ? RGB(8,10,24) : RGB(12,16,34));
    texto(y, 5, 4, "PONER HORA", RGB(255,230,60), 2);
    uint8_t d[6]; digitos(d);
    static const uint8_t px[4] = {8, 43, 87, 122};
    for (int i = 0; i < 4; i++) {
        int s = campo == i + 1; uint16_t c = s ? 0xFFFF : RGB(80,150,180);
        if (s) { marco(y, px[i] - 3, 25, 34, 56, RGB(0,240,255)); bloque(y, px[i] - 1, 84, 30, 3, t & 256 ? RGB(0,240,255) : RGB(0,90,110)); }
        numero_g(y, px[i], 31, 28, 44, campo ? dig[i] : d[i], c);
    }
    bloque(y, 78, 42, 4, 4, 0xFFFF); bloque(y, 78, 58, 4, 4, 0xFFFF);
    centrado(y, 80, 94, campo ? "TOCA: SUMA 1" : g.hora_ok ? "MANTEN 1 S: CAMBIAR" : "MANTEN 1 S: PONER", RGB(150,240,255), 2);
    centrado(y, 80, 109, campo ? "MANTEN: SIGUIENTE" : "TOCA: VER RELOJ", RGB(255,150,220), 2);
}
static void pintar(int y) { if (campo || aj.reloj == AJUSTE) ajuste(y); else if (aj.reloj == CIBER) ciber(y); else flip(y); }
static void tarjeta(int y, uint32_t r) {
    static int8_t e; uint8_t d[6];
    if (y < 0) { digitos(d); int f = (int)(r % 2000); e = 0; for (int i = 0; i < 4; i++) { ver[i] = d[i]; antes[i] = d[i]; giro[i] = 0; } if (f < GIRO_MS) giro[3] = (int16_t)(GIRO_MS - f); return; }
    bloque(y, 0, y, TW, 1, RGB(50 - y / 3, 26, 24 + y / 3)); (void)e;
    for (int i = 0; i < 4; i++) tarjeta_flip(y, 4 + i * 20 + (i > 1) * 5, 12, 19, 36, i);
    if (r & 512) { bloque(y, 44, 24, 3, 3, 0xFFFF); bloque(y, 44, 34, 3, 3, 0xFFFF); }
}
const app_t app_reloj = {"RELOJ", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(255,150,60), {0, 0}};
