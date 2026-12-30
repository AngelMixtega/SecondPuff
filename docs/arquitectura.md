# Arquitectura

El reto: una pantalla de 160×128 a 16 bits ocupa **40 KB por cuadro**, y el chip tiene **8 KB de RAM en total**. Casi todas las decisiones salen de ahí.

## Vista general

```mermaid
flowchart TB
  subgraph apps["Apps (una abierta a la vez)"]
    menu.c
    otras["tamagotchi · acuario · planta · lava · reloj<br>pomodoro · dado · flappy · carta · animaciones · fondos"]
  end
  subgraph base["base.c"]
    ent["Entradas y gestos"]
    dib["Texto, formas, partículas, resortes"]
    pila["Pila"]
    pow["Encendido, reposo y hora"]
  end
  reg["registro.c<br>guardado"]
  placa["placa.c<br>reloj, SPI, DMA, ADC, RTC, flash"]
  hw["Chipsea CS32F031"]
  apps --> base
  base --> reg --> placa
  base --> placa --> hw
  hw --- lcd["Pantalla"]
  hw --- nor["Memoria externa<br>fotos, nubes, cartas"]
```

- `placa.c` es lo único que conoce los registros del chip.
- `base.c` contiene el ciclo principal y las herramientas de dibujo.
- Cada app es un archivo que solo usa `base.h`; tres de ellas también usan los datos de `imagenes.h`.
- No hay sistema operativo, memoria dinámica, interrupciones ni punto flotante. Todo usa enteros.

## Qué es una app

```c
typedef struct {
    const char *nombre;
    void (*abrir)(void);
    int (*avanzar)(uint32_t dt);        /* 1 + app a la que ir; 0 = seguir */
    void (*pintar)(int y);              /* llena linea[] con el renglón y */
    void (*tarjeta)(int y, uint32_t t); /* vista previa para el menú */
    uint8_t cuadro_ms, barra;
    uint16_t color;
    const char *pista[2];
} app_t;
```

La lógica (`avanzar`) y el dibujo (`pintar`) están separados. El menú dibuja las tarjetas llamando a `tarjeta` de cada app, así que las vistas previas están vivas y no son imágenes guardadas.

## El ciclo principal

```mermaid
flowchart LR
  A["Leer toque y botón"] --> B["Avanzar hora y pomodoro"] --> C{"¿Encendida?"}
  C -- no --> D["Dormir (STOP)"] --> A
  C -- sí --> E["Medir pila cada 2 s"] --> F["app.avanzar(dt)"] --> G["Dibujar 128 renglones"] --> A
```

## Dibujar sin memoria de pantalla

Se calcula **un renglón a la vez**. Hay dos: mientras el DMA envía uno, el procesador calcula el siguiente.

```mermaid
sequenceDiagram
  participant CPU
  participant A as Renglón A
  participant B as Renglón B
  participant LCD as Pantalla (DMA)
  CPU->>A: dibuja y = 0
  A->>LCD: envía 0 (unos 107 µs)
  CPU->>B: dibuja y = 1 mientras tanto
  B->>LCD: envía 1
  CPU->>A: dibuja y = 2
```

En consecuencia, cada objeto debe poder responder "¿qué parte de ti cae en el renglón *y*?":

- **Formas:** una elipse girada equivale a una derecha inclinada, así que por renglón basta con su centro y su ancho. Con eso están hechas las plantas y el pájaro.
- **Peces:** una silueta de 64 pasos que ondula. El color se calcula por punto según la posición en el cuerpo.
- **Dado y carta:** se recorren los puntos de la pantalla y se calcula a qué punto del objeto girado corresponden.
- **Carta, dado y moneda** rebotan con resortes simulados; chispas y fuegos artificiales son partículas.

Si el DMA no responde, el procesador envía los datos por su cuenta: más lento, pero funciona.

## Mapa de memoria

### RAM: 8 KB

| Uso | Bytes aprox. |
|---|---|
| `mem_app`: memoria de trabajo de la app abierta | 2880 |
| Dos renglones de pantalla | 640 |
| Renglones del menú (tarjetas y nubes) | 1600 |
| Tabla de seno | 256 |
| Mascota, ajustes, estado y variables | 960 |
| Libre para la pila de ejecución (se han medido 440 en uso) | 1850 |

