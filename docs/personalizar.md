# Personalizar

## Poner tus fotos

1. Guarda en `firmware/imagenes/` de una a cinco fotos llamadas `fondo1.png` a `fondo5.png`.
2. Opcional: para recortar bordes, crea `firmware/imagenes/recortes.json` con las esquinas en pixeles:

   ```json
   { "4": [6, 6, 729, 486] }
   ```

3. Genera las imágenes y compila:

   ```sh
   cd firmware
   python imagenes.py
   sh compilar.sh
   ```

4. [Graba con `grabar.gdb`](grabar.md#3-grabar). Solo se escriben los bloques que cambiaron.

El generador reduce cada foto, elige sus 256 mejores colores y agrega tramado para suavizar los degradados. Si las cinco no caben, recorta los bordes de las más grandes. `python imagenes.py vista.png` crea además una hoja para revisar el resultado.

## Crear una app

1. Crea `firmware/miapp.c`:

   ```c
   #include "base.h"
   static uint32_t t;
   static void abrir(void) { t = 0; }
   static int avanzar(uint32_t dt) {
       if (g.ev_medio) return 1;            /* volver al menú */
       if (g.ev_toque) t = 0;
       t += dt; return 0;
   }
   static void pintar(int y) {
       bloque(y, 0, 0, W, H, RGB(20, 20, 40));
       centrado(y, 80, 58, entero(t / 1000, 1), 0xFFFF, 4);
   }
   static void tarjeta(int y, uint32_t r) {
       if (y < 0) return;                   /* aviso de cuadro nuevo */
       bloque(y, 0, 0, TW, TH, RGB(20, 20, 40));
       bloque(y, (int)(r / 20 % TW), 26, 8, 8, 0xFFFF);
   }
   const app_t app_miapp = {"MI APP", abrir, avanzar, pintar, tarjeta, 40, 1, RGB(90, 255, 160), {"TOCA: REINICIAR", 0}};
   ```

2. En `base.h`, agrega `A_MIAPP` justo antes de `N_APPS` y `app_miapp` a la lista `extern`.
3. En `base.c`, agrega `&app_miapp` al final de `apps[]`.
4. En `compilar.sh`, agrega `miapp.c` a los archivos.

Reglas para que quepa y vaya fluida:

- Usa `mem_app` como memoria de trabajo; no declares arreglos grandes.
- Evita dividir dentro del ciclo por punto: el Cortex-M0 no tiene división por hardware.
- Marca con `RAPIDA` solo las funciones de dibujo pesadas. Ocupan más flash y quedan unos 2 KB.
- El tipo de letra solo tiene mayúsculas sin acentos, números y algunos signos.
- Si la tarjeta usa `mem_app`, elige un tramo que no usen las vecinas.

## Cambiar otros gráficos

- `dibujos.py`: íconos y personajes de la mascota, a partir de dibujos en texto.
- `tablas.py`: números grandes y cartas.
- `imagenes.py`: nubes, fotos y el archivo final para la memoria externa.
