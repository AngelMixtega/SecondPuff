/* Base comun: toque, pantalla linea por linea, texto, pila y encendido. Corre solo en RAM, no toca la flash.
 * El programa define mem_t (con linea[W]), iniciar(), avanzar(dt) y pintar(y). */
#include <stdint.h>
#include "curva_bateria.h"
#ifdef SIMULACION
#define INICIO
#define INICIO_DATOS
#define PREPARA
#define PREPARA_DATOS
int seguir(void);
#else
/* Lo que solo se usa al arrancar comparte RAM con mem y la pila de ejecucion */
#define INICIO __attribute__((section(".inicio"), noinline))
#define INICIO_DATOS __attribute__((section(".inicio_datos")))
/* iniciar() y sus datos quedan justo debajo de linea[]: pueden escribir el resto de mem, pero no linea[] */
#ifdef ARRANQUE_SOLAPADO                         /* si el arranque se encima con .bss (SOLAPA), iniciar() no puede vivir ahi */
#define PREPARA
#else
#define PREPARA __attribute__((section(".prepara"), noinline))
#endif
#define PREPARA_DATOS __attribute__((section(".prepara_datos")))
#define seguir() 1
#endif
#include "lcd_init.h"
#define W 160
#define H 128
#define ORIENTACION 0xE8        /* 0x28 = girada media vuelta */
#define TOQUE_MAX_MS 600        /* hasta aqui es toque corto; entre esto y MANTENER_MS es "aceptar" */
#define MANTENER_MS 2000        /* encender / apagar */
#define REBOTE_MS 25
#define BAT_MS 2000
void cs(int v); void dc(int v); void rst(int v); void luz(int on);
void spi(uint8_t b); void spi2(uint16_t v); void spi_fin(void); void spi_rapido(void);
void ms(uint32_t n); uint32_t millis(void); void placa_init(void);
void bateria_init(void); void bateria_leer(uint32_t *pila, uint32_t *ref, uint32_t *cal); int cargando(void); int carga_lista(void);
void entradas_init(void); int boton_crudo(void); int touch_crudo(void);
#ifdef SIMULACION
static mem_t mem;
#else
extern mem_t mem;
_Static_assert(sizeof(mem_t) <= MEM_BYTES, "mem_t no cabe");
#endif
#ifdef CON_DMA                          /* dos lineas: se calcula una mientras el chip envia la otra */
void dma_init(void); int dma_enviar(const uint16_t *p, uint32_t n);
static uint16_t *linea = mem.linea; static uint8_t sin_dma;
#else
#define linea mem.linea
#endif
PREPARA static void iniciar(void); static void avanzar(uint32_t dt); static void pintar(int y);

/* ---------- entradas ---------- */
typedef struct { uint8_t estado, duda; uint32_t t; } entrada_t;
/* todo junto en una estructura: el codigo queda mas compacto. Visible desde GDB como g */
static struct {
    uint8_t tocando, ev_baja, ev_toque, ev_medio, ev_mantener, ev_boton, encendida, bat_estado, veces;
    entrada_t eb, et; uint32_t t_toque, max_cuadro_ms, bat_mv, bat_pct, t_bat, t_ant;
} g __attribute__((used));
#define tocando g.tocando
#define ev_baja g.ev_baja
#define ev_toque g.ev_toque
#define ev_medio g.ev_medio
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
    if (leer(&g.eb, boton_crudo(), t) == 1) g.ev_boton = 1;
    int c = leer(&g.et, touch_crudo(), t);
    if (c == 1) { tocando = ev_baja = 1; g.t_toque = t; }
    else if (c == -1) { if (tocando) { if (t - g.t_toque <= TOQUE_MAX_MS) ev_toque = 1; else ev_medio = 1; } tocando = 0; }
    else if (tocando && t - g.t_toque >= MANTENER_MS) { tocando = 0; g.ev_mantener = 1; }
}

