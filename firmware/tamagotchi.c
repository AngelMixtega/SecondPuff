/* Tamagotchi. Toque corto = siguiente; mantener ~1 s y soltar = aceptar; pasar de la ultima opcion = cancelar.
 * El tiempo corre en cualquier app mientras la pantalla este encendida. Se guarda en la flash. */
#include "base.h"
#include "placa.h"
#include "dibujos.h"
#define PISO 80
#define MENU 102
#define SALIR 7
#define NADA 8
#define DIA_S 900               /* un dia (1 anio de edad) dura 15 min: 12 despierto y 3 dormido */
#define DESPIERTO_S 720

enum { HUEVO, BEBE, NINO, JOVEN, BUENO, MALO, MUERTO };
enum { CASA, COMIDA, ESTADO, JUEGO };
enum { QUIETO, COME, FELIZ, NIEGA, LIMPIA, CURA, REGANO, CRECE };
/* Todo lo que es la mascota; visible desde GDB */
struct { uint8_t etapa, hambre, feliz, educa, caca, enfermo, dormido, luz, mimo, errores, dulces, edad, peso, motivo;
    uint16_t vida, dia, t_hambre, t_feliz, t_caca, t_mal, t_llama;       /* hasta aqui se guarda */
    uint8_t modo, sel, op, accion, comio, g_n, g_ok, g_golpe;
    uint32_t t_acc, t_sel, reloj; int32_t g_x, g_y, g_v; const char *aviso, *arriba; char num[8]; } m __attribute__((used));
/* cada cuantos segundos baja la comida, la alegria y ensucia; huevo, bebe, nino, joven, bueno, malo */
static const uint8_t c_hambre[] = {0,45,100,130,160,120}, c_feliz[] = {0,55,120,150,180,130}, c_caca[] = {0,90,200,240,250,220};
static const uint16_t crece[] = {12, 120, 600, 1500};

static void __attribute__((noinline)) hacer(int a, const char *t) { m.accion = (uint8_t)a; m.aviso = t; m.t_acc = m.reloj; }
static void nacer(void) {
    for (unsigned i = 0; i < sizeof m; i++) ((uint8_t *)&m)[i] = 0;
    m.luz = 1; m.hambre = m.feliz = 2; m.peso = 5; m.modo = CASA; m.sel = NADA;
}
void tama_segundo(void) {                 /* un segundo de vida */
    int e = m.etapa;
    if (e == MUERTO) return;
    m.vida++;
    if (e < BUENO && m.vida >= crece[e]) {
        m.etapa = (uint8_t)(e == JOVEN && (m.errores > 3 || m.educa < 2) ? MALO : e + 1);
        hacer(CRECE, e == HUEVO ? "HOLA!" : "CRECIO!"); return;
    }
    if (e == HUEVO) return;
    if (++m.dia >= DIA_S) { m.dia = 0; m.dormido = 0; m.luz = 1; m.edad++; }
    if (m.dia == DESPIERTO_S) { m.dormido = 1; m.mimo = 0; if (m.modo == JUEGO) m.modo = CASA; }
    if (!m.dormido) {
        if (++m.t_hambre >= c_hambre[e]) { m.t_hambre = 0; if (m.hambre) m.hambre--; }
        if (++m.t_feliz >= c_feliz[e]) { m.t_feliz = 0; if (m.feliz) m.feliz--; }
        if (++m.t_caca >= c_caca[e]) { m.t_caca = 0; if (m.caca < 4) m.caca++; if (m.caca > 2 && !m.enfermo) m.enfermo = 2; }
        if (m.mimo) m.mimo--;
        else if (e > BEBE && !m.motivo && azar() % 200 == 0) m.mimo = 40;  /* llama sin necesitar nada: hay que educar */
    }
    m.motivo = m.enfermo ? 1 : m.dormido ? m.luz : !m.hambre || !m.feliz;
    if (!m.motivo) m.t_llama = 0; else if (++m.t_llama == 90) m.errores++;   /* llamada sin atender */
    if (m.enfermo || !m.hambre) m.t_mal++; else m.t_mal = 0;
    if (m.t_mal > 900 || m.edad >= (e == BUENO ? 20 : 12)) { m.etapa = MUERTO; m.luz = 1; m.modo = CASA; m.sel = NADA; m.accion = QUIETO; }
}

