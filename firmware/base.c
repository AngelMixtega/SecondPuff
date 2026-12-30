/* Base: toque, pantalla, texto, pila, reposo y cambio entre apps. */
#include "base.h"
#include "placa.h"
#include "curva_bateria.h"
#include "dibujos.h"
#include "tablas.h"
#include "imagenes.h"
#define INICIO_DATOS
#include "lcd_init.h"
#define ORIENTACION 0xE8        /* 0x28 = girada media vuelta */
#define REBOTE_MS 25
#define BAT_MS 2000
#define PILA_VACIA_MV 3250      /* el mismo limite del firmware original; por debajo se apaga sola */
#define GUARDAR_MS 300000
base_t g;
static uint16_t lineas[2 * W];
uint16_t *linea = lineas;
uint32_t mem_app[720];
ajustes_t aj;
int8_t seno[256];               /* una vuelta completa */
const app_t *const apps[N_APPS] = {&app_menu, &app_tama, &app_acuario, &app_planta, &app_lava, &app_reloj, &app_pomo, &app_dado, &app_flappy, &app_carta, &app_anim, &app_fondos};
static const app_t *app = &app_menu;
static uint32_t azar_s = 0x1234567;
uint16_t mezcla(uint32_t a, uint32_t b, uint32_t n) { return mez(a, b, n); }
uint32_t azar(void) { azar_s ^= azar_s << 13; azar_s ^= azar_s >> 17; azar_s ^= azar_s << 5; return azar_s; }
int imagen(uint32_t dir, void *d, uint32_t n) {
    if (!(g.nor & 1)) { nor_leer(g.nor + dir, d, n); return 1; }
    for (uint8_t *p = d; n--;) *p++ = 0x11;
    return 0;
}
/* El grabador puso las imagenes donde encontro lugar: se reconocen por su encabezado */
static void buscar_imagenes(void) {
    uint32_t c[5];
    for (g.nor = 0; g.nor < 0x400000; g.nor += 4096) { nor_leer(g.nor, c, 20); if (c[0] == 0x45425943 && c[4] == NOR_MARCA) return; }
    g.nor = 1;
}

/* El instante exacto de cada toque alimenta el azar: si no, el dado repetiria la misma serie tras cada reinicio */
static void revolver(void) { azar_s ^= ruido() * 2654435761u; if (!azar_s) azar_s = 1; azar(); }
uint16_t arco(uint32_t i) { uint32_t a = i * 4; return RGB((uint32_t)(128 + sn(a)), (uint32_t)(128 + sn(a + 85)), (uint32_t)(128 + sn(a + 170))); }

