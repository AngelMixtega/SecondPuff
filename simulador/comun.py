# Lo que comparten las herramientas del simulador
import os, subprocess, shutil
AQUI = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/'); FW = os.path.dirname(AQUI) + '/firmware'; SAL = AQUI + '/salida'
SIM = AQUI + ('/sim.exe' if os.name == 'nt' else '/sim')
os.makedirs(SAL, exist_ok=True)
def preparar():
    if not os.path.exists(SIM) or os.path.getmtime(SIM) < os.path.getmtime(AQUI + '/sim.c'): subprocess.run(['gcc', '-O2', '-w', AQUI + '/sim.c', '-o', SIM], check=True)
def correr(nombre, guion, flash=None, nor=None, **ent):
    """Arranca el firmware desde la flash simulada y sigue el guion: "ms:accion ..." (ver sim.c). Devuelve el texto."""
    f, n = f'{SAL}/{nombre}.fl', f'{SAL}/{nombre}.nor'; shutil.copy(flash or FW + '/firmware.bin', f); shutil.copy(nor or FW + '/imagenes.bin', n)
    r = subprocess.run([SIM, os.devnull, '0', f'{SAL}/{nombre}_', guion], env={**os.environ, 'FLASH': f, 'NOR': n, **ent}, capture_output=True, text=True).stdout
    assert 'ALTO' not in r and 'errores 0' in r, f'{nombre}: {r}'; return r
class Dedo:
    """Arma un guion imitando el dedo sobre el sensor tactil."""
    def __init__(s, t=2500): s.t, s.g, s.fotos = t, [], 0
    def toque(s, espera=420): s.g.append(f'{s.t}:t {s.t + 60}:s'); s.t += espera; return s
    def mantener(s, ms=800, espera=500): s.g.append(f'{s.t}:t {s.t + ms}:s'); s.t += ms + espera; return s
    def esperar(s, ms): s.t += ms; return s
    def abrir(s, n):
        for _ in range(n): s.toque()
        return s.esperar(400).mantener()
    def grabar(s, ms, paso=100, toques=()):
        ini = s.t; ev = [(ini + k, 'd') for k in range(0, ms, paso)]
        for q in toques: a, d = q if isinstance(q, tuple) else (q, 60); ev += [(ini + a + 1, 't'), (ini + a + d + 1, 's')]
        s.g += [f'{t}:{a}' for t, a in sorted(ev)]; s.fotos += (ms + paso - 1) // paso; s.t = ini + ms + 50; return s
    def fin(s): return ' '.join(s.g) + f' {s.t + 100}:f'