/* ---------- juego: saltar cactus ---------- */
static void juego(int dt) {
    if (g.ev_baja && !m.g_y) m.g_v = 200;
    m.g_y += m.g_v * dt; m.g_v -= 600 * dt / 1000;
    if (m.g_y <= 0) { m.g_y = 0; m.g_v = 0; }
    m.g_x -= (95 + m.g_n * 14) * dt;
    int x = m.g_x / 1000;
    if (x < 42 && x > 14 && m.g_y < 11000 && !m.g_golpe) m.g_golpe = 1;
    if (x < -16) { m.g_ok = (uint8_t)(m.g_ok + !m.g_golpe); m.g_golpe = 0; m.g_x = (170 + (int)(azar() % 50)) * 1000; m.g_n++; }
    if (m.g_n == 5) {
        m.modo = CASA;
        if (m.peso > 3) m.peso--;
        if (m.g_ok > 2) { if (m.feliz < 4) m.feliz++; hacer(FELIZ, "GANASTE!"); } else hacer(NIEGA, "PERDISTE");
    }
}
static void aceptar(void) {               /* SALIR ya se atendio antes */
    if (m.etapa == MUERTO) { nacer(); return; }
    if (m.etapa == HUEVO) return;
    if (m.modo == ESTADO) { m.modo = CASA; return; }
    int no = m.dormido || m.enfermo;
    if (m.modo == COMIDA) {
        m.modo = CASA; if (m.op == 2) return;
        if (!m.op && m.hambre > 3) { hacer(NIEGA, "ESTOY LLENO"); return; }
        m.comio = m.op ? I_DULCE : I_ARROZ; hacer(COME, "NAM NAM");
        if (!m.op) { m.hambre++; m.peso++; }
        else { if (m.feliz < 4) m.feliz++; m.peso += 2; if (++m.dulces > 5) { m.dulces = 0; m.enfermo = 1; } }
        return;
    }
    switch (m.sel) {
    case 0: if (no) hacer(NIEGA, "NO QUIERE"); else { m.modo = COMIDA; m.op = 0; } break;
    case 1: m.luz = !m.luz; break;
    case 2: if (no) hacer(NIEGA, "NO QUIERE"); else { m.modo = JUEGO; m.g_n = m.g_ok = m.g_golpe = 0; m.g_y = m.g_v = 0; m.g_x = 200000; } break;
    case 3: if (m.enfermo) { m.enfermo--; hacer(CURA, m.enfermo ? "OTRA DOSIS" : "CURADO!"); } else hacer(NIEGA, "ESTOY SANO"); break;
    case 4: if (m.caca) { m.caca = 0; hacer(LIMPIA, "LIMPIO!"); } else hacer(NIEGA, "YA ESTA LIMPIO"); break;
    case 5: m.modo = ESTADO; break;
    case 6: if (m.mimo) { m.mimo = 0; if (m.educa < 4) m.educa++; hacer(REGANO, "APRENDIO!"); } else { if (m.feliz) m.feliz--; hacer(NIEGA, "NO HIZO NADA"); } break;
    default: if (!no) hacer(FELIZ, "TE QUIERE"); return;     /* sin opcion elegida: caricia */
    }
    m.sel = NADA;
}
static const char *numero(const char *t, uint32_t n) {     /* t mide 5 letras */
    for (int i = 0; i < 5; i++) m.num[i] = t[i];
    m.num[5] = (char)('0' + n / 10); m.num[6] = (char)('0' + n % 10); return m.num;
}
static const char *rotulo(void) {
    static const char *const M[] = {"COMER", "LUZ", "JUGAR", "CURAR", "LIMPIAR", "ESTADO", "EDUCAR", "SALIR"};
    static const char *const O[] = {"ARROZ", "DULCE", "VOLVER"};
    if (m.accion) return m.aviso;
    if (m.modo == JUEGO) return numero("BIEN ", m.g_ok);
    if (m.modo == COMIDA) return O[m.op];
    if (m.modo == ESTADO) return "ESTADO";
    if (m.sel != NADA) return M[m.sel];
    if (m.etapa == HUEVO) return "YA CASI NACE";
    if (m.etapa != MUERTO) {
        if (m.dormido) return m.luz ? "APAGA LA LUZ" : "DORMIDO";
        if (m.enfermo) return "ENFERMO";
        if (!m.hambre) return "TENGO HAMBRE";
        if (!m.feliz) return "ABURRIDO";
        if (m.caca > 1) return "LIMPIAME";
        if (m.mimo) return "HAZME CASO";
    }
    return numero("EDAD ", m.edad);
}
static int avanzar(uint32_t dt) {
    m.reloj += dt;
    if (m.accion && m.reloj - m.t_acc > 1800) m.accion = QUIETO;
    if (m.modo == JUEGO) juego((int)dt);
    else if (!m.accion) {
        if (g.ev_toque) {
            m.t_sel = m.reloj;
            if (m.modo == COMIDA) m.op = (uint8_t)(m.op < 2 ? m.op + 1 : 0);
            else if (m.modo == ESTADO) m.modo = CASA;
            else if (m.etapa != HUEVO && m.etapa != MUERTO) m.sel = (uint8_t)(m.sel == NADA ? 0 : m.sel + 1);
            else m.sel = m.sel == NADA ? SALIR : NADA;
        }
        if (g.ev_medio) { m.t_sel = m.reloj; if (m.modo == CASA && m.sel == SALIR) { m.sel = NADA; return 1; } aceptar(); }
        if (m.reloj - m.t_sel > 8000 && !g.tocando) { m.sel = NADA; m.modo = CASA; }
    }
    m.arriba = g.apretado > 1500 ? "APAGAR" : g.apretado > TOQUE_MAX_MS && m.modo != JUEGO ? "SUELTA OK" : rotulo();
    return 0;
}