/* ---------- entradas ---------- */
static int leer(entrada_t *e, int crudo, uint32_t t) {
    if (crudo == e->estado) { e->duda = 0; return 0; }
    if (!e->duda) { e->duda = 1; e->t = t; return 0; }
    if (t - e->t < REBOTE_MS) return 0;
    e->duda = 0; e->estado = (uint8_t)crudo;
    return crudo ? 1 : -1;
}
/* Se llama tambien a mitad de cada dibujo, para no perder toques rapidos */
static void sondear(void) {
    uint32_t t = millis();
    if (leer(&g.eb, boton_crudo(), t) == 1) g.ev_boton = 1;
    int c = leer(&g.et, touch_crudo(), t);
    if (c) revolver();
    if (c == 1) { g.tocando = g.ev_baja = 1; g.t_toque = t; }
    else if (c == -1) { if (g.tocando) { if (t - g.t_toque <= TOQUE_MAX_MS) { g.ev_toque = 1; if (t - g.t_antes < DOBLE_MS) { g.ev_doble = 1; t -= DOBLE_MS; } g.t_antes = t; } else g.ev_medio = 1; } g.tocando = 0; }
    else if (g.tocando && t - g.t_toque >= MANTENER_MS) { g.tocando = 0; g.ev_mantener = 1; }
}
/* ---------- pantalla ---------- */
static void cmd(uint8_t c) { cs(0); dc(0); spi(c); spi_fin(); cs(1); }
static void dato(uint8_t d) { cs(0); dc(1); spi(d); spi_fin(); cs(1); }
static void par(uint8_t c, int a, int b) { cmd(c); cs(0); dc(1); spi(0); spi((uint8_t)a); spi(0); spi((uint8_t)b); spi_fin(); cs(1); }
static void ventana(int x, int y, int w, int h) { par(0x2A, x, x + w - 1); par(0x2B, y, y + h - 1); cmd(0x2C); cs(0); dc(1); }
static void fin(void) { spi_fin(); cs(1); }
/* Letras y numeros de 3x5, un digito octal por fila */
static const uint16_t ABC[] = {
    075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
    025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,055655,044447,
    057755,065555,025552,065644,025563,065655,034216,072222,055557,055552,055775,055255,055222,071247,
};
static FRIA uint32_t glifo(char c) {
    switch (c) {
    case ' ': return 0; case '!': return 022202; case ':': return 02020; case '+': return 02720; case '-': return 0700;
    case '/': return 011244; case '.': return 2; case '?': return 071202; case '%': return 051245; case '#': return 057575;
    }
    return ABC[c <= '9' ? c - '0' : c - 'A' + 10];
}
void texto(int y, int x, int ty, const char *s, uint16_t c, int e) {
    if (y < ty || y >= ty + 5 * e) return;
    int f = 12 - (y - ty) / e * 3;
    for (; *s; s++, x += 4 * e) {
        uint32_t b = glifo(*s) >> f;
        for (int i = 0; i < 3 * e; i++) if ((b >> (2 - i / e) & 1) && (unsigned)(x + i) < W) linea[x + i] = c;
    }
}

void bloque(int y, int x, int ty, int w, int h, uint16_t c) {
    if (y < ty || y >= ty + h) return;
    for (int i = x < 0 ? 0 : x; i < x + w && i < W; i++) linea[i] = c;
}
void icono(int y, int x, int ty, int id, uint16_t c, int e) {
    int f = y - ty; if (f < 0 || f >= 8 * e) return;
    uint32_t b = icono8[id][f / e];
    for (int i = 0; i < 8 * e; i++) if ((b >> (7 - i / e) & 1) && (unsigned)(x + i) < W) linea[x + i] = c;
}
void marco(int y, int x, int ty, int w, int h, uint16_t c) {
    if (y == ty || y == ty + h - 1) bloque(y, x, y, w, 1, c); else { bloque(y, x, ty, 1, h, c); bloque(y, x + w - 1, ty, 1, h, c); }
}
void centrado(int y, int cx, int ty, const char *s, uint16_t c, int e) { if (y >= ty && y < ty + 5 * e) texto(y, cx - (largo(s) * 4 - 1) * e / 2, ty, s, c, e); }
char *entero(uint32_t n, int cifras) {
    static char d[8]; char *p = d + 7; *p = 0;
    do { *--p = (char)('0' + n % 10); n /= 10; } while ((n || d + 7 - p < cifras) && p > d);
    return p;
}
void numero_fila(int x, int w, int d, int fila, uint16_t c) {
    if ((unsigned)fila > 43) return;
    const uint8_t *f = numero[d][fila]; uint32_t u = 0, du = 28 * 256 / (uint32_t)w;
    for (int i = 0; i < w; i++, u += du) {
        uint32_t k = u >> 8, v = f[k >> 2] >> (6 - 2 * (k & 3)) & 3;
        if (v && (unsigned)(x + i) < W) linea[x + i] = v == 3 ? c : mezcla(linea[x + i], c, v * 11);
    }
}

