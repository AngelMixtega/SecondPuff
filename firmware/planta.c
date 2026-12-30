/* Terrario con 6 plantas. Toque = regar; dos toques = otra planta; mantener ~1 s = salir.
 * Cada planta crece con el riego, se marchita sin agua y se mueve al tocarla. El tiempo corre como el de la mascota. */
#include "base.h"
#define MAXF 124
#define GOTAS 10
#define SUELO 98
enum { CACTUS, GIRASOL, BONSAI, HELECHO, ATRAPA, SUCULENTA };
static const char *const nombre[6] = {"CACTUS", "GIRASOL", "BONSAI", "HELECHO", "ATRAPAMOSCAS", "SUCULENTA"};
typedef struct { forma_t f[MAXF]; part_t gota[GOTAS], brillo[14]; } mem_t;
#define mem (*(mem_t *)(void *)mem_app)
_Static_assert(sizeof(mem_t) <= sizeof mem_app, "planta no cabe");
static uint8_t nf, noche; static resorte_t vaiven, salto; static uint32_t t, t_mord; static int16_t mosca_x, mosca_y;
static uint32_t cuenta;
static forma_t *destino; static int maxf;
static int esc, viento, seca;               /* tamano 0..256, giro por el aire, marchitez 0..32 */
static uint16_t tono(uint16_t c) { return seca ? mezcla(c, RGB(150,110,50), (uint32_t)seca) : c; }
/* elipse que nace en (x, y) y se extiende hacia el angulo; medidas en 1/16 px ya escaladas */
static void hoja(int x, int y, int l, int b, int ang, uint16_t c, int modo) {
    if (nf >= maxf || l < 8) return;
    l /= 2; forma(&destino[nf++], x + (cs_((uint32_t)ang) * l >> 7), y + (sn((uint32_t)ang) * l >> 7), l, b / 2, (uint32_t)ang, tono(c), modo);
}
static void disco(int x, int y, int r, int ry, uint16_t c, int modo) { if (nf < maxf && r > 7) forma(&destino[nf++], x, y, r, ry, 0, tono(c), modo); }
#define E(v) ((v) * esc >> 4)               /* v en pixeles a tamano completo */
#define ARRIBA 192

