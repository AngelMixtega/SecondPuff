/* Prueba 5 en RAM: 5 animaciones con porcentaje de pila siempre visible. Touch corto = siguiente; touch 2 s = encender/apagar. No toca la flash.
 * Todo se calcula linea por linea: un cuadro completo (40 KB) no cabe en los 8 KB de RAM. */
#include <stdint.h>
#include "curva_bateria.h"
#ifdef SIMULACION
#define INICIO
#define INICIO_DATOS
#else
/* Lo que solo se usa al arrancar comparte RAM con mem[]: se sobrescribe cuando empieza la primera animacion */
#define INICIO __attribute__((section(".inicio"), noinline))
#define INICIO_DATOS __attribute__((section(".inicio_datos")))
#endif
#include "lcd_init.h"
#define W 160
#define H 128
#define ORIENTACION 0xE8        /* 0x28 = girada media vuelta */
#define TOQUE_MAX_MS 700
#define MANTENER_MS 2000
#define REBOTE_MS 25
#define CUADRO_MS 33            /* 30 cuadros por segundo */
#define TITULO_MS 700
/* Esquina reservada para la pila: ninguna animacion dibuja ahi, por eso no parpadea */
#define PX 112
#define PH 16
#define BAT_MS 2000
void cs(int v); void dc(int v); void rst(int v); void luz(int on);
void spi(uint8_t b); void spi2(uint16_t v); void spi_fin(void); void spi_rapido(void);
void ms(uint32_t n); uint32_t millis(void); void placa_init(void);
void bateria_init(void); void bateria_leer(uint32_t *pila, uint32_t *ref, uint32_t *cal); int cargando(void); int carga_lista(void);
void entradas_init(void); int boton_crudo(void); int touch_crudo(void);
#ifdef SIMULACION
int seguir(void);
#else
#define seguir() 1
#endif
volatile uint32_t encendida, anim, max_cuadro_ms, bat_mv, bat_pct;    /* visibles desde GDB */

/* ---------- entradas ---------- */
typedef struct { uint8_t estado, duda; uint32_t t; } entrada_t;
static entrada_t eb, et;
static uint32_t t_toque;
static uint8_t tocando, ev_toque, ev_mantener, ev_boton;
static int leer(entrada_t *e, int crudo, uint32_t t) {
    if (crudo == e->estado) { e->duda = 0; return 0; }
    if (!e->duda) { e->duda = 1; e->t = t; return 0; }
    if (t - e->t < REBOTE_MS) return 0;
    e->duda = 0; e->estado = (uint8_t)crudo;
    return crudo ? 1 : -1;
}
/* Se llama tambien a mitad de cada dibujo, para no perder toques rapidos */
static void sondear(void) {
    uint32_t t = millis();
    if (leer(&eb, boton_crudo(), t) == 1) ev_boton = 1;
    int c = leer(&et, touch_crudo(), t);
    if (c == 1) { tocando = 1; t_toque = t; }
    else if (c == -1) { if (tocando && t - t_toque <= TOQUE_MAX_MS) ev_toque = 1; tocando = 0; }
    else if (tocando && t - t_toque >= MANTENER_MS) { tocando = 0; ev_mantener = 1; }
}

