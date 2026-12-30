# Respaldar y grabar

Antes de empezar: [conexiones](hardware.md#conexión-para-programar) hechas, computadora en el Wi-Fi `blackmagic` y **D27 tocando R** durante todo el proceso. No conectes el USB-C de la placa.

Todos los comandos se ejecutan desde la carpeta principal del proyecto. En Windows, si `arm-none-eabi-gdb` no está en el PATH, usa su ruta completa entre comillas.

## 1. Respaldar

Este paso solo lee. **No te lo saltes**: es la única forma de volver al firmware original.

```sh
arm-none-eabi-gdb -q -batch -x programador/respaldar.gdb
```

Debe decir `SIN PROTECCION` y `RESPALDO GUARDADO`. Comprueba que `respaldo/ft03_original.bin` mida exactamente **65536 bytes** y guarda otra copia fuera de tu computadora.

Si dice `PROTEGIDO`, detente: ese chip no se puede respaldar.

## 2. Compilar

```sh
sh firmware/compilar.sh
```

Con tu respaldo en su lugar se generan tres guiones en `firmware/grabador/`:

| Guion | Para qué |
|---|---|
| `grabar_primera_vez.gdb` | Primera vez. Compara tu chip con el respaldo y prueba la flash en una zona vacía antes de escribir |
| `grabar.gdb` | Actualizaciones. Conserva la mascota y los ajustes |
| `restaurar.gdb` | Volver al firmware original |

Los guiones contienen rutas de tu computadora: si mueves la carpeta, compila otra vez.

## 3. Grabar

La primera vez:

```sh
arm-none-eabi-gdb -q -batch -x firmware/grabador/grabar_primera_vez.gdb firmware/grabador/grabador.elf
```

Las siguientes:

```sh
arm-none-eabi-gdb -q -batch -x firmware/grabador/grabar.gdb firmware/grabador/grabador.elf
```

Qué se ve:

1. `BUSCANDO LUGAR PARA LAS IMAGENES`: puede quedarse callado cerca de un minuto.
2. `MEMORIA 0x..., ZONA 0x..., ESTADO n`. Estado 1: ya había imágenes de este proyecto. Estado 2: encontró una zona vacía. Estado 3: no hay zona vacía, así que **respalda antes** la que va a ocupar.
3. `IMAGENES GUARDADAS`.
4. `GRABADO 1 DE 15` ... `LISTO: FIRMWARE GRABADO`.

La mascota nace la primera vez y se conserva en cada actualización hecha con `grabar.gdb`.

## Si aparece ERROR

**No quites la pila.** Casi siempre es un cable que se movió: acomódalo y repite el mismo comando. Se puede repetir las veces que haga falta. La sonda programa el chip desde afuera, así que una grabación a medias se arregla grabando de nuevo.

| Código | Significado |
|---|---|
| `0xE1` | La zona de prueba no estaba vacía; no se tocó nada |
| `0xE2` a `0xE5` | La prueba de la flash interna falló |
| `0xE7`, `0xE8`, `0xE9` | Falló borrar, escribir o comprobar la flash interna |
| `0xEA` | No se pudo desbloquear la flash |
| `0xF0` | La memoria externa no responde o no se reconoce |
| `0xF1` | La memoria externa es demasiado chica |
| `0xF3`, `0xF4`, `0xF5` | Falló borrar, escribir o comprobar la memoria externa |

Los errores `0xF_` ocurren antes de tocar el chip principal: el firmware anterior sigue intacto.

## Volver al original

```sh
arm-none-eabi-gdb -q -batch -x firmware/grabador/restaurar.gdb firmware/grabador/grabador.elf
```

Esto devuelve los 64 KB del chip y borra la mascota y los ajustes. Si al grabar salió **ESTADO 3**, los gráficos originales de esa zona están en `respaldo/imagenes_original_XXXXXX.bin`; `restaurar.gdb` todavía **no** los devuelve a la memoria externa, así que algunos gráficos del firmware original se verían mal hasta escribirlos de nuevo.
