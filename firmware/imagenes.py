# Genera imagenes.bin (va en la memoria externa) e imagenes.h. Fotos: 256 colores con tramado. Nubes: dibujo propio de 16 colores.
import sys, os, json, zlib, struct, math, numpy as np
from PIL import Image
TAM = 0x30000
def rgb565(p): p = np.asarray(p, int); return (p[..., 0] >> 3 << 11 | p[..., 1] >> 2 << 5 | p[..., 2] >> 3)
# Tus fotos van en imagenes/fondo1.png ... fondo5.png. imagenes/recortes.json es opcional: {"4": [x0, y0, x1, y1]}
RECORTE = json.load(open('imagenes/recortes.json')) if os.path.exists('imagenes/recortes.json') else {}
def muestra(n):       # dibujos de relleno, para que el proyecto compile y se vea completo sin fotos
    Y, X = np.mgrid[0:180, 0:320].astype(float); u, v = X / 319, Y / 179; r = np.hypot(X - 160, Y - 95)
    if n == 1: a = np.stack([255 - 90 * v, 90 + 110 * v, 150 - 60 * v], -1); a[r < 42] = (255, 236, 150); a[(Y > 110) & ((Y // 5) % 2 == 0)] = (60, 24, 90)
    elif n == 2: a = np.stack([128 + 127 * np.sin(r / 9 + k * 2.1) for k in range(3)], -1)
    elif n == 3: a = np.stack([30 + 40 * v, 20 + 60 * u, 70 + 90 * v], -1); a[(X % 20 < 1) | (Y % 20 < 1)] = (0, 220, 255)
    elif n == 4: a = np.stack([8 + 30 * u, 8 + 10 * v, 40 + 50 * v], -1); e = np.random.default_rng(4); a[e.integers(0, 180, 260), e.integers(0, 320, 260)] = 255; a[np.hypot(X - 230, Y - 60) < 26] = (250, 240, 210)
    else:
        a = np.stack([150 - 60 * v, 210 - 40 * v, 250 - 20 * v], -1)
        for k, c in enumerate(((90, 170, 150), (50, 130, 90), (24, 84, 60))): a[Y > 95 + k * 25 + 16 * np.sin(X / (30 - k * 6) + k * 2)] = c
    return Image.fromarray(np.clip(a, 0, 255).astype('u1'))
def abrir(n):
    f = f'imagenes/fondo{n}.png'; im = Image.open(f).convert('RGB') if os.path.exists(f) else muestra(n)
    c = RECORTE.get(str(n)); return im.crop(c) if c else im
TOPE = 0
def tope():           # si las 5 fotos completas no caben en la zona, recorta los sobrantes de las mas anchas o altas
    T = []
    for n in range(1, 6): w, h = abrir(n).size; e = max(160 / w, 128 / h); T.append((round(w * e) & ~1, round(h * e)))
    for t in range(1000, 158, -2):
        if sum(min(w, t) * min(h, t * 4 // 5) + 512 for w, h in T) <= TAM - 16 - 64 - 160 * 128 - 5 * (1120 + 128 + 92 * 60): return t
def foto(n):
    im = abrir(n); w, h = im.size
    e = max(160 / w, 128 / h); im = im.resize((round(w * e) & ~1, round(h * e)), Image.LANCZOS)
    w, h = im.size; a, b = max(0, w - TOPE) // 2, max(0, h - TOPE * 4 // 5) // 2; im = im.crop((a, b, w - a, b + min(h, TOPE * 4 // 5)))
    q = im.quantize(256, method=Image.MEDIANCUT, kmeans=3, dither=Image.FLOYDSTEINBERG)
    pal = np.array((q.getpalette() + [0] * 768)[:768]).reshape(256, 3); pal = np.minimum(255, pal + [4, 2, 4])     # redondeo a 565
    return im.size, rgb565(pal).astype('<u2').tobytes(), np.asarray(q, 'u1').tobytes(), pal[np.asarray(q)]
# ---- nubes de 320x128 que se repiten en horizontal: bolas iluminadas y tramado de puntos
PN = [(4,6,30),(8,14,48),(16,34,70),(14,44,120),(20,72,176),(36,110,214),(70,150,236),(60,196,232),(130,214,240),(176,232,244),(214,242,246),(246,252,250),(0,0,0),(0,0,0),(0,0,0),(0,0,0)]
def suave(a, s):
    k = np.exp(-np.arange(-3 * s, 3 * s + 1) ** 2 / (2 * s * s)); k /= k.sum(); n = len(k) // 2
    b = np.pad(a, ((n, n), (0, 0)), 'edge'); b = np.apply_along_axis(lambda c: np.convolve(c, k, 'valid'), 0, b)
    b = np.concatenate([b[:, -n:], b, b[:, :n]], 1); return np.apply_along_axis(lambda c: np.convolve(c, k, 'valid'), 1, b)
def nubes():
    r = np.random.default_rng(5); W, H = 320, 128; prof = np.full((H, W), -60.0); Y, X = np.mgrid[0:H, 0:W].astype(float)
    def bola(cx, cy, R, z):
        dx = (X - cx + W / 2) % W - W / 2; d2 = dx * dx + (Y - cy) ** 2; m = d2 < R * R
        prof[m] = np.maximum(prof[m], z + np.sqrt(R * R - d2[m]))
    def cumulo(x0, ancho, base, alto, z, p=1.6):
        def tope(u): return alto * max(0, 1 - abs(u) ** p) * (.86 + .09 * math.sin(u * 7 + x0) + .06 * math.sin(u * 17 + x0 * 3))
        for i in range(int(ancho * 2.2)):              # masa
            u = r.uniform(-1, 1); v = r.uniform(0, .92); R = 5 + 10 * r.random() * (alto / 100 + .3); bola(x0 + u * ancho, base - v * max(0, tope(u) - R * .7), R, z + (1 - v) * 14)
        for i in range(int(ancho * 9)):                # coliflor: muchos bultos chicos pegados a la superficie
            u = r.uniform(-1, 1); v = r.uniform(0, 1) ** .7; R = r.uniform(1.6, 4.6); cx, cy = x0 + u * ancho, base - v * tope(u)
            q = prof[int(min(127, max(0, cy))), int(cx) % W]; bola(cx, cy, R, (q if q > -50 else z) - R * .45)
    cumulo(262, 62, 132, 122, 0, 2.2); cumulo(212, 34, 136, 66, 12); cumulo(304, 34, 136, 54, 22); cumulo(74, 56, 134, 112, 4, 2); cumulo(118, 34, 138, 58, 18); cumulo(26, 34, 140, 46, 16); cumulo(150, 34, 138, 26, 8)
    nube = prof > -50; f = np.where(nube, prof, 0); luz = np.zeros((H, W))
    for s, peso, g in ((1, .34, .9), (3, .36, 1.5), (8, .42, 3.2)):
        a = suave(f, s); gx = (np.roll(a, -1, 1) - np.roll(a, 1, 1)) / 2; gy = np.gradient(a, axis=0); luz += peso * np.clip((gx * .75 + gy * .66) * g / np.sqrt(1 + (gx * gx + gy * gy) * g), -1, 1)
    orilla = nube & ~(np.roll(nube, 1, 0) & np.roll(nube, 1, 1) & np.roll(nube, 2, 0)); luz += orilla * .22
    B = np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]) / 16 + 1 / 32; um = np.tile(B, (H // 4, W // 4))
    v = np.clip(.56 + luz * .78 - .16 * (Y / H), 0, 1) * 8.4 + 3; k = np.floor(v); idx = np.clip(k + (v - k > um), 3, 11).astype(int)
    pt = (X % 2 == 1) & (Y % 2 == 1); idx[pt] = np.where(idx[pt] > 9, idx[pt] - 2, np.where(idx[pt] > 6, idx[pt] - 3, np.maximum(1, idx[pt] - 3)))      # malla de puntos
    c = ~nube; idx[c] = 0; idx[c & (Y % 4 == 1) & (X % 4 == 1)] = 2; idx[c & (Y % 4 == 3) & (X % 4 == 3)] = 1
    return idx.astype('u1')
if __name__ == '__main__':
    sys.path.insert(0, '.'); import tablas
    dat = bytearray(64); h = '#pragma once\n/* Generado por imagenes.py: donde esta cada cosa dentro de la memoria externa */\n'
    N = nubes(); nub = len(dat); dat += bytes((N[:, 0::2] << 4 | N[:, 1::2]).tobytes())
    P = np.array(PN); capas = [P, P * [.30, .42, .62] + [2, 4, 14], P * [.14, .22, .40] + [2, 3, 14]]
    h += f'#define NUBES {nub}\nstatic const uint16_t pal_nubes[3][16] = {{' + ','.join('{' + ','.join(hex(int(c)) for c in rgb565(q)) + '}' for q in capas) + '};\n'
    h += f'#define CARTAS {len(dat)}\n'
    for c in tablas.T: dat += bytes(c.p[y][x] << 4 | c.p[y][x + 1] for y in range(56) for x in range(0, 40, 2))
    TOPE = tope(); F, ver = [], [np.array(PN)[N][:, :228]]
    for n in range(1, 6):
        (w, a), pal, px, v = foto(n); F.append((len(dat), w, a)); dat += pal + px; ver.append(v)
    h += f'#define MINIS {len(dat)}      /* por foto: 64 colores y 92x60 puntos */\n'
    for n in range(1, 6):
        im = abrir(n); w, a = im.size; e = max(92 / w, 60 / a); im = im.resize((max(92, round(w * e)), max(60, round(a * e))), Image.LANCZOS)
        x, y = (im.size[0] - 92) // 2, (im.size[1] - 60) // 2; q = im.crop((x, y, x + 92, y + 60)).quantize(64, method=Image.MEDIANCUT, kmeans=3, dither=Image.FLOYDSTEINBERG)
        p = np.array((q.getpalette() + [0] * 192)[:192]).reshape(64, 3); dat += rgb565(np.minimum(255, p + [4, 2, 4])).astype('<u2').tobytes() + np.asarray(q, 'u1').tobytes()
    h += 'typedef struct { uint32_t dir; uint16_t w, h; } foto_t;      /* 256 colores y luego un byte por punto */\nstatic const foto_t foto[] = {' + ','.join('{%d,%d,%d}' % f for f in F) + '};\n'
    assert len(dat) <= TAM - 16, len(dat); usado = len(dat); dat += b'\xff' * (TAM - len(dat)); marca = zlib.crc32(bytes(dat[64:TAM - 16])) | 1
    dat[:16] = b'CYBERCORE_FT03\0\0'; dat[16:20] = struct.pack('<I', marca); dat[-4:] = struct.pack('<I', marca)
    h += f'#define NOR_TAM 0x{TAM:x}u\n#define NOR_MARCA 0x{marca:08x}u\n'
    open('imagenes.bin', 'wb').write(dat); open('imagenes.h', 'w', newline='\n').write(h); print('imagenes', usado, 'de', TAM, [f[1:] for f in F])
    if len(sys.argv) > 1:
        lienzo = Image.new('RGB', (700, 420), (90, 90, 90))
        for i, v in enumerate(ver): lienzo.paste(Image.fromarray(v.astype('u1')), (i % 3 * 233, i // 3 * 133))
        lienzo.paste(Image.fromarray(np.array(PN)[N].astype('u1')), (0, 290)); lienzo.resize((1400, 840), 0).save(sys.argv[1])