/* ---------- formas ---------- */
int circulo(uint32_t t) { return circ[t > 33 ? 33 : t]; }
uint32_t raiz(uint32_t n) { uint32_t r = 0, b = 1u << 30; while (b > n) b >>= 2; for (; b; b >>= 2) { if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1; } return r; }
/* Una elipse girada es una elipse derecha inclinada: por renglon basta su centro y su ancho */
void forma(forma_t *f, int x, int y, int a, int b, uint32_t ang, uint16_t c, int modo) {
    int s = sn(ang), k = cs_(ang); if (a < 4) a = 4; if (b < 4) b = 4;
    uint32_t h2 = ((uint32_t)(a * a) * (uint32_t)(s * s) >> 14) + ((uint32_t)(b * b) * (uint32_t)(k * k) >> 14), h = raiz(h2);
    if (h < 8) { h = 8; h2 = 64; }
    int q = ((a * a - b * b) >> 4) * (s * k >> 6) / (int)(h2 < 16 ? 1 : h2 >> 4);        /* 256ths */
    f->x = (int16_t)x; f->y = (int16_t)y; f->k = (int16_t)q; f->w = (uint16_t)((uint32_t)(a * b) / h); f->inv = (uint16_t)(65535 / h);
    f->c = c; f->modo = (uint8_t)modo; h = (h >> 4) + 1; f->h = (uint8_t)(h > 255 ? 255 : h);
}
RAPIDA void formas_linea(const forma_t *f, int n, int y) {
    for (; n--; f++) {
        int d = y - (f->y >> 4); if (d > f->h || d < -f->h) continue;
        d = y * 16 + 8 - f->y;
        uint32_t t = (uint32_t)(d < 0 ? -d : d) * f->inv >> 11; if (t > 31) continue;
        int m = f->w * circ[t] >> 8, x = f->x + (f->k * d >> 8), a = (x - m + 8) >> 4, b = (x + m + 8) >> 4;
        if (b <= a) b = a + 1;
        int med = x >> 4, q = (b - a) >> 2; uint16_t c = f->c;
        int i = a < 0 ? 0 : a, e = b > W ? W : b;
        if (f->modo == PLANA) for (; i < e; i++) linea[i] = c;
        else if (f->modo == VIDRIO) for (; i < e; i++) linea[i] = mezcla(linea[i], c, i == a || i == b - 1 ? 18 : 7);
        else {
            uint16_t cl = mezcla(c, 0xFFFF, d < 0 ? 9 : 4), os = mezcla(c, 0x0841, d > 0 ? 13 : 8);
            if (f->modo == HOJA) for (; i < e; i++) linea[i] = i == med ? os : i < med ? cl : c;
            else for (; i < e; i++) linea[i] = i < a + q ? cl : i >= b - q ? os : c;
        }
    }
}
void part_nueva(part_t *p, int n, int x, int y, int fuerza, uint16_t c, int tam) {
    for (; n--; p++) {
        uint32_t a = azar(); int v = fuerza / 3 + (int)((a >> 8 & 255) * (uint32_t)fuerza >> 8);
        p->x = (int16_t)(x * 16); p->y = (int16_t)(y * 16); p->vx = (int16_t)(cs_(a) * v >> 7); p->vy = (int16_t)(sn(a) * v >> 7);
        p->vida = (uint8_t)(150 + (a >> 16) % 100); p->tam = (uint8_t)tam; p->c = c;
    }
}
void part_mover(part_t *p, int n, int dt, int gravedad) {
    for (; n--; p++) if (p->vida) {
        p->x = (int16_t)(p->x + p->vx * dt / 62); p->y = (int16_t)(p->y + p->vy * dt / 62); p->vy = (int16_t)(p->vy + gravedad * dt / 1000);
        int v = p->vida - dt / 6; p->vida = (uint8_t)(v < 0 || p->y > 140 * 16 || p->x < -100 || p->x > 2700 ? 0 : v);
    }
}
void part_linea(const part_t *p, int n, int y) {
    for (; n--; p++) if (p->vida) {
        int d = y - (p->y >> 4), t = p->vida < 70 ? 1 : p->tam; if ((unsigned)d >= (unsigned)t) continue;
        for (int i = 0, x = p->x >> 4; i < t; i++, x++) if ((unsigned)x < W) linea[x] = mezcla(linea[x], p->c, p->vida > 128 ? 32 : p->vida >> 2);
    }
}
void resorte(resorte_t *r, int k, int freno, int dt) {
    for (; dt > 0; dt -= 10) { r->v += -r->p * k / 100 - r->v * freno / 100; r->p += r->v / 100; }
}
int largo(const char *s) { int n = 0; while (s[n]) n++; return n; }

