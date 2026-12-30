/* Prueba 3 en RAM: touch corto = cambiar de modo; touch mantenido 2 s = encender/apagar.
 * El boton fisico tambien enciende/apaga. No toca la flash. */
#include <stdint.h>
#include "lcd_init.h"
#define W 160
#define H 128
#define ORIENTACION 0xE8        /* "2" de la prueba anterior; 0x28 = "1" */
#define PASO_MS 5
#define TOQUE_MAX_MS 700        /* hasta aqui cuenta como toque corto */
#define MANTENER_MS 2000        /* tiempo para encender o apagar */
#define ESTABLE 5               /* lecturas iguales seguidas: 25 ms contra rebotes */
void cs(int v); void dc(int v); void rst(int v); void luz(int on);
void spi(uint8_t b); void spi2(uint16_t v); void spi_fin(void); void spi_rapido(void);
void ms(uint32_t n); void placa_init(void);
void entradas_init(void); int boton_crudo(void); int touch_crudo(void);
#ifdef SIMULACION
int seguir(void);
#else
#define seguir() 1
#endif
/* Visibles desde GDB */
volatile uint32_t encendida, modo, cuenta_boton, cuenta_touch, cuenta_mantener;

static void cmd(uint8_t c) { cs(0); dc(0); spi(c); spi_fin(); cs(1); }
static void dato(uint8_t d) { cs(0); dc(1); spi(d); spi_fin(); cs(1); }
static void par(uint8_t c, int a, int b) { cmd(c); dato(0); dato((uint8_t)a); dato(0); dato((uint8_t)b); }
static void rect(int x, int y, int w, int h, uint16_t c) {
    par(0x2A, x, x + w - 1); par(0x2B, y, y + h - 1); cmd(0x2C); cs(0); dc(1);
    c = (uint16_t)(c << 8 | c >> 8);
    for (int32_t n = (int32_t)w * h; n > 0; n--) spi2(c);
    spi_fin(); cs(1);
}
/* Letras de 3x5: un digito octal por fila */
static uint16_t letra(char c) {
    switch (c) {
    case 'A': return 075755; case 'B': return 065656; case 'D': return 065556; case 'E': return 074647;
    case 'F': return 074644; case 'G': return 074557; case 'I': return 072227; case 'L': return 044447;
    case 'O': return 075557; case 'R': return 075655; case 'T': return 072222; case 'V': return 055552;
    }
    return 0;
}
static void texto(const char *t, int x, int y, int e, uint16_t c) {
    for (; *t; t++, x += 4 * e) {
        uint16_t g = letra(*t);
        for (int i = 0; i < 15; i++) if (g >> (14 - i) & 1) rect(x + (i % 3) * e, y + (i / 3) * e, e, e, c);
    }
}
#define MODOS 3
static const struct { const char *nombre; int x; uint16_t fondo; } modos[MODOS] = {
    {"FOTO", 35, 0x0010}, {"VIDEO", 23, 0x8000}, {"GALERIA", 12, 0x0320},
};
static void indicador(int i, int activo) { rect(i ? 130 : 14, 8, 16, 10, activo ? 0xFFE0 : 0x4208); }
static void dibujar(void) {
    rect(0, 0, W, H, modos[modo].fondo);
    texto(modos[modo].nombre, modos[modo].x, 50, modo == 2 ? 5 : 6, 0xFFFF);
    texto("B", 4, 8, 2, 0xFFFF); texto("T", 120, 8, 2, 0xFFFF);
    indicador(0, 0); indicador(1, 0);
    for (int i = 0; i < MODOS; i++) rect(56 + i * 18, 108, 12, 8, i == (int)modo ? 0xFFFF : 0x4208);
}
static void encender(void) { cmd(0x11); ms(120); dibujar(); cmd(0x29); ms(10); luz(1); encendida = 1; }
static void apagar(void) { luz(0); cmd(0x28); ms(10); cmd(0x10); ms(120); encendida = 0; }

typedef struct { uint8_t estado, n; } antirrebote;
/* Devuelve 1 al presionar, -1 al soltar, 0 sin cambio */
static int leer(antirrebote *a, int crudo) {
    if (crudo == a->estado) { a->n = 0; return 0; }
    if (++a->n < ESTABLE) return 0;
    a->n = 0; a->estado = (uint8_t)crudo;
    return crudo ? 1 : -1;
}
void prueba(void) {
    antirrebote b = {0, 0}, t = {0, 0};
    uint32_t tocando = 0;               /* ms que lleva el dedo; 0 = sin toque o ya atendido */
    placa_init(); entradas_init();
    cs(1); rst(1); ms(5); rst(0); ms(10); rst(1); ms(35);
    cmd(0x11); ms(120);
    for (unsigned i = 0; i < sizeof lcd_init / sizeof lcd_init[0]; i++) {
        cmd((uint8_t)lcd_init[i][0]);
        if (lcd_init[i][1] >= 0) dato((uint8_t)lcd_init[i][1]);
        if (lcd_init[i][2]) ms((uint32_t)lcd_init[i][2] * 5);
    }
    cmd(0x36); dato(ORIENTACION);
    spi_rapido();
    encender();
    while (seguir()) {
        ms(PASO_MS);
        int eb = leer(&b, boton_crudo()), et = leer(&t, touch_crudo());
        if (eb == 1) { cuenta_boton++; if (encendida) apagar(); else encender(); }
        if (et == 1) tocando = PASO_MS;
        else if (et == -1) {
            if (tocando && tocando <= TOQUE_MAX_MS && encendida) {
                cuenta_touch++; modo = modo + 1 < MODOS ? modo + 1 : 0; dibujar();
            }
            tocando = 0;
        } else if (tocando && (tocando += PASO_MS) >= MANTENER_MS) {
            tocando = 0;                /* una sola accion por toque, aunque siga el dedo */
            cuenta_mantener++;
            if (encendida) apagar(); else { encender(); indicador(1, 1); }
        }
        if (encendida) {
            if (eb) indicador(0, b.estado);
            if (et) indicador(1, t.estado);
        }
    }
}