/* ---------- pantalla ---------- */
static void cmd(uint8_t c) { cs(0); dc(0); spi(c); spi_fin(); cs(1); }
static void dato(uint8_t d) { cs(0); dc(1); spi(d); spi_fin(); cs(1); }
static void par(uint8_t c, int a, int b) { cmd(c); cs(0); dc(1); spi(0); spi((uint8_t)a); spi(0); spi((uint8_t)b); spi_fin(); cs(1); }
static void ventana(int x, int y, int w, int h) { par(0x2A, x, x + w - 1); par(0x2B, y, y + h - 1); cmd(0x2C); cs(0); dc(1); }
static void fin(void) { spi_fin(); cs(1); }
#ifndef ARRANQUE_SOLAPADO
static int8_t seno[128];             /* media onda; la otra mitad es igual con signo contrario */
static int sn(uint32_t a) { int v = seno[a & 127]; return a & 128 ? -v : v; }
#endif
static uint32_t azar_s = 0x1234567;
static uint32_t azar(void) { azar_s ^= azar_s << 13; azar_s ^= azar_s >> 17; azar_s ^= azar_s << 5; return azar_s; }
#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
/* Letras y numeros de 3x5, un digito octal por fila */
static const uint16_t ABC[] = {
    075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
#ifndef SOLO_NUMEROS
    025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,055655,044447,
    057755,065555,025552,065644,025563,065655,034216,072222,055557,055552,055775,055255,055222,071247,
#endif
};
#ifdef SOLO_NUMEROS
#define glifo(c) ABC[(c) - '0']
#else
static uint32_t glifo(char c) { return c == ' ' ? 0 : c == '!' ? 022202 : ABC[c <= '9' ? c - '0' : c - 'A' + 10]; }
#endif
static void __attribute__((unused)) texto(int y, int x, int ty, const char *s, uint16_t c, int e) {
    if (y < ty || y >= ty + 5 * e) return;
    int f = 12 - (y - ty) / e * 3;
    for (; *s; s++, x += 4 * e) {
        uint32_t b = glifo(*s) >> f;
        for (int i = 0; i < 3 * e; i++) if (b >> (2 - i / e) & 1) linea[x + i] = c;
    }
}

/* ---------- pila ---------- */
static uint32_t porcentaje(uint32_t mv, int carga) {
    if (!carga && mv < 3250) return 0;
    const uint8_t *c = carga ? curva_carga : curva_descarga;
    uint32_t v = carga ? CARGA_100 : DESCARGA_100, i = 0;
    while (i < 99 && v >= mv) v -= c[i++];
    return (carga ? 99 : 100) - i;
}
/* bat_estado: 0 pila, 1 cargando, 2 carga completa */
/* Pila de 34x14 con el numero adentro, encima de lo que haya en la linea */
static void bateria_linea(int y) {
    static const uint8_t rayo[12] = {0x0C,0x18,0x38,0x70,0x7E,0x7E,0x0E,0x1C,0x18,0x30,0x20,0};
    uint32_t p = g.bat_pct; uint16_t c = g.bat_estado ? 0x07E0 : p <= 15 ? 0xF800 : p <= 30 ? 0xFFE0 : 0xFFFF;
    uint16_t f = g.bat_estado ? 0x0480 : p <= 15 ? 0xA000 : p <= 30 ? 0x8380 : 0x632C, *l = linea + W - 48;
    char d[4]; int n = 0;
    if (y < 1 || y > 14) return;
    if (p >= 100) d[n++] = '1';
    if (p >= 10) d[n++] = (char)('0' + p / 10 % 10);
    d[n++] = (char)('0' + p % 10); d[n] = 0;
    if (g.bat_estado == 1 && y >= 2 && y < 14) for (int x = 0; x < 8; x++) if (rayo[y - 2] >> (7 - x) & 1) l[x] = c;
    int by = y == 1 || y == 14, lleno = 11 + (int)(p * 32 + 99) / 100;
    for (int x = 10 + by; x < 44 - by; x++) l[x] = by || x == 10 || x == 43 ? c : x < lleno ? f : 0;
    if (y >= 5 && y < 11) l[44] = l[45] = c;
    texto(y, W - 48 + 28 - 4 * n, 3, d, 0xFFFF, 2);
}
/* Mismo calculo que el firmware original: 16 lecturas promediadas, referencia interna y 35 mV menos.
 * Al encender muestra el valor medido; despues avanza de 1 en 1: baja con pila y sube cargando,
 * solo si 3 lecturas seguidas lo confirman, para que el ruido no lo haga ir y venir. */