/* ---------- pantalla ---------- */
static void cmd(uint8_t c) { cs(0); dc(0); spi(c); spi_fin(); cs(1); }
static void dato(uint8_t d) { cs(0); dc(1); spi(d); spi_fin(); cs(1); }
static void par(uint8_t c, int a, int b) { cmd(c); cs(0); dc(1); spi(0); spi((uint8_t)a); spi(0); spi((uint8_t)b); spi_fin(); cs(1); }
static void ventana(int x, int y, int w, int h) { par(0x2A, x, x + w - 1); par(0x2B, y, y + h - 1); cmd(0x2C); cs(0); dc(1); }
static void fin(void) { spi_fin(); cs(1); }
static uint16_t inv(uint32_t c) { return (uint16_t)(c << 8 | c >> 8); }
static void rect(int x, int y, int w, int h, uint16_t c) {
    ventana(x, y, w, h); c = inv(c);
    for (int32_t n = (int32_t)w * h; n > 0; n--) spi2(c);
    fin();
}
static void limpiar(void) { rect(0, 0, PX, PH, 0); rect(0, PH, W, H - PH, 0); }
static uint16_t letra(char c) {             /* 3x5, un digito octal por fila */
    static const char L[] = "ABCEFGILMOPRSTUV";
    static const uint16_t G[] = {075755,065656,074447,074647,074644,074557,072227,044447,
                                 057755,075557,075744,075655,074717,072222,055557,055552};
    for (int i = 0; L[i]; i++) if (L[i] == c) return G[i];
    return 0;
}
static void titulo(const char *t) {
    int n = 0; while (t[n]) n++;
    int x = (W - (n * 16 - 4)) / 2;
    limpiar();
    for (; *t; t++, x += 16) {
        uint16_t g = letra(*t);
        for (int i = 0; i < 15; i++) if (g >> (14 - i) & 1) rect(x + (i % 3) * 4, 54 + (i / 3) * 4, 4, 4, 0xFFFF);
    }
}

/* ---------- utilidades ---------- */
static int8_t seno[256];
static uint16_t arco[64];                   /* arcoiris, ya con los bytes en orden de envio */
#ifdef SIMULACION
static uint8_t mem[1280];
#else
extern uint8_t mem[1280];
#endif
/* mem: compartida, fuego 40x32 o cubo 96x96 de 1 bit */
static uint32_t paso, azar_s = 0x1234567;
static uint32_t azar(void) { azar_s ^= azar_s << 13; azar_s ^= azar_s >> 17; azar_s ^= azar_s << 5; return azar_s; }
static uint32_t rgb(uint32_t r, uint32_t g, uint32_t b) { return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; }
static int sn(uint32_t a) { return seno[a & 255]; }
INICIO static void tablas(void) {
    for (int i = 0; i < 128; i++) { int v = i * (128 - i) * 127 / 4096; seno[i] = (int8_t)v; seno[i + 128] = (int8_t)-v; }
    for (int i = 0; i < 64; i++)
        arco[i] = inv(rgb((uint32_t)(128 + sn((uint32_t)i * 4)), (uint32_t)(128 + sn((uint32_t)i * 4 + 85)), (uint32_t)(128 + sn((uint32_t)i * 4 + 170))));
}

