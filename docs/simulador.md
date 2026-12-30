# Simulador

`simulador/sim.c` ejecuta el **mismo binario** que se graba en la placa. Imita el Cortex-M0, la pantalla, el DMA, el táctil, la pila, el RTC, el modo STOP, la flash interna y la memoria externa.

Necesita `gcc` para tu computadora, además de Python con `pillow`. Compila primero el firmware.

```sh
python simulador/probar_firmware.py   # todas las apps, reposo, alarma, pila baja, fallas
python simulador/probar_grabador.py   # grabación completa con GDB real contra un chip falso
python simulador/capturas.py          # genera los GIF de esta documentación
```

## Qué detecta

Se detiene o cuenta un error ante lo que en la placa sería una falla difícil de encontrar: accesos desalineados, dos chips activos en el bus, bytes SPI perdidos, escribir en flash sin borrar, configurar mal el DMA o pasarse de la pantalla. También informa los cuadros por segundo y cuánta pila de ejecución se usó.

## Pruebas del grabador

| Caso | Qué se comprueba |
|---|---|
| Memoria externa llena | Respaldo exacto antes de escribir, y el resto intacto |
| Con un hueco | Usa el hueco y no toca lo demás |
| Grabación a medias | Continúa en la misma zona |
| Memoria de 1 MB | Se adapta al tamaño |
| Sin respuesta | Se detiene sin tocar nada |

En todos se revisa además que la mascota y los ajustes no cambien.

## Límites

Es una aproximación. Los tiempos de cada instrucción son estimados y no simula ruido eléctrico, temperatura ni el aspecto real de la pantalla. Que pase aquí no sustituye probar en la placa.
