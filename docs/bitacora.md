# Bitácora

Cómo se llegó hasta aquí y qué salió mal en el camino.

## Línea de tiempo

Todo ocurrió a finales de diciembre de 2026.

1. **Identificar la placa.** El esquemático de VapeRE dio los pines, y luego se confirmaron en el firmware original.
2. **Construir el programador** con un ESP32 que ya había en casa.
3. **Respaldar** los 64 KB originales. El chip no tenía protección de lectura.
4. **Seis pruebas en RAM**, sin tocar la flash: pantalla, velocidad, táctil, animaciones, pila, y mascota con acuario.
5. **Versión 1** en la flash: menú, mascota, acuario y animaciones.
6. **Versión 2**: 10 apps y el menú de tarjetas Cyber Core.
7. **Versión 3**: imágenes en la memoria externa, app Fondos y nubes en el menú.

## Problemas y soluciones

### El chip no respondía
`SW-DP scan failed!` una y otra vez, sin multímetro para revisar. Se escribió un diagnóstico para el ESP32 que probaba los cables, buscaba los 3.3 V en el pad de reset e intentaba ambas combinaciones de C y D. Resultado: las señales estaban **intercambiadas** y hacía falta **reset** para alcanzar al chip despierto.

### Desoldar la pila cada vez
Era pesado soldar y desoldar B+ para reiniciar la placa. Se agregó el reset en D27, sostenido con la mano, y la pila se quedó conectada.

### GDB no sabía grabar este chip
La sonda no lo reconoce. En vez de modificarla, se hizo un [grabador que corre en la RAM](arquitectura.md#el-grabador) del propio chip.

### El botón físico ya casi no servía
El táctil tomó su lugar: toque corto para cambiar, 2 s para encender y apagar. El botón quedó como alternativa.

### El DMA no movía nada
El chip parece un STM32F0, pero pide elegir la función de cada canal en un registro propio (`0x400200A8`). La pista estaba en el firmware original.

### El programa no cabía
La versión 2 medía 80 KB y el límite era 60 KB. Se optimizó por tamaño, dejando por velocidad solo las funciones de dibujo pesadas, y se comprimieron las cartas.

### El dado podía repetir la misma serie
El generador de azar empezaba siempre igual tras reiniciar. Ahora se mezcla con el instante exacto de cada toque.

### El pez rayado
En la tarjeta del Acuario, el pez salía a veces cortado en franjas verticales. El menú solo preparaba la forma del pez si detectaba cambios, y al volver de otra app esa memoria compartida ya tenía otros datos sin que se notara. El fallo se **reprodujo igual en el simulador** entrando y saliendo de varias apps; la solución fue preparar la forma cada vez que se abre el menú.

### Las fotos no cabían
Quedaban 700 bytes en el chip principal. La placa tiene otra memoria de 4 MB, llena con los gráficos del vape. El grabador respalda una zona de 192 KB y la usa. Al mover también las cartas, el chip principal **quedó con más espacio que antes**.

### El menú se volvió lento
Al leer las nubes renglón por renglón, el menú bajó a unos 17 cuadros por segundo, porque cada lectura espera a la pantalla. Leer 8 renglones por viaje lo subió a unos 20 (medido en el simulador).

### Una prueba que mentía
La prueba del grabador decía "correcto" sin haber escrito nada: el simulador se detenía con un error y el servidor de prueba leía el resultado anterior. Se notó al comparar el contenido final byte por byte. Desde entonces, cualquier error del simulador detiene la prueba.

## Lo que sigue

Agregar un **ESP32-CAM** para usarla como cámara de bolsillo, mandando la imagen al Chipsea por SPI. Pendientes: alimentarla con un elevador de 5 V, una sola sesión de soldadura y respetar los pines de arranque del ESP32 (GPIO 0, 2 y 12).