/* 1. Plasma */
static void plasma(void) {
    uint32_t t = paso * 3; uint16_t linea[80];
    ventana(0, 0, PX, PH);
    for (uint32_t y = 0; y < 64; y++) {
        uint32_t n = y < PH / 2 ? PX / 2 : W / 2;
        if (y == PH / 2) { fin(); ventana(0, PH, W, H - PH); }
        int a = sn(y * 4 + t) + sn(t * 2 - y * 2);
        for (uint32_t x = 0; x < n; x++)
            linea[x] = arco[(uint32_t)(a + sn(x * 3 + t) + sn((x + y) * 2 - t) + 512) >> 2 & 63];
        for (int r = 0; r < 2; r++) for (uint32_t x = 0; x < n; x++) { spi2(linea[x]); spi2(linea[x]); }
        sondear();
    }
    fin();
}
/* 2. Estrellas */
#define NE 48
static struct { int8_t x, y; uint8_t z, px, py, s; } est[NE];
static void estrella(int i) { est[i].x = (int8_t)azar(); est[i].y = (int8_t)azar(); }
static void estrellas(void) {
    for (int i = 0; i < NE; i++) {
        if (!paso) { estrella(i); est[i].z = (uint8_t)(20 + azar() % 230); est[i].s = 0; }
        if (est[i].s) rect(est[i].px, est[i].py, est[i].s, est[i].s, 0);
        est[i].s = 0;
        if (est[i].z < 10) { estrella(i); est[i].z = 250; }
        est[i].z = (uint8_t)(est[i].z - 4);
        int z = est[i].z, x = W / 2 + est[i].x * 80 / z, y = H / 2 + est[i].y * 80 / z, s = z < 60 ? 3 : z < 130 ? 2 : 1;
        if (x < 0 || y < 0 || x > W - s || y > H - s || (x + s > PX && y < PH)) { est[i].z = 0; continue; }
        uint32_t b = (uint32_t)(255 - z);
        est[i].px = (uint8_t)x; est[i].py = (uint8_t)y; est[i].s = (uint8_t)s;
        rect(x, y, s, s, (uint16_t)rgb(b, b, 255));
        sondear();
    }
}
/* 3. Fuego */
static void fuego(void) {
    if (!paso) for (int i = 0; i < 1280; i++) mem[i] = i >= 1240 ? 63 : 0;
    for (int i = 40; i < 1280; i++) {
        uint32_t r = azar(); int d = i - 40 + (int)(r & 1) - (int)(r >> 1 & 1);
        if (d < 0) d = 0;
        int v = mem[i] - (int)(r >> 2 & 3) - (int)(r >> 4 & 1);
        mem[d] = (uint8_t)(v < 0 ? 0 : v);
    }
    for (int i = 1240; i < 1280; i++) mem[i] = 63;
    ventana(0, 0, PX, PH);
    for (int y = 0; y < 32; y++) {
        int n = y < PH / 4 ? PX / 4 : W / 4;
        if (y == PH / 4) { fin(); ventana(0, PH, W, H - PH); }
        uint16_t l[40];
        for (int x = 0; x < n; x++) {
            uint32_t v = mem[y * 40 + x], r = v * 10, g = v > 20 ? (v - 20) * 6 : 0, b = v > 48 ? (v - 48) * 12 : 0;
            l[x] = inv(rgb(r > 255 ? 255 : r, g > 255 ? 255 : g, b));
        }
        for (int r = 0; r < 4; r++) for (int x = 0; x < n; x++) { spi2(l[x]); spi2(l[x]); spi2(l[x]); spi2(l[x]); }
        sondear();
    }
    fin();
}
/* 4. Cubo 3D */
static void punto(int x, int y) { if ((unsigned)x < 96 && (unsigned)y < 96) mem[y * 12 + (x >> 3)] |= (uint8_t)(0x80 >> (x & 7)); }
static void linea(int x0, int y0, int x1, int y1) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        punto(x0, y0); punto(x0 + 1, y0); punto(x0, y0 + 1);
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static void cubo(void) {
    int px[8], py[8]; uint32_t a = paso * 2, b = paso * 3;
    for (int i = 0; i < 1152; i++) mem[i] = 0;
    for (int i = 0; i < 8; i++) {
        int x = i & 1 ? 26 : -26, y = i & 2 ? 26 : -26, z = i & 4 ? 26 : -26;
        int x2 = (x * sn(a + 64) - z * sn(a)) / 127, z2 = (x * sn(a) + z * sn(a + 64)) / 127;
        int y2 = (y * sn(b + 64) - z2 * sn(b)) / 127, z3 = (y * sn(b) + z2 * sn(b + 64)) / 127;
        px[i] = 47 + x2 * 150 / (170 + z3); py[i] = 47 + y2 * 150 / (170 + z3);
    }
    for (int i = 0; i < 8; i++) for (int k = 1; k < 8; k <<= 1) if (!(i & k)) linea(px[i], py[i], px[i | k], py[i | k]);
    ventana(32, 16, 96, 96);
    for (int y = 0; y < 96; y++) {
        uint16_t c = arco[(uint32_t)(y / 2 + (int)paso) & 63];
        for (int x = 0; x < 96; x++) spi2(mem[y * 12 + (x >> 3)] & (0x80 >> (x & 7)) ? c : 0);
        if (!(y & 7)) sondear();
    }
    fin();
}
static const uint16_t N[10] = {075557,026227,071747,071717,055711,074717,074757,071111,075757,075717};
/* 5. Lluvia de numeros */
static int8_t gota[20]; static uint8_t semilla[20];
static void celda(int c, int f, uint32_t color) {
    if (f < 0 || f >= 10 || (!f && c >= PX / 8)) return;
    uint16_t g = N[(uint32_t)(c * 7 + f * 13 + semilla[c]) % 10], k = inv(color);
    ventana(c * 8, f * 12 + 4, 8, 12);
    for (int y = 0; y < 12; y++) for (int x = 0; x < 8; x++)
        spi2(x < 6 && y < 10 && (g >> (14 - (y / 2 * 3 + x / 2)) & 1) ? k : 0);
    fin();
}
static void lluvia(void) {
    if (!paso) for (int c = 0; c < 20; c++) { gota[c] = (int8_t)-(int)(azar() % 16); semilla[c] = (uint8_t)azar(); }
    if (paso & 1) return;
    for (int c = 0; c < 20; c++) {
        int f = ++gota[c];
        celda(c, f, 0xFFFF); celda(c, f - 1, 0x07E0); celda(c, f - 3, 0x0480); celda(c, f - 5, 0x0200); celda(c, f - 7, 0);
        if (f > 17) { gota[c] = (int8_t)-(int)(azar() % 8); semilla[c] = (uint8_t)azar(); }
        sondear();
    }
}
#define ANIMS 5
static const struct { const char *n; void (*f)(void); } A[ANIMS] = {
    {"PLASMA", plasma}, {"ESTRELLAS", estrellas}, {"FUEGO", fuego}, {"CUBO", cubo}, {"LLUVIA", lluvia},
};
/* ---------- bateria ---------- */
static uint32_t porcentaje(uint32_t mv, int carga) {
    if (!carga && mv < 3250) return 0;
    const uint8_t *c = carga ? curva_carga : curva_descarga;
    uint32_t v = carga ? CARGA_100 : DESCARGA_100, i = 0;
    while (i < 99 && v >= mv) v -= c[i++];
    return (carga ? 99 : 100) - i;
}
static uint8_t bat_estado;                  /* 0 pila, 1 cargando, 2 carga completa */
/* Pila de 34x14 con el numero adentro: siempre blanco, sobre un relleno oscuro para que se lea a cualquier nivel */
static void bateria_dibujar(void) {
    static const uint8_t rayo[12] = {0x0C,0x18,0x38,0x70,0x7E,0x7E,0x0E,0x1C,0x18,0x30,0x20,0};
    uint32_t p = bat_pct; uint16_t c = bat_estado ? 0x07E0 : p <= 15 ? 0xF800 : p <= 30 ? 0xFFE0 : 0xFFFF;
    uint16_t f = bat_estado ? 0x0480 : p <= 15 ? 0xA000 : p <= 30 ? 0x8380 : 0x632C;     /* relleno */
    uint8_t d[3] = {(uint8_t)(p / 100), (uint8_t)(p / 10 % 10), (uint8_t)(p % 10)};
    int n = p >= 100 ? 3 : p >= 10 ? 2 : 1, x0 = 28 - 4 * n, lleno = 11 + (int)(p * 32 + 99) / 100;
    ventana(PX, 0, W - PX, PH);
    for (int y = 0; y < PH; y++) for (int x = 0; x < W - PX; x++) {
        uint16_t k = 0;
        if (x < 8) {
            if (bat_estado == 1 && y >= 2 && y < 14 && (rayo[y - 2] >> (7 - x) & 1)) k = c;
        } else if (x >= 10 && x < 44 && y >= 1 && y < 15) {
            int bx = x == 10 || x == 43, by = y == 1 || y == 14, q = x - x0, yy = y - 3;
            if (bx || by) k = bx && by ? 0 : c;
            else {
                k = x < lleno ? f : 0;
                if (yy >= 0 && yy < 10 && q >= 0 && q < 8 * n && (q & 7) < 6 &&
                    (N[d[3 - n + (q >> 3)]] >> (14 - (yy / 2 * 3 + (q & 7) / 2)) & 1)) k = 0xFFFF;
            }
        } else if (x >= 44 && x < 46 && y >= 5 && y < 11) k = c;
        spi2(inv(k));
    }
    fin();
}
/* Mismo calculo que el firmware original: 16 lecturas promediadas, referencia interna y 35 mV menos.
 * Al encender muestra el valor medido; despues avanza de 1 en 1: baja con pila y sube cargando,
 * solo si 3 lecturas seguidas lo confirman, para que el ruido no lo haga ir y venir. */
