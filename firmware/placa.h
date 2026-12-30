#ifndef PLACA_H
#define PLACA_H
#include <stdint.h>
void cs(int v); void dc(int v); void rst(int v); void luz(int on);
void spi(uint8_t b); void spi2(uint16_t v); void spi_fin(void); void spi_rapido(void);
void dma_init(void); int dma_enviar(const uint16_t *p, uint32_t n);
void nor_init(void); void nor_leer(uint32_t dir, void *d, uint32_t n);
void ms(uint32_t n); uint32_t millis(void); void placa_init(void); void dormir(uint32_t alarma);
uint32_t ruido(void); int rtc_cero(void); uint32_t rtc_ms(void);
void bateria_init(void); void bateria_leer(uint32_t *pila, uint32_t *ref, uint32_t *cal); int cargando(void); int carga_lista(void);
void entradas_init(void); int boton_crudo(void); int touch_crudo(void);
int flash_borrar(uint32_t dir); int flash_escribir(uint32_t dir, const uint16_t *p, int n);
#ifdef SIMULACION
int seguir(void);
#else
#define seguir() 1
#endif
#endif
