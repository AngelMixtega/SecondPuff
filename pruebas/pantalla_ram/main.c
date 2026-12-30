/* Prueba de pantalla FT03 que corre SOLO en RAM: no toca la flash del Chipsea.
 * Pines verificados en el firmware original: CS=PA4 CLK=PA5 DC=PA6 DI=PA7 RST=PB1, backlight=PA12 (activo en bajo). */
#include <stdint.h>
#include "lcd_init.h"
#define ANCHO 240
#define ALTO  320
void cs(int v); void dc(int v); void rst(int v); void luz(int on);
void spi(uint8_t b); void spi_fin(void); void ms(uint32_t n); void placa_init(void);
volatile uint32_t estado;            /* se puede leer con GDB para saber hasta donde llego */

static void cmd(uint8_t c) { cs(0); dc(0); spi(c); spi_fin(); cs(1); }
static void dato(uint8_t d) { cs(0); dc(1); spi(d); spi_fin(); cs(1); }
static void ventana(int x, int y, int w, int h) {
    int v[4] = {x, x + w - 1, y, y + h - 1};
    for (int i = 0; i < 2; i++) {
        cmd(i ? 0x2B : 0x2A);
        cs(0); dc(1);
        for (int k = 0; k < 2; k++) { spi((uint8_t)(v[i * 2 + k] >> 8)); spi((uint8_t)v[i * 2 + k]); }
        spi_fin(); cs(1);
    }
    cmd(0x2C);
}
static void rect(int x, int y, int w, int h, uint16_t c) {
    ventana(x, y, w, h);
    cs(0); dc(1);
    for (int32_t n = (int32_t)w * h; n > 0; n--) { spi((uint8_t)(c >> 8)); spi((uint8_t)c); }
    spi_fin(); cs(1);
}
static const uint16_t font[10] = {0x7B6F,0x2C97,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF};
static void digito(int x, int y, int d, uint16_t c) {
    for (int i = 0; i < 15; i++) if (font[d] >> (14 - i) & 1) rect(x + (i % 3) * 3, y + (i / 3) * 3, 3, 3, c);
}
static void numero(int x, int y, int n, uint16_t c) {
    int d[3] = {0, 0, 0};
    while (n >= 100) { n -= 100; d[0]++; }
    while (n >= 10) { n -= 10; d[1]++; }
    d[2] = n;
    for (int i = 0; i < 3; i++) digito(x + i * 11, y, d[i], c);
}
void prueba(void) {
    estado = 1; placa_init();
    cs(1); rst(1); ms(5); rst(0); ms(10); rst(1); ms(35);
    cmd(0x11); ms(35);
    for (unsigned i = 0; i < sizeof lcd_init / sizeof lcd_init[0]; i++) {
        cmd((uint8_t)lcd_init[i][0]);
        if (lcd_init[i][1] >= 0) dato((uint8_t)lcd_init[i][1]);
        if (lcd_init[i][2]) ms((uint32_t)lcd_init[i][2] * 5);
    }
    estado = 2;
    rect(0, 0, ANCHO, ALTO, 0xF800); luz(1); ms(1500);     /* rojo  */
    rect(0, 0, ANCHO, ALTO, 0x07E0); ms(1500);             /* verde */
    rect(0, 0, ANCHO, ALTO, 0x001F); ms(1500);             /* azul  */
    /* Regla: la ultima cifra visible en cada borde dice la resolucion real */
    rect(0, 0, ANCHO, ALTO, 0x0000);
    for (int y = 0; y < ALTO; y += 20) { rect(0, y, 14, 2, 0xFFFF); numero(18, y, y, 0xFFE0); }
    for (int x = 60; x < ANCHO; x += 40) { rect(x, 0, 2, 14, 0xFFFF); if (x < 200) numero(x + 4, 2, x, 0x07FF); else numero(x - 35, 20, x, 0x07FF); }
    rect(100, 100, 40, 40, 0xF800); rect(140, 100, 40, 40, 0x07E0); rect(180, 100, 40, 40, 0x001F);
    rect(0, 0, ANCHO, 1, 0xFFFF); rect(0, ALTO - 1, ANCHO, 1, 0xF81F);
    rect(0, 0, 1, ALTO, 0xFFFF); rect(ANCHO - 1, 0, 1, ALTO, 0xF81F);
    estado = 3;
}
