# Prueba el guion REAL de grabado (grabar.gdb + GDB) contra un chip y una memoria externa simulados. Uso: python simulador/probar_grabador.py
import random, re, sys, glob
from concurrent.futures import ThreadPoolExecutor
from comun import *
GDB = shutil.which('arm-none-eabi-gdb') or next(iter(glob.glob('C:/Program Files/Arm/*/*/bin/arm-none-eabi-gdb.exe')), None); assert GDB, 'falta arm-none-eabi-gdb'
im, fw = open(FW + '/imagenes.bin', 'rb').read(), open(FW + '/grabador/firmware_4k.bin', 'rb').read(); T, G = 0x30000, open(FW + '/grabador/grabar.gdb', encoding='utf8').read()
R = random.Random(9); LL = R.randbytes(0x400000); flash = R.randbytes(65536); lee = lambda f: open(f'{SAL}/{f}', 'rb').read()
hueco = bytearray(LL); hueco[0x123000 - 500:0x123000 + T + 90] = b'\xff' * (T + 590)
medias = bytearray(LL); medias[0x3C0000:0x3D4000] = im[:0x14000]; medias[0x3C0010:0x3C0014] = b'\xff' * 4
CASOS = {'llena': (LL, '207116', 0x3C0000), 'hueco': (hueco, '207116', 0x123000), 'medias': (medias, '207116', 0x3C0000), 'chica': (LL[:0x100000], '856014', 0xC0000), 'muda': (LL, 'ffffff', None)}
def caso(k, x):
    nor, nid, zona = x; puerto = 23600 + k[0]; n = 'g_' + k[1]; open(f'{SAL}/{n}.nor', 'wb').write(nor); open(f'{SAL}/{n}_e.bin', 'wb').write(flash)
    for f in glob.glob(f'{SAL}/{n}_resp*'): os.remove(f)
    g = re.sub(r'\S*grabador/resultado.txt', f'{SAL}/{n}.txt', G.replace('192.168.4.1:2345', f'127.0.0.1:{puerto}')); g = re.sub(r'\S*respaldo/imagenes_original', f'{SAL}/{n}_resp', g); open(f'{SAL}/{n}.gdb', 'w').write(g)
    s = subprocess.Popen([sys.executable, AQUI + '/sonda_falsa.py', str(puerto), f'{SAL}/{n}_e.bin', n], env={**os.environ, 'NID': nid}, stdout=subprocess.DEVNULL); import time; time.sleep(2)
    q = subprocess.run([GDB, '-q', '-batch', '-x', f'{SAL}/{n}.gdb', FW + '/grabador/grabador.elf'], capture_output=True, text=True); s.wait()
    f, m = lee(n + '_final.bin'), lee(n + '.nor')
    if zona is None: assert 'ERROR 0xf0' in q.stdout + q.stderr and f == flash and m == nor; return k[1] + ': se detiene sin tocar nada'
    assert 'LISTO' in q.stdout + q.stderr and f[:len(fw)] == fw, q.stdout[-600:]
    assert f[0xF000:] == flash[0xF000:], 'toco la mascota o los ajustes'
    assert m[zona:zona + T] == im and m[:zona] == nor[:zona] and m[zona + T:] == nor[zona + T:], 'memoria externa'
    if k[1] in ('llena', 'chica'): assert lee(f'{n}_resp_{zona:06x}.bin') == nor[zona:zona + T], 'respaldo'
    return f'{k[1]}: correcto, zona {zona:#x}'
preparar()
with ThreadPoolExecutor(5) as e: [print(r) for r in e.map(caso, enumerate(CASOS), CASOS.values())]