/* ---------- dibujo ---------- */
static uint16_t oscuro(uint32_t c) { return (uint16_t)((c >> 2 & 0x39E7) & ~0x0020u); }
/* decorado: x, y, ancho, alto (en pixeles) y color; cada escena es un tramo de la tabla */
typedef struct { uint8_t x, y, w, h; uint16_t c; } caja_t;
#define BLANCO 0xFFFF
static const caja_t caja[] = {
    /* 0: casa */ {0,PISO-3,160,3,BLANCO}, {10,24,36,32,BLANCO}, {112,28,32,24,RGB(170,110,60)}, {115,31,26,18,RGB(255,200,210)},
    /* 4: dia */ {13,27,30,26,RGB(120,200,250)}, {17,38,14,4,BLANCO}, {27,27,2,26,BLANCO},
    /* 7: noche */ {13,27,30,26,RGB(24,28,80)}, {32,31,6,6,RGB(255,250,200)}, {18,34,1,1,BLANCO}, {24,44,1,1,BLANCO}, {27,27,2,26,BLANCO},
    /* 12: juego */ {0,16,160,72,RGB(130,205,240)}, {0,88,160,14,RGB(222,190,120)}, {0,88,160,2,RGB(150,120,70)},
    /* 15: menus */ {0,16,160,86,RGB(24,22,44)},
    /* 16: barras */ {0,0,160,16,RGB(38,34,66)}, {0,MENU,160,26,RGB(38,34,66)}, {0,MENU,160,1,RGB(96,86,150)}};
static void cajas(int y, int de, int a) { for (; de < a; de++) bloque(y, caja[de].x, caja[de].y, caja[de].w, caja[de].h, caja[de].c); }
/* cuerpo y detalle de cada personaje */
static const uint16_t tinte[][2] = {
    {RGB(255,244,214), RGB(110,200,120)}, {RGB(255,255,255), RGB(255,160,180)}, {RGB(255,214,70), RGB(255,130,110)}, {RGB(90,210,220), RGB(255,240,200)},
    {RGB(255,150,190), RGB(255,240,245)}, {RGB(150,110,210), RGB(150,220,90)}, {RGB(150,155,165), RGB(90,95,105)}};
