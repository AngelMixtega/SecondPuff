#define R(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R8(a) (*(volatile uint8_t *)(a))
#define RCC 0x40021000u
#define GA 0x48000000u
#define GB 0x48000400u
#define SPI1 0x40013000u
#include "placa.h"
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
/* 48 MHz con HSI/2 x12; si el PLL no arranca se queda en 8 MHz y todo sigue, mas lento */
static void reloj_init(void) {
    R(0x40022000) = 0x11;
    R(RCC + 4) = 10u << 18;
    R(RCC) |= 1u << 24;
    for (int i = 0; i < 100000 && !(R(RCC) & (1u << 25)); i++) {}
    if (R(RCC) & (1u << 25)) {
        R(RCC + 4) |= 2;
        for (int i = 0; i < 100000 && (R(RCC + 4) & 0xC) != 8; i++) {}
        if ((R(RCC + 4) & 0xC) == 8) ciclos_ms = 48000;
    }
    R(0xE000E014) = 0xFFFFFF; R(0xE000E018) = 0; R(0xE000E010) = 5; ultimo = 0;
}
void placa_init(void) {
    reloj_init();
    R(RCC + 0x14) |= (1u << 17) | (1u << 18);
    R(RCC + 0x18) |= 1u << 12;
    /* Calentadores apagados siempre: PA2, PA8, PB8 en bajo */
    pin(GA, 2, 0); pin(GA, 8, 0); pin(GB, 8, 0);
    salida(GA, 2); salida(GA, 8); salida(GB, 8);
    luz(0); cs(1); pin(GA, 15, 1); dc(1); rst(1); salida(GA, 15);
    salida(GA, 12); salida(GA, 4); salida(GA, 6); salida(GB, 1);
    R(GA + 8) |= (3u << 8) | (3u << 10) | (3u << 12) | (3u << 14);
    R(GA + 0x20) &= ~((0xFu << 20) | (0xFu << 28));
    R(GA) = (R(GA) & ~((3u << 10) | (3u << 14))) | (2u << 10) | (2u << 14);
    /* Maestro, modo 3 como el firmware original, 48/4 = 12 MHz para la primera prueba */
    R16(SPI1 + 4) = (7u << 8) | (1u << 12);
    R16(SPI1) = 0x0300 | (1u << 3) | 7u;
    R16(SPI1) |= 1u << 6;
}
/* 48/2 = 24 MHz, la velocidad que usa el firmware original */
void spi_rapido(void) { spi_fin(); R16(SPI1) &= (uint16_t)~(1u << 6); R16(SPI1) &= (uint16_t)~(7u << 3); R16(SPI1) |= 1u << 6; }
/* Dos bytes por escritura gracias al FIFO; el primero en salir es el byte bajo */
void spi2(uint16_t v) { while (!(R(SPI1 + 8) & 2)) {} R16(SPI1 + 0xC) = v; }
/* DMA canal 3 -> SPI1, como el firmware original: este chip pide elegir la funcion 3 en 0x400200A8 */
#define DMA 0x40020000u
void dma_init(void) {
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
/* ---------- memoria externa (imagenes) ----------
 * Comparte SPI1 con la pantalla: CS = PA15, CLK = PB3, DQ1 = PB4, DQ0 = PB5. La pantalla se pausa subiendo su CS. */
static uint8_t nor_byte(uint8_t b) { R8(SPI1 + 0xC) = b; while (!(R(SPI1 + 8) & 1)) {} return R8(SPI1 + 0xC); }
static void nor_abrir(void) { dma_enviar(0, 0); spi_fin(); cs(1); while (R(SPI1 + 8) & 1) (void)R8(SPI1 + 0xC); pin(GA, 15, 0); }
static void nor_cmd(uint8_t c) { nor_abrir(); nor_byte(c); spi_fin(); pin(GA, 15, 1); }     /* 0xB9 = dormir, 0xAB = despertar */
void nor_init(void) {
    R(GB + 0x20) &= ~0xFFF000u; R(GB + 8) |= 0xFC0; R(GB) = (R(GB) & ~0xFC0u) | 0xA80;
    nor_cmd(0xAB); ms(1);
}
__attribute__((optimize("O2"))) void nor_leer(uint32_t dir, void *d, uint32_t n) {       /* n >= 2 */
    int pausa = !(R(GA + 0x14) & (1u << 4)); uint8_t *p = d, *f = p + n, *u = f - 2;
    nor_abrir(); nor_byte(3); nor_byte((uint8_t)(dir >> 16)); nor_byte((uint8_t)(dir >> 8)); nor_byte((uint8_t)dir);
    volatile uint32_t *sr = &R(SPI1 + 8); volatile uint8_t *dr = &R8(SPI1 + 0xC);
    *dr = 0xFF; *dr = 0xFF;                 /* dos en camino, para que el reloj no se detenga */
    while (p < f) { while (!(*sr & 1)) {} *p = *dr; if (p < u) *dr = 0xFF; p++; }
    spi_fin(); pin(GA, 15, 1); if (pausa) cs(0);
}
/* Boton fisico: PB2 a GND al presionar (R8 = 1 Mohm a 3.3 V). Touch: TTP223 en PA10, alto al tocar. */
void entradas_init(void) {
    R(GB) &= ~(3u << 4);  R(GB + 0xC) = (R(GB + 0xC) & ~(3u << 4)) | (1u << 4);     /* PB2 entrada, pull-up */
    R(GA) &= ~(3u << 20); R(GA + 0xC) = (R(GA + 0xC) & ~(3u << 20)) | (2u << 20);   /* PA10 entrada, pull-down */
}
int boton_crudo(void) { return !(R(GB + 0x10) & (1u << 2)); }
int touch_crudo(void) { return !!(R(GA + 0x10) & (1u << 10)); }

/* ---------- bateria ----------
 * PA11 conecta la pila a un divisor 10k/10k que llega a PA0. PA9 (CHRG) y PF0 (DONE) van a bajo cuando aplica. */
#define ADC 0x40012400u
void bateria_init(void) {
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


/* ---------- reposo ----------
 * Modo STOP como el firmware original: regulador en bajo consumo y despertar por PA10 (touch) o PB2 (boton). */
#define EXTI 0x40010400u
#define RTC 0x40002800u
uint32_t ruido(void) { return R(0xE000E018) ^ reloj_ms << 12; }
static int rtc_espera(uint32_t bit) { for (int i = 0; i < 200000; i++) if (R(RTC + 0xC) & bit) return 1; return 0; }
/* RTC con el oscilador interno de 40 kHz, como el firmware original; aqui solo cuenta el tiempo desde "cero" */
int rtc_cero(void) {
    R(RCC + 0x1C) |= 1u << 28; R(0x40007000) |= 0x100;
    R(RCC + 0x24) |= 1;
    for (int i = 0; i < 200000 && !(R(RCC + 0x24) & 2); i++) {}
    if ((R(RCC + 0x20) & 0x300) != 0x200) { R(RCC + 0x20) |= 1u << 16; R(RCC + 0x20) &= ~(1u << 16); }
    R(RCC + 0x20) = (R(RCC + 0x20) & ~0x300u) | 0x8200;
    R(RTC + 0x24) = 0xCA; R(RTC + 0x24) = 0x53;
    R(RTC + 8) &= ~0x1100u;
    R(RTC + 0xC) = 0xFFFFFFFF;                                      /* INIT; las banderas no cambian al escribir 1 */
    if (!rtc_espera(0x40)) return 0;
    R(RTC + 0x10) = 999; R(RTC + 0x10) = (39u << 16) | 999;         /* 40 kHz / 40 / 1000 = 1 s */
    R(RTC) = 0; R(RTC + 4) = 0x2101;                                /* 00:00:00 del 1 de enero */
    R(RTC + 0xC) = 0xFFFFFF7F;
    return 1;
}
static uint32_t bcd(uint32_t v) { return (v >> 4 & 15) * 10 + (v & 15); }
uint32_t rtc_ms(void) {
    R(RTC + 0xC) = 0xFFFFFF5F;                                      /* pide una copia fresca del contador */
    if (!rtc_espera(0x20)) return 0;
    uint32_t s = R(RTC + 0x28), t = R(RTC), d = R(RTC + 4), dia = bcd(d & 0x3F) - 1 + (bcd(d >> 8 & 0x1F) - 1) * 31;
    return (((dia * 24 + bcd(t >> 16 & 0x3F)) * 60 + bcd(t >> 8 & 0x7F)) * 60 + bcd(t & 0x7F)) * 1000 + 999 - (s > 999 ? 999 : s);
}
static uint32_t a_bcd(uint32_t v) { return (v / 10) << 4 | v % 10; }
/* alarma: segundos del RTC para despertar solo (0 = nunca, hasta 24 h) */
void dormir(uint32_t alarma) {
    if (alarma) {
        R(RTC + 8) &= ~0x1100u;
        if (rtc_espera(1)) {
            R(RTC + 0x1C) = 1u << 31 | a_bcd(alarma / 3600 % 24) << 16 | a_bcd(alarma / 60 % 60) << 8 | a_bcd(alarma % 60);
            R(RTC + 0xC) = 0xFFFFFE7F; R(RTC + 8) |= 0x1100;
            R(EXTI + 8) |= 1u << 17; R(EXTI + 0x14) = 1u << 17; R(EXTI) |= 1u << 17;
        }
    }
    nor_cmd(0xB9);
    R(ADC + 8) |= 2;                                                /* apaga el ADC y su referencia */
    for (int i = 0; i < 10000 && (R(ADC + 8) & 3); i++) {}
    R(0x40012708) &= ~(1u << 22);
    R(RCC + 0x18) |= 1; R(RCC + 0x1C) |= 1u << 28;                  /* SYSCFG y PWR */
    R(0x40010008) = (R(0x40010008) & ~0xF00u) | 0x100;              /* linea 2 = puerto B */
    R(0x40010010) &= ~0xF00u;                                       /* linea 10 = puerto A */
    R(EXTI + 8) |= 1u << 10; R(EXTI + 0xC) |= 1u << 2;              /* touch sube, boton baja */
    R(EXTI + 0x14) = (1u << 10) | (1u << 2);
    __asm__ volatile("cpsid i");                                    /* despierta sin entrar a ninguna interrupcion */
    R(0xE000E280) = 0xC4;
    R(EXTI) |= (1u << 10) | (1u << 2);
    R(0xE000E100) = 0xC4;                                           /* RTC, lineas 2-3 y 4-15 */
    R(0x40007000) = (R(0x40007000) & ~3u) | 1;
    R(0xE000ED10) |= 4;
    if (!touch_crudo() && !boton_crudo()) __asm__ volatile("dsb\n wfi\n nop\n nop");
    R(0xE000ED10) &= ~4u;
    R(EXTI) &= ~((1u << 17) | (1u << 10) | (1u << 2));
    R(EXTI + 0x14) = (1u << 17) | (1u << 10) | (1u << 2);
    if (alarma) { R(RTC + 8) &= ~0x1100u; R(RTC + 0xC) = 0xFFFFFE7F; }
    R(0xE000E180) = 0xC4; R(0xE000E280) = 0xC4;
    reloj_init();
    nor_cmd(0xAB);
    bateria_init();
}

/* ---------- flash ----------
 * 0x0800F800-0xFFFF: la mascota. 0x0800F000-0xF7FF: ajustes de las demas apps. */
#define FL 0x40022000u
static int fl_espera(void) {
    for (int i = 0; i < 2000000 && (R(FL + 0xC) & 1); i++) {}
    uint32_t s = R(FL + 0xC); R(FL + 0xC) = 0x34;
    return !(s & 0x15);
}
static void fl_abrir(void) { if (R(FL + 0x10) & 0x80) { R(FL + 4) = 0x45670123; R(FL + 4) = 0xCDEF89AB; } }
int flash_borrar(uint32_t dir) {
    if (dir < 0x0800F000u) return 0;                                /* nunca tocar el programa */
    fl_abrir(); fl_espera();
    R(FL + 0x10) |= 2; R(FL + 0x14) = dir; R(FL + 0x10) |= 0x40;
    int ok = fl_espera();
    R(FL + 0x10) &= ~2u; R(FL + 0x10) |= 0x80; return ok;
}
int flash_escribir(uint32_t dir, const uint16_t *p, int n) {
    if (dir < 0x0800F000u) return 0;
    fl_abrir(); fl_espera();
    int ok = 1; R(FL + 0x10) |= 1;
    for (; n--; dir += 2, p++) { R16(dir) = *p; ok &= fl_espera() && R16(dir) == *p; }
    R(FL + 0x10) &= ~1u; R(FL + 0x10) |= 0x80; return ok;
}

/* ---------- arranque desde la flash ---------- */
extern uint32_t _sbss, _ebss, _sdata, _edata, _ldata, _pila;
int main(void);
__attribute__((noreturn, used)) void reset_handler(void) {
    for (uint32_t *p = &_sdata, *o = &_ldata; p < &_edata;) *p++ = *o++;
    for (uint32_t *p = &_sbss; p < &_ebss;) *p++ = 0;
    main();
    for (;;) {}
}
__attribute__((noreturn, used)) static void falla(void) { R(0xE000ED0C) = 0x05FA0004; for (;;) {} }   /* reinicia */
__attribute__((section(".vectores"), used)) const void *const vectores[48] = {&_pila, (void *)reset_handler, [2 ... 47] = (void *)falla};