static void bateria_actualizar(int forzar) {
    uint32_t a, ref, cal; uint8_t e = carga_lista() ? 2 : cargando() ? 1 : 0;
    bateria_leer(&a, &ref, &cal);
    if (cal < 1000 || cal > 2000) cal = 1514;       /* sin calibracion de fabrica: 1.22 V tipicos */
    if (!ref) return;
    uint32_t mv = 3300 * cal / 4095 * a / ref * 2;
    g.bat_mv = mv = mv > 35 ? mv - 35 : 0;
    uint32_t p = e == 2 ? 100 : porcentaje(mv, e), n = g.bat_pct;
    if (forzar || e == 2) { n = p; g.veces = 0; }
    else if (e ? p > n : p < n) { if (++g.veces >= 3) { g.veces = 0; if (e) n++; else n--; } }
    else g.veces = 0;
    if (forzar || n != g.bat_pct || e != g.bat_estado) { g.bat_pct = n; g.bat_estado = e; }
}

/* ---------- principal ---------- */
static void cuadro(void) {
    ventana(0, 0, W, H);
    for (int y = 0; y < H; y++) {
        pintar(y); bateria_linea(y);
#ifdef CON_DMA
        for (uint32_t *p = (uint32_t *)(void *)linea, *f = p + W / 2; p < f; p++) *p = __builtin_bswap16((uint16_t)*p) | (uint32_t)__builtin_bswap16((uint16_t)(*p >> 16)) << 16;
        /* si el DMA no respondiera, sigue enviando el procesador, mas lento */
        if (!sin_dma && dma_enviar(linea, W)) linea = linea == mem.linea ? mem.linea + W : mem.linea;
        else { sin_dma = 1; for (int x = 0; x < W; x++) spi2(linea[x]); }
#else
        for (int x = 0; x < W; x++) { uint32_t c = linea[x]; spi2((uint16_t)(c << 8 | c >> 8)); }
#endif
        if (!(y & 7)) sondear();
    }
#ifdef CON_DMA
    if (!sin_dma) dma_enviar(0, 0);
#endif
    fin();
}
static void encender(void) {
    cmd(0x11); ms(120); bateria_actualizar(1); g.t_bat = g.t_ant = millis();
    avanzar(0); cuadro(); cmd(0x29); ms(10); luz(1); g.encendida = 1;
}
static void apagar(void) { luz(0); cmd(0x28); ms(10); cmd(0x10); ms(120); g.encendida = 0; }
INICIO void arranque(void) {
    placa_init(); entradas_init(); bateria_init();
    cs(1); rst(1); ms(5); rst(0); ms(10); rst(1); ms(35);
    cmd(0x11); ms(120);
    for (unsigned i = 0; i < sizeof lcd_init / sizeof lcd_init[0]; i++) {
        cmd(lcd_init[i][0]);
        if (lcd_init[i][2] < 128) dato(lcd_init[i][1]);
        if (lcd_init[i][2] & 127) ms((lcd_init[i][2] & 127) * 5u);
    }
    cmd(0x36); dato(ORIENTACION);
    spi_rapido();
#ifdef CON_DMA
    dma_init();
#endif
}
void prueba(void) {
#ifdef SIMULACION
    arranque();
#endif
#ifndef ARRANQUE_SOLAPADO
    for (int i = 0; i < 128; i++) seno[i] = (int8_t)(i * (128 - i) * 127 / 4096);
#endif
    iniciar();
    encender();
    while (seguir()) {
        uint32_t t0 = millis();
        sondear();
        if (g.ev_mantener || g.ev_boton) {
            if (g.encendida) apagar(); else encender();
            g.ev_mantener = g.ev_boton = ev_baja = ev_toque = ev_medio = 0;
        }
        if (!g.encendida) { ev_baja = ev_toque = ev_medio = 0; ms(5); continue; }
        if (t0 - g.t_bat >= BAT_MS) { g.t_bat = t0; bateria_actualizar(0); }
        uint32_t t = millis(), dt = t - g.t_ant; g.t_ant = t;
        avanzar(dt > 100 ? 100 : dt);
        cuadro();
        t = millis() - t; if (t > g.max_cuadro_ms) g.max_cuadro_ms = t;
        while (millis() - t0 < CUADRO_MS) sondear();
    }
}