/* ---------- pila ---------- */
static uint32_t porcentaje(uint32_t mv, int carga) {
    if (!carga && mv < 3250) return 0;
    const uint8_t *c = carga ? curva_carga : curva_descarga;
    uint32_t v = carga ? CARGA_100 : DESCARGA_100, i = 0;
    while (i < 99 && v >= mv) v -= c[i++];
    return (carga ? 99 : 100) - i;
}
/* bat_estado: 0 pila, 1 cargando, 2 carga completa */
/* Pila de 34x14 con el numero adentro, encima de lo que haya en la linea */
static void bateria_linea(int y) {
    static const uint8_t rayo[12] = {0x0C,0x18,0x38,0x70,0x7E,0x7E,0x0E,0x1C,0x18,0x30,0x20,0};
    uint32_t p = g.bat_pct; uint16_t c = g.bat_estado ? 0x07E0 : p <= 15 ? 0xF800 : p <= 30 ? 0xFFE0 : 0xFFFF;
    uint16_t f = g.bat_estado ? 0x0480 : p <= 15 ? 0xA000 : p <= 30 ? 0x8380 : 0x632C, *l = linea + W - 48;
    char d[4]; int n = 0;
    if (y < 1 || y > 14) return;
    if (p >= 100) d[n++] = '1';
    if (p >= 10) d[n++] = (char)('0' + p / 10 % 10);
    d[n++] = (char)('0' + p % 10); d[n] = 0;
    if (g.bat_estado == 1 && y >= 2 && y < 14) for (int x = 0; x < 8; x++) if (rayo[y - 2] >> (7 - x) & 1) l[x] = c;
    int by = y == 1 || y == 14, lleno = 11 + (int)(p * 32 + 99) / 100;
    for (int x = 10 + by; x < 44 - by; x++) l[x] = by || x == 10 || x == 43 ? c : x < lleno ? f : 0;
    if (y >= 5 && y < 11) l[44] = l[45] = c;
    texto(y, W - 48 + 28 - 4 * n, 3, d, 0xFFFF, 2);
}
/* Mismo calculo que el firmware original: 16 lecturas promediadas, referencia interna y 35 mV menos.
 * Al encender muestra el valor medido; despues avanza de 1 en 1: baja con pila y sube cargando,
 * solo si 3 lecturas seguidas lo confirman, para que el ruido no lo haga ir y venir. */
static void bateria_actualizar(int forzar) {
    uint32_t a, ref, cal; uint8_t e = carga_lista() ? 2 : cargando() ? 1 : 0;
    bateria_leer(&a, &ref, &cal);
    if (cal < 1000 || cal > 2000) cal = 1514;       /* sin calibracion de fabrica: 1.22 V tipicos */
    if (!ref) return;
    uint32_t mv = 3300 * cal / 4095 * a / ref * 2;
    g.bat_mv = mv = mv > 35 ? mv - 35 : 0;
    uint32_t p = e == 2 ? 100 : porcentaje(mv, e), n = g.bat_pct;
    if (forzar || e == 2) { n = p; g.veces = 0; }
    else if (e ? p > n : p < n) { if (++g.veces >= 3) { g.veces = 0; if (e) n++; else n--; } }
    else g.veces = 0;
    if (forzar || n != g.bat_pct || e != g.bat_estado) { g.bat_pct = n; g.bat_estado = e; }
}

