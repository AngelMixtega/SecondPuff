#include <stdint.h>
#define R(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R8(a) (*(volatile uint8_t *)(a))
#define RCC 0x40021000u
#define GA 0x48000000u
#define GB 0x48000400u
#define SPI1 0x40013000u
extern uint32_t _sbss, _ebss;
void prueba(void);
static uint32_t ciclos_ms = 8000;
static void pin(uint32_t g, int p, int on) { R(g + 0x18) = 1u << (on ? p : p + 16); }
void cs(int v) { pin(GA, 4, v); }
void dc(int v) { pin(GA, 6, v); }
void rst(int v) { pin(GB, 1, v); }
void luz(int on) { pin(GA, 12, !on); }
void spi(uint8_t b) { while (!(R(SPI1 + 8) & 2)) {} R8(SPI1 + 0xC) = b; }
void spi_fin(void) { while (!(R(SPI1 + 8) & 2)) {} while (R(SPI1 + 8) & 0x80) {} }
/* Reloj libre con SysTick: se puede consultar mientras se dibuja (minimo una vez cada 300 ms) */
static uint32_t reloj_ms, resto, ultimo;
uint32_t millis(void) {
    uint32_t v = R(0xE000E018);
    resto += (ultimo - v) & 0xFFFFFF; ultimo = v;
    while (resto >= ciclos_ms) { resto -= ciclos_ms; reloj_ms++; }
    return reloj_ms;
}
void ms(uint32_t n) { uint32_t t = millis(); while (millis() - t <= n) {} }
static void salida(uint32_t g, int p) { R(g) = (R(g) & ~(3u << (p * 2))) | (1u << (p * 2)); }
void placa_init(void) {
    /* 48 MHz con HSI/2 x12; si el PLL no arranca se queda en 8 MHz y todo sigue, mas lento */
    R(0x40022000) = 0x11;
    R(RCC + 4) = 10u << 18;
    R(RCC) |= 1u << 24;
    for (int i = 0; i < 100000 && !(R(RCC) & (1u << 25)); i++) {}
    if (R(RCC) & (1u << 25)) {
        R(RCC + 4) |= 2;
        for (int i = 0; i < 100000 && (R(RCC + 4) & 0xC) != 8; i++) {}
        if ((R(RCC + 4) & 0xC) == 8) ciclos_ms = 48000;
    }
    R(0xE000E014) = 0xFFFFFF; R(0xE000E018) = 0; R(0xE000E010) = 5;
    R(RCC + 0x14) |= (1u << 17) | (1u << 18);
    R(RCC + 0x18) |= 1u << 12;
    /* Calentadores apagados siempre: PA2, PA8, PB8 en bajo */
    pin(GA, 2, 0); pin(GA, 8, 0); pin(GB, 8, 0);
    salida(GA, 2); salida(GA, 8); salida(GB, 8);
    luz(0); cs(1); dc(1); rst(1);
    salida(GA, 12); salida(GA, 4); salida(GA, 6); salida(GB, 1);
    R(GA + 8) |= (3u << 8) | (3u << 10) | (3u << 12) | (3u << 14);
    R(GA + 0x20) &= ~((0xFu << 20) | (0xFu << 28));
    R(GA) = (R(GA) & ~((3u << 10) | (3u << 14))) | (2u << 10) | (2u << 14);
    /* Maestro, modo 3 como el firmware original, 48/4 = 12 MHz para la primera prueba */
    R16(SPI1 + 4) = (7u << 8) | (1u << 12);
    R16(SPI1) = 0x0300 | (1u << 3) | 7u;
    R16(SPI1) |= 1u << 6;
}
__attribute__((section(".entrada"), noreturn, used)) void entrada(void) {
    for (uint32_t *p = &_sbss; p < &_ebss; p++) *p = 0;
    prueba();
    for (;;) {}
}
/* 48/2 = 24 MHz, la velocidad que usa el firmware original */
void spi_rapido(void) { spi_fin(); R16(SPI1) &= (uint16_t)~(1u << 6); R16(SPI1) &= (uint16_t)~(7u << 3); R16(SPI1) |= 1u << 6; }
/* Dos bytes por escritura gracias al FIFO; el primero en salir es el byte bajo */
void spi2(uint16_t v) { while (!(R(SPI1 + 8) & 2)) {} R16(SPI1 + 0xC) = v; }
/* Boton fisico: PB2 a GND al presionar (R8 = 1 Mohm a 3.3 V). Touch: TTP223 en PA10, alto al tocar. */
void entradas_init(void) {
    R(GB) &= ~(3u << 4);  R(GB + 0xC) = (R(GB + 0xC) & ~(3u << 4)) | (1u << 4);     /* PB2 entrada, pull-up */
    R(GA) &= ~(3u << 20); R(GA + 0xC) = (R(GA + 0xC) & ~(3u << 20)) | (2u << 20);   /* PA10 entrada, pull-down */
}
int boton_crudo(void) { return !(R(GB + 0x10) & (1u << 2)); }
int touch_crudo(void) { return !!(R(GA + 0x10) & (1u << 10)); }
