# Pruebas previas

Los experimentos, en el orden en que se hicieron. **Todos corren desde la RAM**: no tocan la flash, y al quitar la pila vuelve el firmware que tenga la placa. Se conservan como historia; el firmware final está en [`../firmware`](../firmware).

| # | Carpeta | Qué demostró |
|---|---|---|
| 1 | `pantalla_ram` | Los pines, la secuencia de arranque y la resolución real (128×160) |
| 2 | `fps_ram` | Orientación horizontal y velocidad: 78 cuadros por segundo enviando 160×120 |
| 3 | `botones_ram` | Toque corto para cambiar, toque de 2 s para encender y apagar |
| 4 | `animaciones_ram` | Dibujar línea por línea, sin guardar un cuadro completo |
| 5 | `bateria_ram` | Porcentaje de la pila con las curvas del firmware original |
| 6 | `tama_acuario_ram` | Primer tamagotchi y primer acuario |

Se cargan con el guion `.gdb` de cada carpeta y su `.elf`, ejecutando GDB dentro de esa carpeta. Los `.elf` no se incluyen. Solo la última trae `compilar.sh`; de las demás se conserva el código y su `ram.ld`.
