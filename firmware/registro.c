/* Guardado en la flash: 64 fichas de 32 bytes en dos paginas por zona. Se escribe la siguiente y solo se borra una
 * pagina al volver a empezarla, asi siempre queda una ficha buena aunque se vaya la luz. El formato es el de la v1. */
#include "base.h"
#include "placa.h"
#define FICHAS 64
typedef struct { uint16_t d[14], num, suma; } ficha_t;
_Static_assert(sizeof(ficha_t) == 32, "ficha");
#ifdef SIMULACION
extern uint8_t flash_sim[4096];
#define FICHA(z, i) ((const ficha_t *)(const void *)(flash_sim + ((z) ? 0 : 2048)) + (i))
#else
#define FICHA(z, i) ((const ficha_t *)((z) ? 0x0800F000u : 0x0800F800u) + (i))
#endif
static uint8_t sig[2]; static uint16_t num_sig[2];
static uint16_t suma(const ficha_t *f) { uint32_t s = 0xA5C3u + f->num; for (int i = 0; i < 14; i++) s = (s << 1 | (s >> 15 & 1)) + f->d[i]; return (uint16_t)s; }
FRIA int registro_cargar(int z, uint16_t *d) {
    int mejor = -1;
    for (int i = 0; i < FICHAS; i++) {
        const ficha_t *f = FICHA(z, i);
        if (f->suma == suma(f) && (mejor < 0 || (int16_t)(f->num - FICHA(z, mejor)->num) > 0)) mejor = i;
    }
    if (mejor < 0) return 0;
    for (int i = 0; i < 14; i++) d[i] = FICHA(z, mejor)->d[i];
    sig[z] = (uint8_t)((mejor + 1) % FICHAS); num_sig[z] = (uint16_t)(FICHA(z, mejor)->num + 1); return 1;
}
FRIA void registro_guardar(int z, const uint16_t *d) {
    ficha_t f; const ficha_t *u = FICHA(z, (sig[z] + FICHAS - 1) % FICHAS); int igual = num_sig[z] && u->num == (uint16_t)(num_sig[z] - 1);
    for (int i = 0; i < 14; i++) { f.d[i] = d[i]; if (u->d[i] != d[i]) igual = 0; }
    if (igual) return;                      /* nada cambio: no gastar la flash */
    f.num = num_sig[z]; f.suma = suma(&f);
    for (int k = 0; k <= FICHAS / 2; k++, sig[z] = (uint8_t)((sig[z] + 1) % FICHAS)) {
        uint32_t dir = (z ? 0x0800F000u : 0x0800F800u) + sig[z] * 32u; int blanca = 1;
        for (int i = 0; i < 8; i++) if (((const uint32_t *)(const void *)FICHA(z, sig[z]))[i] != 0xFFFFFFFFu) blanca = 0;
        if (!blanca) { if (sig[z] % (FICHAS / 2)) continue; if (!flash_borrar(dir)) return; }
        if (flash_escribir(dir, (const uint16_t *)(const void *)&f, 16)) { num_sig[z]++; sig[z] = (uint8_t)((sig[z] + 1) % FICHAS); return; }
    }
}
