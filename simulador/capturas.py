# Genera los GIF de docs/img con el firmware real corriendo en el simulador. Uso: python simulador/capturas.py
import sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
from comun import *
IMG = os.path.dirname(AQUI) + '/docs/img'
def hora(d):          # pone 12:34
    d.mantener()
    for n in (1, 2, 3, 4):
        for _ in range(n): d.toque()
        d.mantener()
    return d
C = {
 'menu': lambda d: d.grabar(6600, 100, range(500, 6500, 550)),
 'tamagotchi': lambda d: d.abrir(0).esperar(14000).grabar(3500, 100, (300, (900, 900))),
 'acuario': lambda d: d.abrir(1).esperar(4000).grabar(5000, 100, (300,)),
 'terrario': lambda d: d.abrir(2).esperar(3800).grabar(5400, 100, (300, 1500, 1700, 2600, 2800, 3700, 3900, 4600, 4800)),
 'lava': lambda d: d.abrir(3).esperar(3800).grabar(5000, 100, (1200, 2900)),
 'reloj': lambda d: hora(d.abrir(4)).esperar(400).grabar(4000, 100, (2300,)),
 'pomodoro': lambda d: d.abrir(5).esperar(3000).mantener().grabar(4000, 100),
 'dado': lambda d: d.abrir(6).esperar(3800).grabar(5200, 100, (200, 2400, 2600, 3300)),
 'flappy': lambda d: d.abrir(7).esperar(300).grabar(4200, 100, range(100, 4000, 560)),
 'carta': lambda d: d.abrir(8).esperar(1500).grabar(6500, 100, (200, 1100, 2000, 2900, 3800)),
 'animaciones': lambda d: d.abrir(9).esperar(1200).grabar(5500, 100, (1000, 2200, 3300, 4400)),
 'fondos': lambda d: d.abrir(10).esperar(3800).grabar(6000, 100, (1200, 2400, 3600, 4800)),
}
def hacer(n):
    d = Dedo(); C[n](d); r = correr(n, d.fin())
    q = [Image.open(f'{SAL}/{n}_{i}.ppm').convert('RGB').resize((320, 256), 0) for i in range(d.fotos)]
    m = Image.new('RGB', (320, 256 * 4)); [m.paste(q[len(q) * k // 4], (0, 256 * k)) for k in range(4)]
    p = m.quantize(200); w = [f.quantize(palette=p, dither=0) for f in q]
    w[0].save(f'{IMG}/{n}.gif', save_all=True, append_images=w[1:], duration=100, loop=0); q[len(q) // (3 if n == 'animaciones' else 2)].save(f'{SAL}/{n}.png')
    return n + ': ' + r.strip().splitlines()[-1]
preparar(); os.makedirs(IMG, exist_ok=True); L = sys.argv[1:] or list(C)
with ThreadPoolExecutor(6) as e: [print(x) for x in e.map(hacer, L)]
if len(L) == len(C):
    m = Image.new('RGB', (4 * 330 - 10, 3 * 266 - 10), (24, 24, 30)); [m.paste(Image.open(f'{SAL}/{n}.png'), (i % 4 * 330, i // 4 * 266)) for i, n in enumerate(C)]; m.save(IMG + '/apps.png', optimize=True)
