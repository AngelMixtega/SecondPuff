# SecondPuff

**Una segunda vida para un vape desechable.** La placa de un vapeador con pantalla (FT03 V3.0) convertida en un gadget de bolsillo con 11 apps, hecho en C sin sistema operativo ni librerías, sobre un microcontrolador con **8 KB de RAM**.

<p align="center"><img src="docs/img/menu.gif" width="480" alt="Menú Cyber Core"></p>

<p align="center"><img src="docs/img/apps.png" width="820" alt="Las apps"></p>

> Las imágenes son el firmware real corriendo en el simulador incluido. Los fondos que se ven aquí son de relleno: cada quien pone sus fotos.

## Qué hace

| App | Qué es |
|---|---|
| **Tamagotchi** | Mascota que nace, crece, se enferma y se guarda en la flash |
| **Acuario** | 8 especies de peces con cuerpos que ondulan, una medusa y comida |
| **Terrario** | 6 plantas que crecen, se marchitan y se mecen |
| **Lava Lamp** | Lava que se junta y se separa, en 7 combinaciones de color |
| **Reloj** | Estilos flip y ciberpunk |
| **Pomodoro** | 25/5, 50/10 y 15/3; termina aunque la pantalla esté apagada |
| **Dado** | Dado 3D, moneda y oráculo |
| **Flappy** | Con récord guardado |
| **Carta Loca** | Una carta que salta, suma puntos y explota |
| **Animaciones** | Plasma, estrellas, fuego, cubo y lluvia |
| **Fondos** | 5 fotos tuyas |

Todo se controla con **un solo sensor táctil**, y el porcentaje de la pila está siempre a la vista. Los controles están en [docs/apps.md](docs/apps.md).

## El hardware

| | |
|---|---|
| Placa | FT03 V3.0 (20240705), de un vapeador desechable |
| Chip | Chipsea CS32F031K8V6: Cortex-M0 a 48 MHz, 64 KB de flash, 8 KB de RAM |
| Pantalla | TFT de 160×128 a color, por SPI a 24 MHz |
| Memoria externa | Flash SPI de 4 MB |
| Entrada | Táctil capacitivo TTP223 y un botón |
| Energía | Li-Po con carga por USB-C |
| Programador | Un ESP32 de 30 pines con Black Magic Probe, por Wi-Fi |

## Documentación

1. [**Hardware**](docs/hardware.md): pines, conexiones y seguridad
2. [**Programador**](docs/programador.md): convertir un ESP32 en sonda SWD
3. [**Respaldar y grabar**](docs/grabar.md): paso a paso, y cómo volver al original
4. [**Arquitectura**](docs/arquitectura.md): cómo cabe todo en 8 KB de RAM
5. [**Apps y controles**](docs/apps.md)
6. [**Personalizar**](docs/personalizar.md): poner tus fotos o crear una app
7. [**Simulador**](docs/simulador.md): probar sin la placa
8. [**Bitácora**](docs/bitacora.md): problemas reales y cómo se resolvieron

## Compilar

Hace falta `arm-none-eabi-gcc` (Arm GNU Toolchain), Python 3 con `numpy` y `pillow`, y una terminal `sh` (Git Bash en Windows).

```sh
pip install numpy pillow
sh firmware/compilar.sh
```

## Estructura

```text
firmware/      el firmware: base, menú, apps y generadores de gráficos
  grabador/    programa que corre en la RAM del chip y escribe las memorias
programador/   cambios al Black Magic Probe para ESP32 y guion de respaldo
simulador/     Cortex-M0, pantalla y memorias simulados; pruebas automáticas
pruebas/       los experimentos previos, en orden
respaldo/      aquí va el respaldo de TU placa (nunca se sube)
docs/          la documentación
```

## Estado

- [x] Pantalla, táctil, pila, reposo y guardado funcionando en la placa
- [x] 10 apps y menú de tarjetas probados en la placa
- [x] Fondos y nubes en la memoria externa: versión 3 grabada en la placa
- [ ] Agregar un ESP32-CAM para usarla como cámara de bolsillo

## Advertencia

Este proyecto trabaja con una pila Li-Po y con una placa que tenía resistencias calentadoras. Un corto puede causar fuego. Lee [la parte de seguridad](docs/hardware.md#seguridad) antes de soldar. Hazlo bajo tu propia responsabilidad.

## Licencia

Código y documentación bajo [MIT](LICENSE), con las excepciones y créditos de [AVISOS.md](AVISOS.md).
