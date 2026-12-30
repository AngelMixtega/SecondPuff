/* Lo que comparten el menu y las apps. Cada app calcula una linea de pantalla a la vez en linea[]. */
#ifndef BASE_H
#define BASE_H
#include <stdint.h>
#define W 160
#define H 128
#define TW 92                   /* tarjeta del menu */
#define TH 60
#define TOQUE_MAX_MS 600        /* hasta aqui es toque corto; entre esto y MANTENER_MS es "aceptar" */
#define MANTENER_MS 2000        /* encender / apagar */
#define DOBLE_MS 330            /* dos toques seguidos = cambiar de tipo */
#define FRIA
#define RAPIDA __attribute__((optimize("O2")))
#define RGB(r, g, b) ((uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
typedef struct {
    const char *nombre;
    void (*abrir)(void);
    int (*avanzar)(uint32_t dt);        /* devuelve 1 + la app a la que hay que ir (1 = menu), 0 = seguir */
    void (*pintar)(int y);
    void (*tarjeta)(int y, uint32_t t); /* dibujo para el menu, en x 0..91; y = -1 es el aviso de cuadro nuevo */
    uint8_t cuadro_ms, barra;           /* barra: la base dibuja la ayuda al mantener */
    uint16_t color;
    const char *pista[2];               /* se muestran al abrir */
} app_t;
enum { A_MENU, A_TAMA, A_ACUARIO, A_PLANTA, A_LAVA, A_RELOJ, A_POMO, A_DADO, A_FLAPPY, A_CARTA, A_ANIM, A_FONDOS, N_APPS };
extern const app_t app_menu, app_tama, app_acuario, app_planta, app_lava, app_reloj, app_pomo, app_dado, app_flappy, app_carta, app_anim, app_fondos;
extern const app_t *const apps[N_APPS];
typedef struct { uint8_t estado, duda; uint32_t t; } entrada_t;
typedef struct {
    uint8_t tocando, ev_baja, ev_toque, ev_doble, ev_medio, ev_mantener, ev_boton, encendida, bat_estado, veces, baja, aviso_baja, sin_dma, hora_ok, llamar, sin_rtc;
    entrada_t eb, et; uint32_t t_toque, t_antes, apretado, max_cuadro_ms, bat_mv, bat_pct, t_bat, t_ant, t_seg, t_guardar, reloj, t_pista;
    uint32_t hora;                      /* ms desde la medianoche */
    uint32_t nor;                       /* donde estan las imagenes en la memoria externa; 1 = no hay */
    const char *ayuda;                  /* lo que pasa si se suelta despues de 1 s */
} base_t;
extern base_t g;                        /* visible desde GDB */
/* Ajustes y avances de las apps; se guardan en la flash aparte de la mascota */
typedef struct { uint16_t flappy, carta_max; uint8_t reloj, lava, planta, pomo, menu, pomos, crece[6], agua[6], anim, fondo, libre[4]; } ajustes_t;
extern ajustes_t aj;
_Static_assert(sizeof(ajustes_t) == 28, "cambio lo guardado");
extern uint16_t *linea;
extern uint32_t mem_app[720];           /* memoria de trabajo: la usa solo la app abierta */
extern int8_t seno[256];
#define EN_LINEA static inline __attribute__((always_inline))
EN_LINEA int sn(uint32_t a) { return seno[(uint8_t)a]; }
EN_LINEA int cs_(uint32_t a) { return sn(a + 64); }
static inline int abs_(int v) { return v < 0 ? -v : v; }
/* n de 0 (todo a) a 32 (todo b) */
EN_LINEA uint16_t mez(uint32_t a, uint32_t b, uint32_t n) {      /* version para los ciclos por pixel */
    a = (a | a << 16) & 0x07E0F81F; b = (b | b << 16) & 0x07E0F81F;
    a = (a + ((b - a) * n >> 5)) & 0x07E0F81F; return (uint16_t)(a | a >> 16);
}
int imagen(uint32_t dir, void *d, uint32_t n);   /* copia de la memoria externa (ver imagenes.h); 0 = no esta */
uint16_t mezcla(uint32_t a, uint32_t b, uint32_t n);
uint32_t azar(void);
uint16_t arco(uint32_t i);              /* arcoiris de 64 pasos */
void bloque(int y, int x, int ty, int w, int h, uint16_t c);
void marco(int y, int x, int ty, int w, int h, uint16_t c);
void texto(int y, int x, int ty, const char *s, uint16_t c, int e);
void centrado(int y, int cx, int ty, const char *s, uint16_t c, int e);
void icono(int y, int x, int ty, int id, uint16_t c, int e);
int largo(const char *s);
char *entero(uint32_t n, int cifras);   /* rellena con ceros hasta "cifras" */
/* numeros grandes: fila 0..43 del dibujo, de ancho w */
void numero_fila(int x, int w, int d, int fila, uint16_t c);
static inline void numero_g(int y, int x, int ty, int w, int h, int d, uint16_t c) { if (y >= ty && y < ty + h) numero_fila(x, w, d, (y - ty) * 44 / h, c); }

/* ---------- formas: elipses giradas, en 1/16 de pixel ---------- */
typedef struct { int16_t x, y, k; uint16_t inv, w, c; uint8_t h, modo; } forma_t;
enum { PLANA, VOLUMEN, HOJA, VIDRIO };
void forma(forma_t *f, int x, int y, int a, int b, uint32_t ang, uint16_t c, int modo);     /* a = largo/2, b = grueso/2 */
void formas_linea(const forma_t *f, int n, int y);
uint32_t raiz(uint32_t n);
int circulo(uint32_t t);                /* 255 * raiz(1 - (t/32)^2) */
/* ---------- particulas: posicion en 1/16 px, velocidad en px/s ---------- */
typedef struct { int16_t x, y, vx, vy; uint8_t vida, tam; uint16_t c; } part_t;
void part_nueva(part_t *p, int n, int x, int y, int fuerza, uint16_t c, int tam);
void part_mover(part_t *p, int n, int dt, int gravedad);
void part_linea(const part_t *p, int n, int y);
/* resorte para las animaciones: vuelve a 0 rebotando */
typedef struct { int p, v; } resorte_t;
void resorte(resorte_t *r, int k, int freno, int dt);

/* tamagotchi: vive aunque este abierta otra app */
void tama_cargar(void); void tama_guardar(void); void tama_segundo(void); int tama_aviso(void);
void planta_segundo(void); void pomo_tiempo(uint32_t ms_); uint32_t pomo_falta(void);
int registro_cargar(int zona, uint16_t *d); void registro_guardar(int zona, const uint16_t *d);
#endif