Todas las apps **comparten `mem_app`**, porque solo hay una abierta. En el menú conviven varias tarjetas, y cada una usa un tramo distinto. De ahí salió [el error del pez rayado](bitacora.md#el-pez-rayado).

### Flash interna: 64 KB

| Dirección | Contenido |
|---|---|
| `0x08000000` a `0x0800EFFF` | Programa, 60 KB (59 252 bytes usados) |
| `0x0800F000` a `0x0800F7FF` | Ajustes: récords, plantas, estilo elegido |
| `0x0800F800` a `0x0800FFFF` | Mascota |

Las funciones de borrar y escribir rechazan cualquier dirección menor a `0x0800F000`: el firmware no puede dañarse a sí mismo.

### Memoria externa: una zona de 192 KB

| Contenido | Formato |
|---|---|
| Encabezado `CYBERCORE_FT03` y sello | 64 bytes |
| Nubes del menú | 320×128, 16 colores |
| 5 cartas | 40×56, 16 colores |
| 5 fotos | 256 colores propios de cada una |
| 5 miniaturas | 92×60, 64 colores |

La posición no es fija: el grabador busca dónde cabe y el firmware la localiza al arrancar por su encabezado. El sello es un CRC del contenido; si no coincide con el que espera el programa, se comporta como si no hubiera imágenes en lugar de mostrar basura.

La memoria **comparte el bus SPI con la pantalla**. A mitad de un cuadro, el firmware pausa la pantalla subiendo su CS, lee, y continúa donde se quedó. Como cada lectura espera a que termine el renglón en camino, las nubes se leen de 8 renglones por viaje.

## Entradas

| Gesto | Condición |
|---|---|
| Toque | Menos de 0.6 s |
| Doble toque | Dos en menos de 0.33 s |
| Aceptar o salir | Soltar entre 0.6 s y 2 s |
| Encender o apagar | Mantener 2 s, o el botón físico |

El táctil se consulta cada 8 renglones, no una vez por cuadro, para no perder toques rápidos. Un cambio cuenta solo si dura 25 ms.

## Pila

Se repite el cálculo del firmware original: 16 lecturas promediadas, corregidas con la referencia interna del chip, y dos curvas de voltaje, una al cargar y otra al descargar. El número avanza **de 1 en 1** y solo si tres lecturas seguidas lo confirman, para que no salte.

Es una estimación por voltaje, no un medidor de carga: sirve para orientarse, no es exacta.

## Reposo y hora

Al apagar la pantalla, el chip espera 4 s y entra en modo STOP. Lo despiertan el táctil, el botón o la alarma del Pomodoro.

El reloj de bajo consumo puede ir hasta un 10 % rápido o lento. En esos 4 s se compara contra el reloj principal y se guarda la proporción para corregir lo que mida mientras duerme. En el simulador, el error fue menor de 2 s en 3 horas; en la placa también influye la temperatura y puede haber minutos de desviación al día. **La hora se pierde si se quita la pila.**

## Guardado

Cada zona guarda 64 fichas de 32 bytes, con número de serie y suma de comprobación:

1. Se escribe siempre en la ficha siguiente, no encima de la anterior.
2. Solo se borra una página al volver a empezarla.
3. Al arrancar se usa la ficha válida más reciente.

Así siempre queda una ficha buena aunque se vaya la energía a mitad de una escritura, y la flash se desgasta menos. Si nada cambió, no se escribe.

## El grabador

GDB no reconoce la flash de este chip. `grabador.c` es un programa de 1.7 KB que GDB carga en la **RAM** del chip; recibe bloques de 4 KB, los escribe y los comprueba.

```mermaid
sequenceDiagram
  participant GDB
  participant RAM as grabador.c (RAM del chip)
  participant EXT as Memoria externa
  participant INT as Flash interna
  GDB->>RAM: buscar lugar
  RAM->>EXT: ¿imágenes previas? ¿zona vacía?
  opt No hay zona vacía
    RAM-->>GDB: copia de la zona, a respaldo/
  end
  GDB->>RAM: imágenes en bloques de 4 KB
  RAM->>EXT: escribe solo lo que cambió y comprueba
  GDB->>RAM: sello final
  GDB->>RAM: firmware en bloques de 4 KB
  RAM->>INT: borra, escribe y comprueba
```

El sello se escribe al final: si se corta a la mitad, el firmware no toma las imágenes por buenas, y al repetir se continúa en la misma zona sin volver a respaldarla.