static const uint8_t ojo_y[] = {0, 10, 6, 6, 6, 6};
/* cara: bit 0 ojos cerrados, bit 1 boca abierta, bit 2 enojado */
static void personaje(int y, int x, int ty, int e, int cara) {
    int id = m.etapa, f = y - ty; if (f < 0 || f >= 16 * e) return;
    f /= e;
    uint32_t b = figura[id][f]; uint16_t borde = RGB(40,32,48), cuerpo = m.enfermo && id != MUERTO ? RGB(170,205,140) : tinte[id][0];
    int q = f - ojo_y[id];
    for (int i = 0; i < 16; i++) {
        int j = i < 8 ? i : 15 - i; uint32_t v = b >> (14 - 2 * j) & 3; if (!v) continue;
        uint16_t k = v == 1 ? borde : v == 2 ? cuerpo : tinte[id][1];
        if (id && id != MUERTO) {
            if (j == 5 && (q == 1 || (q == 0 && !(cara & 1)))) k = borde;
            if (j == 4 && q == 1 && (cara & 1)) k = borde;
            if ((cara & 4) && q == -1 && j == 5) k = borde;
            if (j == 7 && (q == 3 || (q == 4 && (cara & 2)))) k = cara & 2 ? RGB(220,60,70) : borde;
        }
        for (int n = 0, X = x + i * e; n < e; n++, X++) if ((unsigned)X < W) linea[X] = k;
    }
}
static void corazones(int y, int ty, int n) { for (int i = 0; i < 4; i++) icono(y, 90 + i * 17, ty, I_CORAZON, i < n ? RGB(240,60,80) : RGB(70,60,90), 2); }
static void pintar(int y) {
    int t = (int)(m.reloj >> 7), paso = t & 3;
    if (y < 16) { cajas(y, 16, 17); texto(y, 4, 3, m.arriba, RGB(255,236,150), 2); return; }
    if (y >= MENU) {
        cajas(y, 17, 19);
        if (m.sel < NADA) bloque(y, m.sel * 18, MENU + 3, 18, 21, RGB(255,214,70));
        for (int i = 0; i < 8; i++) icono(y, i * 18 + 1, MENU + 6, i < 7 ? i : I_VOLVER, i == m.sel ? RGB(38,34,66) : RGB(170,165,205), 2);
        icono(y, 145, MENU + 6, I_AVISO, (m.motivo || m.mimo) && m.etapa != MUERTO && t & 4 ? RGB(255,70,70) : RGB(66,60,100), 2);
    } else if (m.modo == ESTADO || m.modo == COMIDA) {
        cajas(y, 15, 16);
        if (m.modo == COMIDA) for (int i = 0; i < 3; i++) {
            int x = 10 + i * 50;
            bloque(y, x, 38, 40, 40, i == m.op ? RGB(255,214,70) : RGB(60,54,96));
            icono(y, x + 8, 46, I_ARROZ + i, i == m.op ? RGB(38,34,66) : RGB(200,196,225), 3);
        } else {
            texto(y, 6, 23, "HAMBRE", 0xFFFF, 2); corazones(y, 20, m.hambre);
            texto(y, 6, 42, "ALEGRIA", 0xFFFF, 2); corazones(y, 39, m.feliz);
            texto(y, 6, 61, "EDUCADO", 0xFFFF, 2); corazones(y, 58, m.educa);
            texto(y, 6, 82, numero("EDAD ", m.edad), RGB(255,236,150), 2); texto(y, 86, 82, numero("PESO ", m.peso), RGB(255,236,150), 2);
        }
    } else if (m.modo == JUEGO) {
        cajas(y, 12, 15);
        icono(y, m.g_x / 1000, 73, I_CACTUS, RGB(40,130,60), 2);
        personaje(y, 14, 57 - m.g_y / 1000, 2, m.g_golpe ? 5 : m.g_y ? 2 : 0);
    } else {                                /* la casa */
        int noche = m.dormido, a = m.accion, ta = (int)(m.reloj - m.t_acc);
        for (int x = 0; x < W; x++) linea[x] = y >= PISO ? !(y & 7) || !((x + (y >> 3) * 21) & 31) ? RGB(150,98,60) : RGB(190,130,80) : x & 8 ? RGB(250,226,190) : RGB(244,214,176);
        cajas(y, 0, 4); cajas(y, noche ? 7 : 4, noche ? 12 : 7); icono(y, 120, 32, I_CORAZON, RGB(240,60,80), 2);
        int e = 4, x = 48, ty = PISO + 14 - 64, cara = 0;
        if (m.etapa == HUEVO) { if ((t & 15) > 11) x += paso & 1 ? 3 : -3; }
        else if (m.etapa == MUERTO) {}
        else if (noche) { cara = 1; if ((t & 7) < 4) ty++; }
        else if (a == COME) cara = ta / 200 & 1 ? 2 : 0;
        else if (a == FELIZ || a == CRECE) { cara = 2; ty -= ta / 150 & 1 ? 8 : 0; }
        else if (a == NIEGA) { cara = 5; x += ta / 120 & 1 ? 4 : -4; }
        else if (a == REGANO) { cara = 1; ty += 2; }
        else if (m.enfermo) { cara = 1; }
        else { int s = (int)(m.reloj >> 6 & 127); x += (s < 64 ? s : 127 - s) - 36; ty -= paso == 1 ? 3 : 0; cara = (t & 31) == 0 ? 1 : m.mimo || !m.hambre || !m.feliz ? (t & 4 ? 6 : 4) : 0; }
        bloque(y, x + 10, PISO + 13, 44, 3, RGB(130,84,50));        /* sombra */
        personaje(y, x, ty, e, cara);
        if (a == CRECE && ta < 900 && (ta / 100 & 1)) for (int i = 0; i < W; i++) linea[i] = 0xFFFF;
        for (int i = 0; i < m.caca; i++) icono(y, 142 - i * 17, PISO + 4 - (i & 1) * 4, I_CACA, RGB(110,66,30), 2);
        if (m.enfermo) icono(y, x + 56, 30 + (t & 4) / 2, I_CRANEO, RGB(90,60,120), 2);
        if (a == COME && ta < 1300) { icono(y, 26, PISO - 14, m.comio, m.comio == I_ARROZ ? RGB(70,120,70) : RGB(240,70,130), 3); if (ta > 600) bloque(y, 38, PISO - 14, 12, 14, RGB(250,226,190)); }
        if (a == FELIZ) for (int i = 0; i < 3; i++) icono(y, 38 + i * 36, 62 - ta / 40 + (i & 1) * 10, I_CORAZON, RGB(240,60,80), 2);
        if (a >= LIMPIA && a <= REGANO) icono(y, 24, 44 + paso, a == LIMPIA ? I_GOTA : a == CURA ? I_CRUZ : I_VOZ, a == CURA ? RGB(230,50,60) : RGB(60,120,220), 3);
        if (!m.luz) for (int i = 0; i < W; i++) linea[i] = oscuro(linea[i]);
        if (noche) texto(y, 104, 44 - paso * 2, "Z Z", 0xFFFF, 2);
    }
    /* barra que se llena al mantener: amarilla, verde = ya puedes soltar, roja = se va a apagar */
    if (g.apretado > 200) bloque(y, 0, MENU - 5, (int)(g.apretado * W / MANTENER_MS), 5, g.apretado > 1500 ? RGB(240,50,50) : g.apretado > TOQUE_MAX_MS ? RGB(60,210,90) : RGB(255,214,70));
}
static void abrir(void) { m.modo = CASA; m.sel = NADA; m.accion = QUIETO; }
int tama_aviso(void) { return (m.motivo || m.mimo) && m.etapa != MUERTO; }
static void tarjeta(int y, uint32_t t) {
    if (y < 0) return;
    for (int i = 0; i < TW; i++) linea[i] = y > 50 ? RGB(190,130,80) : i & 8 ? RGB(250,226,190) : RGB(244,214,176);
    personaje(y, 22, 9 - ((t >> 8 & 3) == 1 ? 3 : 0), 3, m.dormido ? 1 : (t >> 7 & 31) == 0);
}
const app_t app_tama = {"TAMAGOTCHI", abrir, avanzar, pintar, tarjeta, 40, 0, RGB(255,190,90), {0, 0}};

/* ---------- guardado ---------- */
_Static_assert(__builtin_offsetof(__typeof__(m), modo) == 28, "cambio el tamano de lo guardado");
void tama_cargar(void) { nacer(); if (registro_cargar(0, (uint16_t *)(void *)&m) && m.etapa > MUERTO) nacer(); }
void tama_guardar(void) { registro_guardar(0, (const uint16_t *)(const void *)&m); }
