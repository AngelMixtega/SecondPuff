# Pruebas del firmware en el simulador: reposo, reloj, alarma, pila baja, DMA y memoria externa. Uso: python simulador/probar_firmware.py
import re
from concurrent.futures import ThreadPoolExecutor
from comun import *
def errores(n, **e):
    d = Dedo().abrir(n).esperar(2500); return re.search(r'FPS medio.*', correr(f'p{n}{"".join(e)}', d.fin(), **e))[0]
def app(n): return f'app {n}: ' + errores(n - 1)
def alarma(_): 
    d = Dedo().abrir(5).esperar(2500).mantener().esperar(500); d.g.append(f'{d.t}:t {d.t + 2300}:s 1530000:? 1530100:f'); r = correr('alarma', ' '.join(d.g), LSI='44000')
    assert 'despierta por la alarma' in r and 'luz 1' in r, r; return 'pomodoro de 25 min: despierta la pantalla apagada'
def pila(_):
    r = correr('pila', '4000:b1985 14000:? 14100:f'); assert 'luz 0' in r, r; return 'pila baja: se apaga sola'
def dma(_): return 'sin DMA: ' + errores(1, NODMA='1')
def sin_nor(_): open(SAL + '/vacia.bin', 'wb').write(b'\xff' * 4096); r = correr('sinnor', Dedo().abrir(10).esperar(500).fin(), nor=SAL + '/vacia.bin'); return 'sin imagenes: sigue funcionando'
preparar(); T = [(app, k) for k in range(1, 12)] + [(alarma, 0), (pila, 0), (dma, 0), (sin_nor, 0)]
with ThreadPoolExecutor(6) as e: [print(x) for x in e.map(lambda q: q[0](q[1]), T)]