static void bateria_actualizar(int forzar) {
    static uint8_t veces;
    uint32_t a, ref, cal; uint8_t e = carga_lista() ? 2 : cargando() ? 1 : 0;
    bateria_leer(&a, &ref, &cal);
    if (cal < 1000 || cal > 2000) cal = 1514;       /* sin calibracion de fabrica: 1.22 V tipicos */
    if (!ref) return;
    uint32_t mv = 3300 * cal / 4095 * a / ref * 2;
    bat_mv = mv = mv > 35 ? mv - 35 : 0;
    uint32_t p = e == 2 ? 100 : porcentaje(mv, e), n = bat_pct;
    if (forzar || e == 2) { n = p; veces = 0; }
    else if (e ? p > n : p < n) { if (++veces >= 3) { veces = 0; if (e) n++; else n--; } }
    else veces = 0;
    if (forzar || n != bat_pct || e != bat_estado) { bat_pct = n; bat_estado = e; bateria_dibujar(); }
}
static uint32_t t_bat;
static uint32_t t_titulo; static uint8_t en_titulo;
static void presentar(void) { titulo(A[anim].n); t_titulo = millis(); en_titulo = 1; }
static void encender(void) { cmd(0x11); ms(120); presentar(); bateria_actualizar(1); t_bat = millis(); cmd(0x29); ms(10); luz(1); encendida = 1; }
static void apagar(void) { luz(0); cmd(0x28); ms(10); cmd(0x10); ms(120); encendida = 0; }

