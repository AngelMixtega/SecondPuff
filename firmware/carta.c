/* Carta de juego exagerada. Cada toque la hace saltar y sumar; al quinto, gran final y sale otra carta. */
#include "base.h"
#include "tablas_carta.h"
#include "imagenes.h"
#define NP 34
typedef struct { uint16_t iris[64]; part_t p[NP]; uint8_t llama[W / 2], tono[W / 2]; } mem_t;
#define mem (*(mem_t *)(void *)mem_app)
_Static_assert(sizeof(mem_t) <= 896, "carta no cabe");
#define TEX ((uint8_t *)(mem_app + 224))      /* 40 x 56 de 4 bits = 1120 bytes, desde la memoria externa */
enum { NORMAL, FINAL, SALE, ENTRA };
enum { LISA, METAL, HOLO, POLI };
static uint8_t cual, edicion, fase, golpe, tipo_g; static uint32_t t, t_fase, t_golpe, remolino; static int fichas, mult, v_fichas, v_mult, total, v_total, calor;
static resorte_t esc, rot, salto, temblor, inc; static char rotulo[12];
static const char *const nombre[5] = {"COMODIN", "AS", "REY", "CALAVERA", "EL SOL"}, *const ed[4] = {"", "METAL", "HOLO", "ARCOIRIS"};
/* por cuadro: como pasar de pixel a punto de la carta (1/4096 de punto) */
static int cx, cy, ka, kb, kc, kd, persp, dorso, medio, alto_, sombra;
static int seno16(int a) { int f = a & 15; return sn((uint32_t)(a >> 4)) * (16 - f) + sn((uint32_t)(a >> 4) + 1) * f; }     /* +-2032 */
static void descomprimir(void) { imagen(CARTAS + cual * 1120u, TEX, 1120); }
static void rotular(const char *a, int n, const char *b) { char *q = rotulo; while (*a) *q++ = *a++; for (const char *s = entero((uint32_t)n, 1); *s;) *q++ = *s++; while (*b) *q++ = *b++; *q = 0; }
static void abrir(void) {
    descomprimir();
    for (int i = 0; i < 64; i++) mem.iris[i] = arco((uint32_t)i);
    for (int i = 0; i < NP; i++) mem.p[i].vida = 0;
    fase = ENTRA; t_fase = 0; fichas = 0; mult = 1; v_fichas = v_mult = total = v_total = calor = 0; golpe = 0; t_golpe = 9999;
    esc.p = rot.p = salto.p = temblor.p = inc.p = 0; edicion = cual ? edicion : HOLO;
}
static void colocar(int x, int y, int escala, int giro, int vuelta) {
    int c = seno16(giro + 1024), s = seno16(giro), ag = cs_((uint32_t)vuelta); dorso = ag < 0; ag = abs_(ag); if (ag < 7) ag = 7;
    if (escala < 60) escala = 60;
    int ky = 1048576 / escala, kx = ky * 127 / ag;
    cx = x; cy = y; ka = c * (kx >> 2) / 508; kb = s * (kx >> 2) / 508; kc = -s * ky / 2032; kd = c * ky / 2032;
    medio = ((24 * escala * ag / 127 + 30 * escala * abs_(s) / 2032) >> 8) + 3; alto_ = ((30 * escala + 22 * abs_(s) / 8 * escala / 254) >> 8) + 2;
}
static int avanzar(uint32_t dt) {
    int d = (int)dt;
    if (g.ev_medio) return 1;
    t += dt; t_fase += dt; t_golpe += dt; remolino += dt * (uint32_t)(4 + calor / 6);
    if (g.tocando && fase == NORMAL && esc.p > -700) esc.p -= d * 9;            /* se hunde bajo el dedo */
    if (g.ev_toque && fase == NORMAL) {
        int r = azar() & 1 ? 1 : -1; golpe++; t_golpe = 0; tipo_g = golpe & 3;
        esc.v = 17000 + golpe * 3500; rot.v = r * (9000 + golpe * 2600); salto.v = -15000 - golpe * 2000; temblor.v = 9000 + golpe * 3000; inc.v = r * 26000;
        if (golpe == 1 || golpe == 3) { int n = 10 * (int)(1 + azar() % 5) + cual; fichas += n; rotular("+", n, ""); tipo_g = 0; }
        else if (golpe == 2) { mult += 4; rotular("+", 4, " MULT"); tipo_g = 1; }
        else if (golpe == 4) { int n = 2 + (int)(azar() & 1); mult *= n; rotular("X", n, " MULT"); tipo_g = 2; }
        else { fase = FINAL; t_fase = 0; fichas += 25; total = fichas * mult; if (total > 65535) total = 65535; if (total > aj.carta_max) aj.carta_max = (uint16_t)total; rotular("", total, "!"); tipo_g = 3; esc.v = 42000; }
        for (int i = 0; i < NP; i += 2) part_nueva(mem.p + i, 2, 80, 56, 90 + golpe * 22, mem.iris[azar() & 63], golpe > 3 ? 4 : 3);
    }
    if (fase == FINAL) { if (t_fase / 300 != (t_fase - dt) / 300 && t_fase < 1500) { part_nueva(mem.p, NP, 30 + (int)(azar() % 100), 40, 120, mem.iris[azar() & 63], 4); temblor.v = 14000; } if (t_fase > 2300) { fase = SALE; t_fase = 0; } }
    if (fase == SALE && t_fase > 320) { cual = (uint8_t)((cual + 1) % 5); descomprimir(); edicion = (uint8_t)((edicion + 1 + azar() % 3) & 3); fase = ENTRA; t_fase = 0; golpe = 0; fichas = 0; mult = 1; total = v_total = 0; v_fichas = 0; v_mult = 1; }
    if (fase == ENTRA && t_fase > 420) { fase = NORMAL; esc.v = -16000; temblor.v = 6000; }
    int meta = fase == FINAL ? 100 : golpe * 13; calor += (meta - calor) * d / 260 + (meta > calor) - (meta < calor);
    resorte(&esc, 170, 11, d); resorte(&rot, 150, 9, d); resorte(&salto, 190, 13, d); resorte(&temblor, 420, 13, d); resorte(&inc, 130, 9, d);
    v_fichas += (fichas - v_fichas + (fichas > v_fichas ? 3 : 0)) / 4; v_mult += (mult - v_mult + (mult > v_mult ? 2 : 0)) / 3; if (fase == FINAL && t_fase > 300) v_total += (total - v_total + 7) / 8;
    part_mover(mem.p, NP, d, 130);
    /* respira y se mece sola, como flotando */
    int x = 80 + (sn(t / 14) >> 5), y = 55 + (sn(t / 9) >> 5) + salto.p / 90, e = 412 + esc.p / 14, r = sn(t / 11) / 4 + rot.p / 22, v = (sn(t / 17) >> 4) + inc.p / 90;
    persp = (sn(t / 13 + 50) >> 2) + rot.p / 60; sombra = 5 - salto.p / 110 + esc.p / 160;
    if (fase == FINAL) { int k = (int)(t_fase < 1200 ? t_fase : 1200); v += k * 768 / 1200; e += sn((uint32_t)k * 128 / 1200) * 3 / 4; }
    if (fase == SALE) { int k = (int)t_fase; y -= k * k / 700; r += k * 2; x += k / 6; }
    if (fase == ENTRA) { int k = 420 - (int)(t_fase > 420 ? 420 : t_fase); y += k * k / 1300; r -= k; v += k * 256 / 420; }
    x += temblor.p * sn(t * 3) / 127 / 60; y += temblor.p * sn(t * 4 + 30) / 127 / 80;
    if (sombra < 2) sombra = 2;
    colocar(x, y, e, r, v);
    for (int i = 0; i < W / 2; i++) { int q = calor > 20 ? (calor - 20) * (150 + sn((uint32_t)i * 9 + t / 3) + sn((uint32_t)i * 23 - t / 2) / 2 + (int)(azar() & 31)) >> 9 : 0; mem.llama[i] = (uint8_t)(q < 0 ? 0 : q > 60 ? 60 : q); }
    return 0;
}
static RAPIDA void carta_linea(int y) {
    int dy = y - cy - sombra - 2;           /* primero la sombra */
    for (int paso = 0; paso < 2; paso++, dy = y - cy) {
        if (abs_(dy) > alto_ + 4) continue;
        int f = 256 + persp * dy / 64, a = ka * f >> 8, b = kb * f >> 8, x0 = cx + (paso ? 0 : sombra), x = x0 - medio - 6, x1 = x0 + medio + 6;
        if (x < 0) x = 0; if (x1 > W) x1 = W;
        int u = (x - x0) * a + dy * b + 20 * 4096, v = (x - x0) * kc + dy * kd + 28 * 4096;
        uint16_t *l = linea; const uint8_t *tex = TEX;
        while (x < x1 && ((unsigned)(u >> 12) > 39 || (unsigned)(v >> 12) > 55)) { x++; u += a; v += kc; }     /* hasta entrar; al salir se acaba */
        if (!paso) { for (; x < x1 && (unsigned)(u >> 12) <= 39 && (unsigned)(v >> 12) <= 55; x++, u += a, v += kc) { uint32_t p = l[x]; l[x] = (uint16_t)((p >> 1 & 0x7BEF)); } continue; }
        for (; x < x1; x++, u += a, v += kc) {
            int iu = u >> 12, iv = v >> 12; if ((unsigned)iu > 39 || (unsigned)iv > 55) break;
            uint32_t k = tex[iv * 20 + (iu >> 1)]; k = iu & 1 ? k & 15 : k >> 4; if (!k) continue;
            uint16_t c = pal_carta[k];
            if (dorso) {
                int m = iu < 3 || iu > 36 || iv < 3 || iv > 52, p = (iu + iv) % 8 == 0 || (iu - iv + 64) % 8 == 0, q = abs_(iu - 20) + abs_(iv - 28);
                c = k == 2 ? c : m ? RGB(250,244,228) : q < 7 ? RGB(255,210,70) : q < 9 ? RGB(110,16,40) : p ? RGB(240,90,90) : RGB(180,30,60);
            }
            if (k != 2) {
                int s = iu + iv, z = (s * 2 - (int)(t >> 4) + inc.p / 90) & 255;
                if (edicion == POLI) c = mez(c, mem.iris[(s + (int)(t >> 5) + inc.p / 120) & 63], k == 1 || k == 13 ? 15 : 8);
                else if (edicion == HOLO) { if (((iu * 3 - iv * 2 + (int)(t >> 5)) & 15) < 5) c = mez(c, mem.iris[(iv * 2 + (int)(t >> 4)) & 63], 13); }
                else if (edicion == METAL) c = mez(c, RGB(110,190,255), (uint32_t)(8 + (sn((uint32_t)(s * 7 - (int)(t >> 3))) >> 4)));
                if (z < 14) c = mezcla(c, 0xFFFF, (uint32_t)(z < 7 ? z * 3 : (14 - z) * 3));
            }
            if (t_golpe < 70 && fase != ENTRA) c = mezcla(c, 0xFFFF, 20);
            l[x] = c;
        }
    }
}
static RAPIDA void fondo(int y) {                  /* remolino de pintura que se calienta con el combo */
    static uint16_t p[5]; uint16_t *l = linea; if (y & 1) { for (int x = 0; x < W; x += 2) l[x] = l[x + 1] = p[mem.tono[x >> 1]]; return; }    /* el renglon par ya lo calculo */
    uint32_t r = remolino >> 7; int Y = y - 60; uint16_t c1 = mezcla(RGB(20,70,110), RGB(210,50,40), (uint32_t)(calor * 32 / 100 > 32 ? 32 : calor * 32 / 100)), c2 = mezcla(RGB(14,36,66), RGB(120,20,50), (uint32_t)(calor * 32 / 100 > 32 ? 32 : calor * 32 / 100)), c3 = RGB(18,20,34);
    int sy = sn((uint32_t)(Y * 2) + r) >> 2; p[0] = c1; p[1] = mezcla(c2, c1, 16); p[2] = c2; p[3] = mezcla(c3, c2, 16); p[4] = c3;
    for (int x = 0; x < W; x += 2) {
        int X = x - 80, a = X + sy, b = Y + (sn((uint32_t)(a * 2) - r) >> 2), v = sn((uint32_t)(a + b * 2) + r) + sn((uint32_t)(b * 3 - a) - r / 2) + (sn((uint32_t)(a * 3 + (sn((uint32_t)b * 3) >> 3))) >> 1);
        int q = v > 90 ? 0 : v > 70 ? 1 : v > -60 ? 2 : v > -80 ? 3 : 4; mem.tono[x >> 1] = (uint8_t)q; l[x] = l[x + 1] = p[q];
    }
}
static void pintar(int y) {
    static const uint16_t cg[4] = {RGB(40,140,250), RGB(240,60,60), RGB(240,60,60), RGB(255,170,30)};
    fondo(y);
    if (y < 106) for (int x = 0; x < W; x += 2) { int h = mem.llama[x >> 1], k = 106 - y; if (k <= h) linea[x] = linea[x + 1] = k * 3 < h ? RGB(255,240,150) : k * 3 < h * 2 ? RGB(255,160,40) : RGB(230,60,30); }
    carta_linea(y); part_linea(mem.p, NP, y);
    if (t_golpe < 900) {                    /* letrero que brota de la carta */
        int n = largo(rotulo), e = fase == FINAL ? 4 : 3, b = (int)(t_golpe < 120 ? 120 - t_golpe : 0) / 8, w = n * 4 * e + 8, ty = 14 - (int)t_golpe / 110 + b, x = 74 - w / 2 + (sn(t_golpe / 2) >> 5);
        if (y >= ty - 4 && y < ty + e * 5 + 4) { bloque(y, x + 2, y, w, 1, RGB(10,10,20)); bloque(y, x, y, w - 2, 1, y > ty + e * 5 + 1 ? RGB(20,20,40) : cg[tipo_g]); texto(y, x + 5, ty, rotulo, 0xFFFF, e); }
    } else { texto(y, 5, 4, nombre[cual], 0xFFFF, 2); texto(y, 5, 16, ed[edicion], mem.iris[(t >> 5) & 63], 1); }
    if (y >= 106) {
        int s = temblor.p / 110;
        bloque(y, 0, 106, W, 22, RGB(24,26,40)); bloque(y, 0, 106, W, 1, calor > 60 ? RGB(255,170,40) : RGB(80,90,120));
        if (fase == FINAL && t_fase > 300) { const char *q = entero((uint32_t)v_total, 1); centrado(y, 80 + s, 109, q, RGB(255,220,80), 3); return; }
        bloque(y, 6 + s, 109, 66, 16, RGB(30,110,220)); bloque(y, 88 - s, 109, 66, 16, RGB(210,50,50));
        centrado(y, 39 + s, 110, entero((uint32_t)v_fichas, 1), 0xFFFF, 3); centrado(y, 121 - s, 110, entero((uint32_t)v_mult, 1), 0xFFFF, 3); centrado(y, 80, 110, "X", RGB(255,120,120), 3);
    }
}
static void tarjeta(int y, uint32_t r) {
    if (y < 0) { if (!r) { descomprimir(); return; } t = r; t_golpe = 9999; edicion = edicion == POLI ? LISA : edicion; persp = sn(r / 13) >> 2; sombra = 4; colocar(46, 30, 236, sn(r / 9) / 3, (sn(r / 12) >> 3) + (r % 5200 < 700 ? (int)(r % 5200) * 256 / 700 : 0)); return; }
    for (int x = 0; x < TW; x += 2) { int v = sn((uint32_t)(x * 2 + (sn((uint32_t)y * 3 + (r >> 5)) >> 2))) + sn((uint32_t)(y * 4 - x) - (r >> 5)); linea[x] = linea[x + 1] = v > 60 ? RGB(190,50,50) : v > -60 ? RGB(30,80,130) : RGB(16,24,44); }
    carta_linea(y);
}
const app_t app_carta = {"CARTA LOCA", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(255,60,60), {"TOCA LA CARTA!", 0}};
