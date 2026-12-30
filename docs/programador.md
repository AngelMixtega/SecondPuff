# Programador: un ESP32 como sonda SWD

Un ESP32 de 30 pines con [blackmagic-esp32](https://github.com/m1nl/blackmagic-esp32) crea una red Wi-Fi y permite que GDB hable con el chip de la placa.

> Esto reemplaza el programa que tenga tu ESP32.

## 1. Descargar y aplicar los cambios

```sh
git clone --recursive https://github.com/m1nl/blackmagic-esp32.git
cd blackmagic-esp32
git checkout f9bd162
git submodule update --init --recursive
git apply ../SecondPuff/programador/sonda-ft03.patch
```

El parche hace dos cosas:

- Mueve las señales a D26 (SWCLK) y D25 (SWDIO), como quedaron en esta placa.
- Agrega el **reset en D27**, que el proyecto original no usa. Es de colector abierto: solo jala a tierra, nunca mete voltaje a la placa.

## 2. Compilar y grabar el ESP32

Con ESP-IDF 5.1 instalado:

```sh
idf.py build
idf.py -p COM5 flash
```

Sin instalar ESP-IDF, se puede compilar con Docker:

```sh
docker run --rm -v "$PWD":/project -w /project espressif/idf:v5.1 idf.py build
```

## 3. Conectarse

1. Conecta la computadora al Wi-Fi `blackmagic`. La contraseña inicial del proyecto es `iamwitcher`.
2. En PowerShell, comprueba que responde:

```powershell
Test-NetConnection 192.168.4.1 -Port 2345
```

`TcpTestSucceeded : True` significa que está lista.

## Si no detecta el chip

El mensaje es `SW-DP scan failed!`. Revisa en este orden:

1. **Que la placa tenga energía:** B+ conectado y pila cargada.
2. **Que G esté unido** a la tierra del ESP32.
3. **Que D27 toque R** antes de lanzar el comando y se quede ahí. Si el firmware de la placa duerme el chip, sin reset no hay conexión.
4. **Los cables C y D intercambiados.**

`diagnostico.ino` ayuda a saberlo sin multímetro: se carga al ESP32 con Arduino, pide solo la identificación del chip y muestra lo que encuentra en el monitor serie a 115200. No borra ni escribe nada. Después hay que volver a grabar la sonda.
