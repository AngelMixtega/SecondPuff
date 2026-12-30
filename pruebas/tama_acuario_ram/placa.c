#include <stdint.h>
#define R(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R8(a) (*(volatile uint8_t *)(a))
#define RCC 0x40021000u
#define GA 0x48000000u
#define GB 0x48000400u
#define SPI1 0x40013000u
extern uint32_t _sbss, _ebss;
void prueba(void); void arranque(void);
static uint32_t ciclos_ms = 8000;
static void pin(uint32_t g, int p, int on) { R(g + 0x18) = 1u << (on ? p : p + 16); }
void cs(int v) { pin(GA, 4, v); }
void dc(int v) { pin(GA, 6, v); }
void rst(int v) { pin(GB, 1, v); }
void luz(int on) { pin(GA, 12, !on); }
void spi(uint8_t b) { while (!(R(SPI1 + 8) & 2)) {} R8(SPI1 + 0xC) = b; }
void spi_fin(void) { while (!(R(SPI1 + 8) & 2)) {} while (R(SPI1 + 8) & 0x80) {} }
/* Reloj libre con SysTick: se puede consultar mientras se dibuja (minimo una vez cada 300 ms) */
static uint32_t __attribute__((section(".data.reloj"))) reloj_ms = 0, resto = 0, ultimo = 0;   /* se usan antes de limpiar .bss */
uint32_t millis(void) {
    uint32_t v = R(0xE000E018);
    resto += (ultimo - v) & 0xFFFFFF; ultimo = v;
    while (resto >= ciclos_ms) { resto -= ciclos_ms; reloj_ms++; }
    return reloj_ms;
}
void ms(uint32_t n) { uint32_t t = millis(); while (millis() - t <= n) {} }
__attribute__((section(".inicio"), noinline)) static void salida(uint32_t g, int p) { R(g) = (R(g) & ~(3u << (p * 2))) | (1u << (p * 2)); }
#define INICIO __attribute__((section(".inicio"), noinline))
INICIO void placa_init(void) {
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
    arranque();                             /* puede estar encima de .bss: por eso va antes de limpiarla */
    for (uint32_t *p = &_sbss; p < &_ebss; p++) *p = 0;
    prueba();
    for (;;) {}
}
/* 48/2 = 24 MHz, la velocidad que usa el firmware original */
void spi_rapido(void) { spi_fin(); R16(SPI1) &= (uint16_t)~(1u << 6); R16(SPI1) &= (uint16_t)~(7u << 3); R16(SPI1) |= 1u << 6; }
/* Dos bytes por escritura gracias al FIFO; el primero en salir es el byte bajo */
void spi2(uint16_t v) { while (!(R(SPI1 + 8) & 2)) {} R16(SPI1 + 0xC) = v; }
/* DMA canal 3 -> SPI1, como el firmware original: este chip pide elegir la funcion 3 en 0x400200A8 */
#define DMA 0x40020000u
INICIO void dma_init(void) {
    R(RCC + 0x14) |= 1;
    R(DMA + 0xA8) = (R(DMA + 0xA8) & ~0xF00u) | 0x300;
    R(DMA + 0x38) = SPI1 + 0xC;
    R16(SPI1 + 4) |= 2;
}
/* Espera el envio anterior e inicia otro (n = 0: solo esperar). Devuelve 0 si el DMA no termino a tiempo. */
int dma_enviar(const uint16_t *p, uint32_t n) {
    if (R(DMA + 0x30) & 1) {
        for (int i = 0; !(R(DMA) & (1u << 9)); i++) if (i > 9999) { R(DMA + 0x30) = 0; R16(SPI1 + 4) &= (uint16_t)~2u; return 0; }
        R(DMA + 0x30) = 0; R(DMA + 4) = 0xF00;
    }
    if (n) { R(DMA + 0x3C) = (uint32_t)p; R(DMA + 0x34) = n; R(DMA + 0x30) = 0x591; }
    return 1;
}
/* Boton fisico: PB2 a GND al presionar (R8 = 1 Mohm a 3.3 V). Touch: TTP223 en PA10, alto al tocar. */
INICIO void entradas_init(void) {
    R(GB) &= ~(3u << 4);  R(GB + 0xC) = (R(GB + 0xC) & ~(3u << 4)) | (1u << 4);     /* PB2 entrada, pull-up */
    R(GA) &= ~(3u << 20); R(GA + 0xC) = (R(GA + 0xC) & ~(3u << 20)) | (2u << 20);   /* PA10 entrada, pull-down */
}
int boton_crudo(void) { return !(R(GB + 0x10) & (1u << 2)); }
int touch_crudo(void) { return !!(R(GA + 0x10) & (1u << 10)); }