/* ---------- principal ---------- */
/* Ayuda al mantener el dedo en las apps: verde = soltar, rojo = se va a apagar */
static void ayuda_linea(int y) {
    if (!app->barra || g.apretado <= TOQUE_MAX_MS || y < 108) return;
    int rojo = g.apretado > 1500;
    const char *s = rojo ? "APAGAR" : g.ayuda;
    bloque(y, 0, 108, W, 20, RGB(20, 18, 36));
    texto(y, (W - largo(s) * 8) / 2, 111, s, 0xFFFF, 2);
    bloque(y, 0, 123, (int)(g.apretado * W / MANTENER_MS), 5, rojo ? RGB(240,50,50) : RGB(60,210,90));
}
/* Al abrir una app explica sus toques unos segundos */
#define PISTA_MS 1900u
static void pista_linea(int y) {
    uint32_t k = g.t_pista / PISTA_MS;
    if (y < 114 || k > 1 || g.apretado > TOQUE_MAX_MS || !app->pista[k]) return;
    for (int x = 0; x < W; x++) linea[x] = mezcla(linea[x], RGB(10, 10, 26), 26);
    if (y == 114) bloque(y, 0, y, W, 1, app->color);
    centrado(y, W / 2, 117, app->pista[k], 0xFFFF, 2);
}
static RAPIDA void cuadro(void) {
    ventana(0, 0, W, H);
    for (int y = 0; y < H; y++) {
        if (g.aviso_baja) { bloque(y, 0, 0, W, H, 0); texto(y, 26, 54, "PILA BAJA", RGB(255,70,70), 3); }
        else {
            app->pintar(y); pista_linea(y); ayuda_linea(y);
            if (app != &app_tama && tama_aviso() && (g.reloj >> 9 & 1)) icono(y, 100, 4, I_AVISO, RGB(255,60,60), 1);
        }
        bateria_linea(y);
        for (uint32_t *p = (uint32_t *)(void *)linea, *f = p + W / 2; p < f; p++) { uint32_t v = *p; *p = (v & 0xFF00FF) << 8 | (v >> 8 & 0xFF00FF); }
        /* si el DMA no respondiera, sigue enviando el procesador, mas lento */
        if (!g.sin_dma && dma_enviar(linea, W)) linea = linea == lineas ? lineas + W : lineas;
        else { g.sin_dma = 1; for (int x = 0; x < W; x++) spi2(linea[x]); }
        if (!(y & 7)) sondear();
    }
    if (!g.sin_dma) dma_enviar(0, 0);
    fin();
}
/* Hora y pomodoro: avanzan con el tiempo real, tambien con la pantalla apagada */
static void avanza_reloj(uint32_t d) { g.hora += d; while (g.hora >= 86400000u) g.hora -= 86400000u; pomo_tiempo(d); }
static void tiempo(void) { static uint32_t ant; uint32_t t = millis(), d = t - ant; ant = t; avanza_reloj(d); }
/* El reloj de bajo consumo del chip puede ir hasta 10 % rapido o lento. Al apagar se compara 4 s contra
 * el reloj principal y con esa proporcion (1/32768) se corrige lo que mida mientras duerme. */