INICIO static void arranque(void) {
    placa_init(); entradas_init(); bateria_init(); tablas();
    cs(1); rst(1); ms(5); rst(0); ms(10); rst(1); ms(35);
    cmd(0x11); ms(120);
    for (unsigned i = 0; i < sizeof lcd_init / sizeof lcd_init[0]; i++) {
        cmd((uint8_t)lcd_init[i][0]);
        if (lcd_init[i][1] >= 0) dato((uint8_t)lcd_init[i][1]);
        if (lcd_init[i][2]) ms((uint32_t)lcd_init[i][2] * 5);
    }
    cmd(0x36); dato(ORIENTACION);
    spi_rapido();
}
void prueba(void) {
    arranque();
    encender();
    while (seguir()) {
        uint32_t t0 = millis();
        sondear();
        if (ev_mantener || ev_boton) { if (encendida) apagar(); else encender(); ev_toque = 0; }
        else if (ev_toque && encendida) { anim = anim + 1 < ANIMS ? anim + 1 : 0; presentar(); }
        ev_mantener = ev_boton = ev_toque = 0;
        if (encendida) {
            if (millis() - t_bat >= BAT_MS) { t_bat = millis(); bateria_actualizar(0); }
            if (en_titulo) { if (millis() - t_titulo >= TITULO_MS) { en_titulo = 0; paso = 0; limpiar(); } }
            else {
                uint32_t t = millis(); A[anim].f(); paso++;
                t = millis() - t; if (t > max_cuadro_ms) max_cuadro_ms = t;
            }
        }
        while (millis() - t0 < CUADRO_MS) sondear();
    }
}
