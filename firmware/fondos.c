/* Fondos: las fotos viven en la memoria externa y se recorren despacio. Toque = siguiente. */
#include "base.h"
#include "imagenes.h"
#define N ((int)(sizeof foto / sizeof foto[0]))
#define pal ((uint16_t *)(void *)mem_app)
#define mini ((uint16_t *)(void *)(mem_app + 682))      /* 64 colores; despues de lo que usan las otras tarjetas */
static uint32_t t; static int ox, oy, hay; static uint32_t cual;
static void abrir(void) { t = 0; if (aj.fondo >= N) aj.fondo = 0; }
static int avanzar(uint32_t dt) {
    if (g.ev_medio) return 1;
    if (g.ev_toque) { aj.fondo = (uint8_t)((aj.fondo + 1) % N); t = 0; }
    const foto_t *f = &foto[aj.fondo];
    if (t < 600) {                          /* aparece desde negro */
        hay = imagen(f->dir, pal, 512);
        if (t < 480) for (int i = 0; i < 256; i++) pal[i] = mezcla(0, pal[i], t / 15);
    }
    t += dt; int k = 127 - cs_(t / 90); ox = (f->w - W) * k / 254; oy = (f->h - H) * k / 254;
    return 0;
}
static RAPIDA void pintar(int y) {
    const foto_t *f = &foto[aj.fondo]; uint8_t *b = (uint8_t *)linea + W;     /* se lee en la mitad final y se convierte ahi mismo */
    if (!hay) { bloque(y, 0, y, W, 1, 0); centrado(y, 80, 58, "SIN IMAGENES", 0xFFFF, 3); return; }
    imagen(f->dir + 512 + (uint32_t)((oy + y) * f->w + ox), b, W);
    for (int x = 0; x < W; x++) linea[x] = pal[b[x]];
}
static RAPIDA void tarjeta(int y, uint32_t r) {
    if (y < 0) { cual = MINIS + r / 2600 % N * (128 + TW * TH); imagen(cual, mini, 128); return; }
    uint8_t *b = (uint8_t *)linea + TW; imagen(cual + 128 + (uint32_t)(y * TW), b, TW);
    for (int x = 0; x < TW; x++) linea[x] = mini[b[x] & 63];
}
const app_t app_fondos = {"FONDOS", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(120,180,255), {"TOCA: OTRA IMAGEN", "MANTEN 1 S: SALIR"}};