/* ---------- bateria ----------
 * PA11 conecta la pila a un divisor 10k/10k que llega a PA0. PA9 (CHRG) y PF0 (DONE) van a bajo cuando aplica. */
#define ADC 0x40012400u
INICIO void bateria_init(void) {
    R(RCC + 0x14) |= 1u << 22;
    R(RCC + 0x18) |= 1u << 9;
    pin(GA, 11, 0); salida(GA, 11);
    R(GA) |= 3u;                                                                    /* PA0 analogico */
    R(GA) &= ~(3u << 18); R(GA + 0xC) = (R(GA + 0xC) & ~(3u << 18)) | (1u << 18);   /* PA9 pull-up */
    R(0x48001400) &= ~3u; R(0x4800140C) = (R(0x4800140C) & ~3u) | 1u;               /* PF0 pull-up */
    R(ADC + 0x10) = 2u << 30;                                                       /* reloj 48/4 = 12 MHz */
    R(ADC + 8) = 1u << 31;
    for (int i = 0; i < 100000 && (R(ADC + 8) & (1u << 31)); i++) {}
    R(ADC + 0x14) = 7;
    R(0x40012708) |= 1u << 22;                                                      /* referencia interna */
    ms(2);
    R(ADC + 8) |= 1;
    for (int i = 0; i < 100000 && !(R(ADC) & 1); i++) {}
}
static uint32_t adc(int canal) {
    uint32_t s = 0;
    R(ADC + 0x28) = 1u << canal;
    for (int k = 0; k < 17; k++) {
        R(ADC) = 4;
        R(ADC + 8) |= 4;
        for (int i = 0; i < 10000 && !(R(ADC) & 4); i++) {}
        uint32_t v = R(ADC + 0x40);
        if (k) s += v;                      /* la primera lectura tras cambiar de canal se descarta */
    }
    return s >> 4;
}
void bateria_leer(uint32_t *pila, uint32_t *ref, uint32_t *cal) {
    pin(GA, 11, 1); ms(4);
    *pila = adc(0); *ref = adc(17);
    pin(GA, 11, 0);
    *cal = R16(0x1FFFF7BA);
}
int cargando(void) { return !(R(GA + 0x10) & (1u << 9)); }
int carga_lista(void) { return !(R(0x48001410) & 1u); }

/* Division compacta: la del compilador ocupa 700 bytes. Unos 300 ciclos, por eso no se usa punto por punto. */
__asm__(".syntax unified\n.thumb\n.section .text.div,\"ax\"\n"
    ".global __aeabi_uidiv\n.global __aeabi_uidivmod\n.thumb_func\n__aeabi_uidiv:\n.thumb_func\n__aeabi_uidivmod:\n"
    "movs r2, #0\n movs r3, #32\n1: adds r0, r0\n adcs r2, r2\n cmp r2, r1\n bcc 2f\n subs r2, r1\n adds r0, #1\n"
    "2: subs r3, #1\n bne 1b\n movs r1, r2\n bx lr\n"
    ".global __aeabi_idiv\n.thumb_func\n__aeabi_idiv:\n push {r4, lr}\n movs r4, r0\n eors r4, r1\n"
    "cmp r0, #0\n bge 1f\n rsbs r0, r0, #0\n1: cmp r1, #0\n bge 2f\n rsbs r1, r1, #0\n"
    "2: bl __aeabi_uidiv\n cmp r4, #0\n bge 3f\n rsbs r0, r0, #0\n3: pop {r4, pc}\n.text\n");