void planta_segundo(void) {                 /* un segundo: el agua baja en unos 25 min */
    if (++cuenta % 15) return;
    for (int i = 0; i < 6; i++) if (aj.agua[i]) aj.agua[i]--; 
}
static FRIA void cactus(int x, int y) {
    uint16_t c = RGB(60,160,90), o = RGB(34,110,64); int v = viento / 3, a = ARRIBA + v;
    int bx = x + (cs_((uint32_t)a) * E(24) >> 7);
    hoja(x - E(1), y - E(18), E(20), E(9), 128 + 4, c, VOLUMEN); hoja(x - E(19), y - E(15), E(24), E(9), a, c, VOLUMEN);
    hoja(x + E(1), y - E(26), E(20), E(8), 252, c, VOLUMEN); hoja(x + E(18), y - E(23), E(26), E(8), a, c, VOLUMEN);
    hoja(x, y + E(2), E(62), E(23), a, c, VOLUMEN);
    for (int i = -1; i < 2; i++) hoja(x + i * E(5), y - E(3), E(52), E(1), a, o, PLANA);
    if (esc > 150) {
        int fx = bx + (cs_((uint32_t)a) * E(34) >> 7), fy = y - E(58);
        for (int i = 0; i < 7; i++) hoja(fx, fy, E(9), E(5), 128 + i * 21 + v, i & 1 ? RGB(255,120,180) : RGB(255,70,140), HOJA);
        disco(fx, fy - E(1), E(2), E(2), RGB(255,220,90), PLANA);
    }
}
static FRIA void girasol(int x, int y) {
    int a = ARRIBA, px = x, py = y + 16; uint16_t v = RGB(60,150,60);
    for (int i = 0; i < 6; i++) {
        a = ARRIBA + viento * (i + 1) / 6 + (i > 3 ? seca : 0); hoja(px, py, E(12), E(4), a, v, VOLUMEN);
        int nx = px + (cs_((uint32_t)a) * E(10) >> 7), ny = py + (sn((uint32_t)a) * E(10) >> 7);
        if (i == 1 || i == 3) { int d = seca + viento / 2; hoja(nx, ny, E(24), E(10), 232 + d, RGB(80,176,70), HOJA); hoja(nx, ny + E(3), E(22), E(10), 152 - d, RGB(70,160,64), HOJA); }
        px = nx; py = ny;
    }
    int r = esc > 90 ? E(18) * (esc - 60) / 196 : 0; if (r < 24) { disco(px, py, E(5), E(6), RGB(110,180,60), VOLUMEN); return; }
    int g = viento * 2 + (int)(t >> 7);
    for (int k = 0; k < 2; k++) for (int i = 0; i < 13; i++) hoja(px, py, r + (k ? 0 : r / 5), r * 2 / 5, i * 256 / 13 + k * 10 + g, k ? RGB(255,206,40) : RGB(240,150,20), HOJA);
    disco(px, py, r / 2, r / 2, RGB(110,60,24), VOLUMEN); disco(px, py, r / 3, r / 3, RGB(70,36,16), PLANA);
    for (int i = 0; i < 8; i++) disco(px + (cs_((uint32_t)i * 32) * r * 2 >> 10) * 3 / 2, py + (sn((uint32_t)i * 32) * r * 2 >> 10) * 3 / 2, 10, 10, RGB(200,130,50), PLANA);
}
static FRIA void bonsai(int x, int y) {
    static const int8_t copa[][3] = {{-24,-34,11},{-12,-40,12},{2,-52,13},{16,-46,12},{26,-34,10},{-30,-28,7},{8,-38,10},{33,-29,6},{-4,-58,8}};
    uint16_t m = RGB(120,76,48); int v = viento;
    hoja(x - E(3), y + E(3), E(22), E(13), 200, m, VOLUMEN); hoja(x + E(1), y - E(12), E(20), E(10), 176 + v / 4, m, VOLUMEN); hoja(x - E(5), y - E(25), E(22), E(7), 206 + v / 3, m, VOLUMEN);
    hoja(x - E(3), y - E(20), E(28), E(5), 150 + v / 3, m, VOLUMEN); hoja(x, y - E(26), E(30), E(5), 236 + v / 3, m, VOLUMEN);
    for (int k = 0; k < 2; k++) for (unsigned i = 0; i < sizeof copa / 3; i++) {
        int cx = x + E(copa[i][0]) + v * copa[i][1] / -5, cy = y + E(copa[i][1]) + E(seca / 8) + (sn((t >> 5) + i * 50) >> 5);
        if (!k) disco(cx, cy, E(copa[i][2]) + 8, E(copa[i][2]) * 3 / 4, RGB(214,90,140), VOLUMEN);
        else for (int j = 0; j < 4; j++) disco(cx + (cs_((uint32_t)(i * 37 + j * 71)) * E(copa[i][2]) >> 8) * 3 / 2, cy + (sn((uint32_t)(i * 53 + j * 71)) * E(copa[i][2]) >> 8), E(3), E(2), j & 1 ? RGB(255,214,230) : RGB(255,160,200), PLANA);
    }
}
static FRIA void helecho(int x, int y) {
    static const int8_t rama[] = {-52, 50, -36, 34, -20, 18, -4};
    for (int r = 0; r < 7; r++) {
        int a = ARRIBA + rama[r] / 2 + viento / 2, px = x + rama[r] * 2, py = y, s = rama[r] < 0 ? -1 : 1; uint16_t c = r & 1 ? RGB(60,170,80) : RGB(44,140,70);
        for (int i = 0; i < 8; i++) {
            a += s * (4 + (i > 3 ? 4 : 0) + seca / 5) + viento / 6;
            int nx = px + (cs_((uint32_t)a) * E(7) >> 7), ny = py + (sn((uint32_t)a) * E(7) >> 7), l = E(13 - i);
            hoja(nx, ny, l, E(4), a + 44, c, PLANA); hoja(nx, ny, l, E(4), a - 44, mezcla(c, 0xFFFF, 6), PLANA);
            px = nx; py = ny;
        }
    }
}
static FRIA void atrapa(int x, int y) {
    static const int8_t tallo[][2] = {{-46,30},{44,32},{-24,44},{22,48},{-2,56}};
    int cierra = t_mord ? (t_mord > 900 ? (1200 - (int)t_mord) / 12 : (int)t_mord > 250 ? 25 : (int)t_mord / 10) : 0;
    for (int i = 0; i < 5; i++) hoja(x, y + 8, E(20), E(7), 140 + i * 26, RGB(70,160,60), HOJA);
    for (int i = 0; i < 5; i++) {
        int a = ARRIBA + tallo[i][0] * 3 / 4 + viento + (tallo[i][0] < 0 ? -seca : seca) / 2, l = E(tallo[i][1]);
        hoja(x, y, l, E(4), a, RGB(90,180,70), VOLUMEN);
        int px = x + (cs_((uint32_t)a) * l >> 7), py = y + (sn((uint32_t)a) * l >> 7), ab = 34 - (i == 4 ? cierra : cierra / 2) + (sn((t >> 5) + (uint32_t)i * 40) >> 5), g = E(i == 4 ? 19 : 14);
        for (int k = 0; k < 2; k++) {
            int b = k ? a + ab : a - ab;
            for (int j = 1; j < 5; j++) hoja(px + (cs_((uint32_t)b) * g * j >> 7) / 5, py + (sn((uint32_t)b) * g * j >> 7) / 5, g / 3, 12, k ? b - 50 : b + 50, RGB(210,230,120), PLANA);
            hoja(px, py, g, g / 2, b, RGB(110,190,70), VOLUMEN); hoja(px, py, g * 7 / 8, g / 3, k ? b - 4 : b + 4, RGB(226,50,90), PLANA);
        }
    }
}
static FRIA void suculenta(int x, int y) {
    y -= E(12); int late = sn(t >> 5) >> 6;
    for (int r = 0; r < 4; r++) {
        int n = 11 - r * 2, l = E(33 - r * 8) + late * (4 - r);
        for (int i = 0; i < n; i++) {
            int a = i * 256 / n + r * 13 + viento / 2, lx = cs_((uint32_t)a), ly = sn((uint32_t)a), q = l * (180 + abs_(lx) * 76 / 127) >> 8;
            uint16_t c = r == 0 ? RGB(50,130,120) : r == 1 ? RGB(80,170,150) : r == 2 ? RGB(130,210,180) : RGB(190,240,200);
            hoja(x, y + seca * 2, q, E(11 - r * 2), a, c, HOJA);
            if (r < 3) disco(x + (lx * q >> 7), y + seca * 2 + (ly * q >> 7), E(2), E(2), RGB(255,110,150), PLANA);
        }
    }
}
static void construir(void) {
    static void (*const hace[6])(int, int) = {cactus, girasol, bonsai, helecho, atrapa, suculenta};
    int c = aj.crece[aj.planta], a = aj.agua[aj.planta];
    esc = 120 + c * 208 / 100 + salto.p / 8; if (esc > 356) esc = 356; if (esc < 40) esc = 40;
    seca = a < 25 ? 25 - a : 0; viento = (sn(t >> 4) >> 5) + (sn(t / 23 + 40) >> 6) + vaiven.p / 32;
    nf = 0; destino = mem.f; maxf = MAXF;
    hace[aj.planta](80 * 16, SUELO * 16);
}
static FRIA void abrir(void) {
    for (unsigned i = 0; i < sizeof mem / 4; i++) mem_app[i] = 0;
    if (aj.planta > 5) aj.planta = 0;
    for (int i = 0; i < 6; i++) { if (aj.crece[i] > 100) aj.crece[i] = 45; if (aj.agua[i] > 100) aj.agua[i] = 70; }
    vaiven.p = vaiven.v = salto.p = salto.v = 0; t_mord = 0;
}
static int avanzar(uint32_t dt) {
    static uint8_t cae;
    if (g.ev_medio) return 1;
    t += dt;
    if (g.ev_baja) { vaiven.v += azar() & 1 ? 5200 : -5200; t_mord = 1200; }     /* reacciona en cuanto la tocan */
    if (g.ev_doble) { aj.planta = (uint8_t)(aj.planta < 5 ? aj.planta + 1 : 0); salto.p = -900; g.t_pista = 9999; for (int i = 0; i < GOTAS; i++) mem.gota[i].vida = 0; cae = 0; }
    else if (g.ev_toque) for (int i = 0; i < GOTAS; i++) { mem.gota[i] = (part_t){(int16_t)((44 + (int)(azar() % 72)) * 16), (int16_t)(-(int)(azar() % 30) * 16), 0, 90, 255, 2, RGB(120,200,255)}; cae = 1; }
    part_mover(mem.gota, GOTAS, (int)dt, 260); part_mover(mem.brillo, 14, (int)dt, aj.planta == BONSAI ? 12 : -30);
    int llego = 0;
    for (int i = 0; i < GOTAS; i++) if (mem.gota[i].vida) { mem.gota[i].vida = 255; if (mem.gota[i].y > (SUELO - 14 - (i & 3) * 9) * 16) { mem.gota[i].vida = 0; llego = 1; } }
    if (llego) { vaiven.v += (azar() & 1 ? 700 : -700); }
    if (cae && llego) {
        cae = 0; int p = aj.planta, a = aj.agua[p] + 25;
        aj.agua[p] = (uint8_t)(a > 100 ? 100 : a); if (aj.crece[p] < 100) aj.crece[p] = (uint8_t)(aj.crece[p] > 96 ? 100 : aj.crece[p] + 4);
        salto.v += 4200; part_nueva(mem.brillo, 14, 80, 60, 60, RGB(255,240,150), 2);
    }
    if (aj.planta == BONSAI && azar() % 24 == 0) { part_t *p = &mem.brillo[azar() % 14]; if (!p->vida) *p = (part_t){(int16_t)((50 + (int)(azar() % 60)) * 16), 50 * 16, (int16_t)((int)(azar() % 20) - 10), 12, 250, 2, RGB(255,170,205)}; }
    resorte(&vaiven, 60, 4, (int)dt); resorte(&salto, 90, 7, (int)dt);
    t_mord = t_mord > dt ? t_mord - dt : 0;
    noche = g.hora_ok ? g.hora < 6 * 3600000u || g.hora > 19 * 3600000u : (t >> 15 & 1);
    /* la mosca ronda; la atrapamoscas la espanta (o la come) al cerrar */
    int huye = t_mord ? 14 : 0;
    mosca_x = (int16_t)(80 + (sn(t / 13) * 40 >> 7) + (sn(t / 5) >> 4)); mosca_y = (int16_t)(38 + (sn(t / 9 + 30) * 14 >> 7) - huye);
    construir();
    return 0;
}
static int vidrio(int y) { return y < 12 ? 0 : y < 18 ? 34 : y < 34 ? 34 + (circulo((uint32_t)(34 - y) * 2) * 30 >> 8) : y < 112 ? 64 : 64 - (y - 112) * 2; }
static void pintar(int y) {
    uint16_t *l = linea; int m = vidrio(y);
    uint16_t a = noche ? RGB(12 + y / 10, 14 + y / 8, 44 + y / 4) : RGB(150 + y / 3, 206 + y / 8, 226 - y / 4);
    for (int x = 0; x < W; x++) l[x] = a;
    if (noche) { uint32_t z = (uint32_t)y * 2654435761u; if ((z >> 28) < 4) l[(z >> 8) % 160] = 0xFFFF; }
    if (y > 104) bloque(y, 0, 104, W, 24, noche ? RGB(40,30,46) : RGB(176,128,84));
    if (y == 104) bloque(y, 0, 104, W, 1, noche ? RGB(70,56,80) : RGB(210,164,112));
    if (m) {
        uint16_t v = mezcla(a, noche ? RGB(40,80,90) : RGB(220,250,240), 9); if (y < 104) bloque(y, 80 - m, y, m * 2, 1, v); else for (int x = 80 - m; x < 80 + m; x++) l[x] = mez(l[x], noche ? RGB(40,80,90) : RGB(220,250,240), 9);
        if (y >= SUELO - 4 && y < 118) {    /* tierra, musgo y piedritas */
            int q = y - SUELO;
            for (int x = 80 - m + 2; x < 78 + m; x++) {
                int borde = (sn((uint32_t)x * 5) + sn((uint32_t)x * 13 + 60)) >> 6; if (q < borde) continue;
                uint32_t z = (uint32_t)(x * 7919 + y * 104729) * 2654435761u >> 28;
                l[x] = q < borde + 3 ? (z & 1 ? RGB(90,170,70) : RGB(66,140,56)) : q > 13 ? (z > 7 ? RGB(150,146,150) : RGB(116,112,120)) : z > 13 ? RGB(130,90,60) : z & 1 ? RGB(84,54,38) : RGB(72,46,34);
            }
        }
    }
    formas_linea(mem.f, nf, y);
    if (!noche && abs_(y - mosca_y) < 2) bloque(y, mosca_x, mosca_y, 3, 2, RGB(30,30,40));
    if (!noche && y == mosca_y - 1 && (t >> 5 & 1)) { bloque(y, mosca_x - 1, y, 5, 1, 0xFFFF); }
    if (noche) for (int i = 0; i < 5; i++) {        /* luciernagas */
        int x = 80 + (sn(t / 40 + (uint32_t)i * 57) * 50 >> 7), v = 54 + (sn(t / 31 + (uint32_t)i * 83) * 30 >> 7), b = sn(t / 9 + (uint32_t)i * 60);
        if (b > 0 && (y == v || y == v + 1)) for (int k = 0; k < 2; k++) l[x + k] = mezcla(l[x + k], RGB(220,255,110), (uint32_t)b >> 2);
    }
    part_linea(mem.brillo, 14, y); part_linea(mem.gota, GOTAS, y);
    if (m) {                                /* reflejos del vidrio */
        for (int k = 0; k < 2; k++) { l[80 - m + k] = mezcla(l[80 - m + k], 0xFFFF, k ? 10 : 20); l[79 + m - k] = mezcla(l[79 + m - k], 0xFFFF, k ? 6 : 16); }
        if (y > 30 && y < 90) for (int k = 7; k < 11; k++) l[80 - m + k] = mezcla(l[80 - m + k], 0xFFFF, 7);
        if (y < 18) bloque(y, 80 - m - 2, 12, m * 2 + 4, 6, y < 14 ? RGB(214,160,100) : RGB(170,116,68));
    }
    texto(y, 4, 2, nombre[aj.planta], noche ? 0xFFFF : RGB(30,60,60), 2);
    if (y > 118) {
        bloque(y, 0, 119, W, 9, RGB(16,22,30));
        icono(y, 3, 120, 4, RGB(90,190,255), 1); bloque(y, 14, 121, 60, 5, RGB(40,54,70)); bloque(y, 14, 121, aj.agua[aj.planta] * 60 / 100, 5, aj.agua[aj.planta] < 25 && (t & 512) ? RGB(255,90,70) : RGB(80,180,255));
        texto(y, 82, 121, "CRECE", RGB(150,240,150), 1); bloque(y, 104, 121, 52, 5, RGB(40,54,70)); bloque(y, 104, 121, aj.crece[aj.planta] * 52 / 100, 5, RGB(90,220,100));
    }
}
static void tarjeta(int y, uint32_t r) {
    forma_t *f = (forma_t *)(void *)(mem_app + 512);        /* despues del acuario del menu */
    if (y < 0) {
        t = r; esc = 200; seca = 0; viento = sn(r >> 4) >> 4; nf = 0; destino = f; maxf = 40;
        int x = 46 * 16, a = ARRIBA + viento / 2, px = x + (cs_((uint32_t)a) * 26 >> 3), py = 24 * 16;
        hoja(x, 50 * 16, 27 * 16, 50, a, RGB(60,160,70), VOLUMEN); hoja(x, 42 * 16, 300, 120, 228 + viento, RGB(80,190,80), HOJA); hoja(x, 44 * 16, 300, 120, 156 + viento, RGB(70,170,70), HOJA);
        for (int i = 0; i < 12; i++) hoja(px, py, 270, 110, i * 256 / 12 + (int)(r >> 6), i & 1 ? RGB(255,210,60) : RGB(255,160,40), HOJA);
        disco(px, py, 110, 110, RGB(110,60,30), VOLUMEN); return;
    }
    bloque(y, 0, y, TW, 1, RGB(20 + y, 70 + y, 70 + y / 2));
    bloque(y, 28, 47, 36, 13, y < 50 ? RGB(220,130,80) : RGB(184,96,58));
    formas_linea(f, nf, y);
}
const app_t app_planta = {"TERRARIO", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(90,230,120), {"TOCA: REGAR", "2 TOQUES: OTRA"}};