#define MEDIR_MS 4000u
static uint32_t prop, t_medir;
static void dormir_contando(void) {
    if (!prop) { uint32_t r = rtc_ms(), m = millis() - t_medir; prop = r * 32u < m * 20u || r * 32u > m * 45u ? 0 : r * 4096u / m * 8u; }
    uint32_t f = pomo_falta(), a = prop && f ? (f / 1000 + 1) * (prop >> 3) / 4096 + 1 : 0;
    tiempo();
    int ok = prop && rtc_cero();
    dormir(ok ? a : 0);
    if (ok) { uint32_t r = rtc_ms(); avanza_reloj(r / prop * 32768u + (r % prop) * 32768u / prop); } else g.sin_rtc = 1;
}
static void sin_eventos(void) { g.ev_baja = g.ev_toque = g.ev_doble = g.ev_medio = g.ev_mantener = g.ev_boton = 0; }
static void guardar(void) { tama_guardar(); registro_guardar(1, (const uint16_t *)(const void *)&aj); }
static void ir(int i) {
    if (i != A_MENU || app != &app_menu) guardar();
    g.ayuda = i ? "SUELTA PARA SALIR" : "SUELTA PARA ABRIR"; g.t_pista = 0;
    app = apps[i]; app->abrir(); sin_eventos(); app->avanzar(0);
}
static void apagar(void) {
    luz(0); cmd(0x28); ms(10); cmd(0x10); ms(120); g.encendida = 0;
    guardar();
}
static void pila_baja(void) { g.aviso_baja = 1; g.bat_pct = 0; cuadro(); cmd(0x29); luz(1); ms(2500); apagar(); g.aviso_baja = 0; }
static void encender(void) {
    cmd(0x11); ms(120); g.baja = 0; bateria_actualizar(1); g.t_bat = g.t_ant = millis(); g.apretado = 0;
    if (!g.bat_estado && g.bat_mv < PILA_VACIA_MV) { pila_baja(); return; }
    sin_eventos(); app->avanzar(0); cuadro(); cmd(0x29); ms(10); luz(1); g.encendida = 1;
}
static void arranque(void) {
    placa_init(); entradas_init(); bateria_init();
    cs(1); rst(1); ms(5); rst(0); ms(10); rst(1); ms(35);
    cmd(0x11); ms(120);
    for (unsigned i = 0; i < sizeof lcd_init / sizeof lcd_init[0]; i++) {
        cmd(lcd_init[i][0]);
        if (lcd_init[i][2] < 128) dato(lcd_init[i][1]);
        if (lcd_init[i][2] & 127) ms((lcd_init[i][2] & 127) * 5u);
    }
    cmd(0x36); dato(ORIENTACION);
    spi_rapido(); dma_init(); nor_init(); buscar_imagenes();
}
int main(void) {
    arranque();
    for (int i = 0; i < 128; i++) { seno[i] = (int8_t)(i * (128 - i) * 127 / 4096); seno[i + 128] = (int8_t)-seno[i]; }
    tama_cargar();
    if (!registro_cargar(1, (uint16_t *)(void *)&aj)) for (int i = 0; i < 6; i++) { aj.crece[i] = 45; aj.agua[i] = 70; }
    g.ayuda = "SUELTA PARA ABRIR";
    app->abrir();
    encender();
    uint32_t quieto = millis();
    while (seguir()) {
        uint32_t t0 = millis();
        sondear(); tiempo();
        if (g.llamar) { g.llamar = 0; if (!g.encendida) encender(); if (g.encendida) ir(A_POMO); quieto = millis(); }
        if (g.ev_mantener || g.ev_boton) { if (g.encendida) { apagar(); prop = 0; rtc_cero(); t_medir = millis(); } else encender(); sin_eventos(); quieto = millis(); }
        if (!g.encendida) {
            /* apagada: el chip se duerme y despierta con el touch o el boton */
            g.ev_baja = g.ev_toque = g.ev_doble = g.ev_medio = 0;
            if (touch_crudo() || boton_crudo()) quieto = millis();
            else if (millis() - quieto > (prop ? 100u : MEDIR_MS)) { dormir_contando(); quieto = millis(); }
            continue;
        }
        if (t0 - g.t_bat >= BAT_MS) {
            g.t_bat = t0; bateria_actualizar(0);
            if (g.bat_estado || g.bat_mv >= PILA_VACIA_MV) g.baja = 0;
            else if (++g.baja >= 3) { pila_baja(); prop = 0; rtc_cero(); t_medir = quieto = millis(); continue; }
        }
        uint32_t t = millis(), dt = t - g.t_ant; g.t_ant = t;
        if (dt > 100) dt = 100;
        g.reloj += dt; g.t_seg += dt; g.t_guardar += dt; g.t_pista += dt;
        if (g.t_seg >= 1000) { g.t_seg -= 1000; tama_segundo(); planta_segundo(); }
        if (g.t_guardar >= GUARDAR_MS) { g.t_guardar = 0; guardar(); }
        g.apretado = g.tocando ? millis() - g.t_toque : 0;
        int r = app->avanzar(dt);
        g.ev_baja = g.ev_toque = g.ev_doble = g.ev_medio = 0;
        if (r) ir(r - 1);
        cuadro();
        t = millis() - t; if (t > g.max_cuadro_ms) g.max_cuadro_ms = t;
        while (millis() - t0 < app->cuadro_ms) sondear();
    }
    return 0;
}
