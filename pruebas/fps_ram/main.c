/* Prueba 2 en RAM: orientacion horizontal 160x128 y FPS reales enviando cuadros de 160x120. No toca la flash. */
#include <stdint.h>
#include "lcd_init.h"
#define W 160
#define H 128
void cs(int v); void dc(int v); void rst(int v); void luz(int on);
void spi(uint8_t b); void spi2(uint16_t v); void spi_fin(void); void spi_rapido(void);
void ms(uint32_t n); void placa_init(void);
void crono_inicia(void); uint32_t crono_lee(void); uint32_t reloj_hz(void);
volatile uint32_t estado, fps;

static void cmd(uint8_t c) { cs(0); dc(0); spi(c); spi_fin(); cs(1); }
static void dato(uint8_t d) { cs(0); dc(1); spi(d); spi_fin(); cs(1); }
static uint16_t inv(uint16_t c) { return (uint16_t)(c << 8 | c >> 8); }
static void par(uint8_t c, int a, int b) { cmd(c); dato(0); dato((uint8_t)a); dato(0); dato((uint8_t)b); }
static void ventana(int x, int y, int w, int h) { par(0x2A, x, x + w - 1); par(0x2B, y, y + h - 1); cmd(0x2C); cs(0); dc(1); }
static void fin(void) { spi_fin(); cs(1); }
static void rect(int x, int y, int w, int h, uint16_t c) {
    ventana(x, y, w, h); c = inv(c);
    for (int32_t n = (int32_t)w * h; n > 0; n--) spi2(c);
    fin();
}
static const uint16_t font[10] = {0x7B6F,0x2C97,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF};
static void digito(int x, int y, unsigned d, int e, uint16_t c) {
    for (int i = 0; i < 15; i++) if (font[d] >> (14 - i) & 1) rect(x + (i % 3) * e, y + (i / 3) * e, e, e, c);
}
static void guia(int n) {                         /* marco exacto + numero de orientacion */
    rect(0, 0, W, H, 0x0000);
    rect(0, 0, W, 1, 0xFFFF); rect(0, H - 1, W, 1, 0xF81F);
    rect(0, 0, 1, H, 0xFFFF); rect(W - 1, 0, 1, H, 0xF81F);
    digito(20, 24, (unsigned)n, 16, 0xFFE0);
    rect(90, 24, 40, 26, 0xF800); rect(90, 51, 40, 26, 0x07E0); rect(90, 78, 40, 26, 0x001F);
}
static uint32_t cuadro(int t) {                   /* un cuadro de 160x120, como los de la camara */
    static const uint16_t col[8] = {0xFFFF,0xFFE0,0x07FF,0x07E0,0xF81F,0xF800,0x001F,0x0000};
    crono_inicia();
    ventana(0, 4, W, 120);
    for (int y = 0; y < 120; y++)
        for (int b = 0; b < 8; b++) {
            uint16_t c = inv(col[(b + t) & 7]);
            for (int k = 0; k < 20; k++) spi2(c);
        }
    fin();
    return crono_lee();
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
    spi_rapido();
    for (int v = 0; v < 2; v++) {
        cmd(0x36); dato(0x28); guia(1); luz(1); ms(4000);
        cmd(0x36); dato(0xE8); guia(2); ms(4000);
    }
    rect(0, 0, W, H, 0);
    uint32_t t = 1;
    for (int i = 0; i < 60; i++) { t = cuadro(i >> 3); }
    fps = reloj_hz() / t;
    rect(0, 0, W, H, 0);
    uint32_t n = fps > 999 ? 999 : fps;
    digito(30, 40, n / 100, 10, 0x07E0); digito(70, 40, n / 10 % 10, 10, 0x07E0); digito(110, 40, n % 10, 10, 0x07E0);
    estado = 3;
}
