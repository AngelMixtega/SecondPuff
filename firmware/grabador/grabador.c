/* Corre en la RAM del Chipsea y escribe su flash. GDB deja los datos en 0x20000800 y las ordenes en 0x20000700.
 * orden 1 = probar borrado y escritura en paginas VACIAS (0xF800-0xFFFF); 2 = grabar un bloque de 4 KB; 3 = solo comparar.
 * Memoria externa (imagenes): 4 = buscar lugar; 5 = leer 4 KB; 6 = borrar y escribir 4 KB; 7 = comparar por CRC; 8 = sellar (escribir sin borrar). */
#include <stdint.h>
#define R(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define FL 0x40022000u
#define BIEN 0x600D600Du
typedef struct { uint32_t orden, dir, largo, resultado, detalle, zona; } orden_t;
#define O ((volatile orden_t *)0x20000700u)
#define DATOS ((const uint16_t *)0x20000800u)
static int espera(void) {
    int i = 0;
    while (R(FL + 0xC) & 1) if (++i > 4000000) return 0;
    uint32_t s = R(FL + 0xC); R(FL + 0xC) = 0x34; return !(s & 0x14);
}
static int borrar(uint32_t d) {
    if (!espera()) return 0;
    R(FL + 0x10) = 2; R(FL + 0x14) = d; R(FL + 0x10) = 0x42;
    int ok = espera(); R(FL + 0x10) = 0;
    for (uint32_t i = 0; i < 1024; i += 4) if (R(d + i) != 0xFFFFFFFFu) { O->detalle = d + i; return 0; }
    return ok;
}
static int poner(uint32_t d, uint16_t v) {
    if (v == 0xFFFF) return R16(d) == v;
    R(FL + 0x10) = 1; R16(d) = v; int ok = espera(); R(FL + 0x10) = 0;
    if (!ok || R16(d) != v) { O->detalle = d; return 0; }
    return 1;
}
static uint32_t probar(void) {
    for (uint32_t d = 0x0800F800u; d < 0x08010000u; d += 4) if (R(d) != 0xFFFFFFFFu) { O->detalle = d; return 0xE1; }  /* no estan vacias: no tocar */
    if (!poner(0x0800F800u, 0x1234) || !poner(0x0800FBFEu, 0x5678) || !poner(0x0800FC00u, 0x9ABC) || !poner(0x0800FFFEu, 0xDEF0)) return 0xE2;
    if (!borrar(0x0800FC00u)) return 0xE3;
    if (R16(0x0800F800u) != 0x1234 || R16(0x0800FBFEu) != 0x5678) return 0xE4;      /* borro mas de 1 KB */
    if (!borrar(0x0800F800u)) return 0xE5;
    return BIEN;
}
static uint32_t grabar(int escribir) {
    uint32_t d = O->dir, n = O->largo;
    if (d < 0x08000000u || (d & 1023) || (n & 1023) || n > 4096 || d + n > 0x08010000u) return 0xE6;
    if (escribir) {
        for (uint32_t i = 0; i < n; i += 1024) if (!borrar(d + i)) return 0xE7;
        for (uint32_t i = 0; i < n; i += 2) if (!poner(d + i, DATOS[i / 2])) return 0xE8;
    }
    for (uint32_t i = 0; i < n; i += 2) if (R16(d + i) != DATOS[i / 2]) { O->detalle = d + i; return 0xE9; }
    return BIEN;
}
/* ---------- memoria externa: SPI1 en PB3/4/5, CS = PA15 ---------- */
#define GA 0x48000000u
#define GB 0x48000400u
#define SPI 0x40013000u
#define TAM 0x30000u
#define BUF ((volatile uint8_t *)0x20000800u)
static uint32_t b1(uint32_t v) { *(volatile uint8_t *)(SPI + 0xC) = (uint8_t)v; while (!(R(SPI + 8) & 1)) {} return *(volatile uint8_t *)(SPI + 0xC); }
static void sel(int on) { while (R(SPI + 8) & 0x80) {} R(GA + 0x18) = on ? 1u << 31 : 1u << 15; }
static void cmd(uint32_t c) { sel(1); b1(c); sel(0); }
static void cmd_dir(uint32_t c, uint32_t d) { sel(1); b1(c); b1(d >> 16); b1(d >> 8); b1(d); }
static int libre(void) { sel(1); b1(5); int i = 0; while (b1(0xFF) & 1) if (++i > 9000000) { sel(0); return 0; } sel(0); return 1; }
static void preparar(void) {
    R(0x40021014) |= 3u << 17; R(0x40021018) |= 1u << 12;
    R(GA + 0x18) = 1u << 15 | 1u << 4 | 1u << 12;                                   /* pantalla sin seleccionar y luz apagada */
    R(GA) = (R(GA) & ~(3u << 30 | 3u << 8 | 3u << 24)) | 1u << 30 | 1u << 8 | 1u << 24;
    R(GB + 0x20) &= ~0xFFF000u; R(GB) = (R(GB) & ~0xFC0u) | 0xA80;
    R16(SPI) = 0; R16(SPI + 4) = 0x1700; R16(SPI) = 0x347;
    cmd(0xAB); for (volatile int i = 0; i < 500; i++) {}
}
static uint32_t buscar(void) {
    sel(1); b1(0x9F); uint32_t id = b1(0xFF) << 16; id |= b1(0xFF) << 8; id |= b1(0xFF); sel(0);
    O->largo = id; O->detalle = 0; uint32_t c = id & 0xFF, cap, n = 0;
    if (c < 0x13 || c > 0x19 || !(id >> 16) || id >> 16 == 0xFF) return 0xF0;       /* no contesta o es desconocida */
    cap = c > 0x16 ? 0x400000 : 1u << c; O->zona = 1;
    for (uint32_t d = 0; d < cap; d += 4096) {
        static const char marca[] = "CYBERCORE_FT03"; uint32_t i = 0;
        cmd_dir(3, d); while (i < 14 && b1(0xFF) == (uint8_t)marca[i]) i++; sel(0);
        if (i == 14) { O->zona = d; O->dir = 1; O->detalle = d; return BIEN; }
    }
    for (uint32_t d = 0; d < cap; d += 4096) {
        uint32_t i = 0; cmd_dir(3, d); while (i < 4096 && b1(0xFF) == 0xFF) i++; sel(0);
        n = i == 4096 ? n + 4096 : 0;
        if (n == TAM) { d -= TAM - 4096; O->zona = d; O->dir = 2; O->detalle = d; return BIEN; }
    }
    if (cap < TAM * 2) return 0xF1;
    O->zona = O->detalle = cap - 0x40000; O->dir = 3; return BIEN;                  /* ocupada: hay que respaldar esa zona antes */
}
static uint32_t externa(uint32_t o) {
    uint32_t d = O->dir, i;
    preparar();
    if (o == 4) return buscar();
    if (O->zona & 4095 || d & 4095 || d < O->zona || d >= O->zona + TAM) return 0xF2;       /* nunca fuera de la zona elegida */
    if (o == 5) { cmd_dir(3, d); for (i = 0; i < 4096; i++) BUF[i] = (uint8_t)b1(0xFF); sel(0); }
    if (o == 7) {
        uint32_t c = 0xFFFFFFFFu; cmd_dir(3, d);
        for (i = 0; i < 4096; i++) { c ^= b1(0xFF); for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
        sel(0); O->detalle = ~c == O->largo; return BIEN;
    }
    if (o == 6) { cmd(6); cmd_dir(0x20, d); sel(0); if (!libre()) return 0xF3; }
    if (o != 5) for (i = 0; i < 4096; i += 256) { cmd(6); cmd_dir(2, d + i); for (uint32_t k = 0; k < 256; k++) b1(BUF[i + k]); sel(0); if (!libre()) return 0xF4; }
    cmd_dir(3, d); for (i = 0; i < 4096; i++) if (b1(0xFF) != BUF[i]) { sel(0); O->detalle = d + i; return 0xF5; }       /* comprueba leyendo otra vez */
    sel(0); return BIEN;
}
__attribute__((section(".entrada"), noreturn, used)) void entrada(void) {
    __asm__ volatile("cpsid i");
    O->resultado = O->detalle = 0;
    uint32_t r = 0xE0;
    if (R(FL + 0x10) & 0x80) { R(FL + 4) = 0x45670123; R(FL + 4) = 0xCDEF89AB; }
    if (O->orden > 3) r = externa(O->orden);
    else if (O->orden == 3) r = grabar(0);
    else if (R(FL + 0x10) & 0x80) r = 0xEA;                                         /* no se pudo abrir la flash */
    else if (O->orden == 1) r = probar();
    else if (O->orden == 2) r = grabar(1);
    R(FL + 0x10) = 0x80;
    O->resultado = r;
    for (;;) __asm__ volatile("bkpt #0");
}
