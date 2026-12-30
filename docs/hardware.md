# Hardware

## Seguridad

- La pila **Li-Po** puede incendiarse si se pone en corto. Aísla los cables sueltos y no trabajes sobre metal.
- Las salidas **H1, H2, H3 y H-** alimentaban las resistencias calentadoras. Deben quedar **desconectadas y aisladas**. El firmware mantiene apagados sus transistores (PA2, PA8 y PB8) desde el arranque.
- **No conectes el USB-C de la placa con los cables de datos C y D puestos**: esas líneas también llegan al conector USB-C.
- El programador y la placa solo comparten **tierra y señales**. No unas los 3.3 V de ambos.
- No se encontró un circuito de protección contra descarga en la placa. El firmware se apaga por debajo de 3.25 V, igual que el original, pero no dejes la pila guardada vacía.

## Conexión para programar

La placa se alimenta con su propia pila (B+ conectado). Todo va a 3.3 V.

```mermaid
flowchart LR
  subgraph FT03["Placa FT03 (reverso)"]
    G["Pad G"]
    C["Pads C y D (SWD)"]
    R["Pad R (reset)"]
  end
  subgraph ESP["ESP32 de 30 pines"]
    GND
    D26["D26 = SWCLK"]
    D25["D25 = SWDIO"]
    D27["D27 = reset"]
  end
  G --- GND
  C --- D26
  C --- D25
  R -. "se sostiene a mano" .- D27
  ESP -- "Wi-Fi" --> PC["Computadora con GDB"]
```

Los pads **C** y **D** llevan las dos señales SWD. En esta placa, al soldar **C a D25 y D a D26**, el diagnóstico encontró el reloj (SWCLK) en D26 y los datos (SWDIO) en D25, y así quedó el programador. Si el tuyo no detecta el chip, intercambia esos dos cables.

El reset solo hace falta mientras se programa, así que se puede sostener un cable con la mano y no soldarlo.

## Pines del CS32F031

| Función | Pin | Nota |
|---|---|---|
| Pantalla: reloj, datos | PA5, PA7 | SPI1, modo 3, 24 MHz |
| Pantalla: CS, DC, RST | PA4, PA6, PB1 | |
| Pantalla: luz | PA12 | Enciende en bajo |
| Memoria externa: CLK, DO, DI | PB3, PB4, PB5 | También SPI1 |
| Memoria externa: CS | PA15 | |
| Táctil (TTP223) | PA10 | Alto al tocar |
| Botón | PB2 | Bajo al presionar |
| Medir pila | PA0 | Mitad del voltaje, con divisor 10k/10k |
| Conectar el divisor | PA11 | Solo se activa al medir, para no gastar |
| Cargando / carga lista | PA9 / PF0 | Bajo cuando aplica |
| Calentadores | PA2, PA8, PB8 | Siempre en bajo |

Pantalla, cinta de 8 contactos: 1 luz, 2 GND, 3 RST, 4 DC, 5 datos, 6 reloj, 7 3.3 V, 8 CS.

## Diferencias con un STM32F031

El chip es casi un STM32F0, pero hubo que tomar en cuenta:

- El **DMA** necesita elegir la función de cada canal en `0x400200A8`. Sin escribir un 3 ahí, el canal 3 no mueve nada hacia SPI1.
- El programador lo ve como desconocido (diseñador `0x43B`, parte `0x471`), así que GDB no sabe grabar su flash. Por eso existe el [grabador propio](arquitectura.md#el-grabador).
- Las páginas de flash son de 1 KB, comprobado en el chip.

La memoria externa de esta placa responde con el identificador `0xC46016` (4 MB). El firmware original acepta varios modelos desde 1 MB, así que la tuya puede ser distinta; el grabador lo detecta.
