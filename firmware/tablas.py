# Genera tablas.h: circulo, numeros grandes de 28x44 (2 bits, bordes suaves) y las 5 cartas de 40x56 (16 colores)
import math, sys
o = '#pragma once\n/* Generado por tablas.py */\n'
o += 'static const uint8_t circ[34] = {' + ','.join(str(round(255 * math.sqrt(max(0, 1 - (i / 32) ** 2)))) for i in range(33)) + ',0};\n'
# ---- numeros: trazos redondos
def arco(cx, cy, rx, ry, a, b, n=24): return [(cx + rx * math.cos(math.radians(a + (b - a) * i / n)), cy + ry * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n + 1)]
D = [
 [arco(14, 14, 9.6, 10, 180, 360) + arco(14, 30, 9.6, 10, 0, 180) + [(4.4, 14)]],
 [[(7, 10.5), (15.5, 4), (15.5, 40)], [(8, 40), (23, 40)]],
 [arco(14, 14, 9.6, 10, 190, 380) + [(4.6, 40), (23.6, 40)]],
 [arco(13.4, 13.4, 9.2, 9.4, 200, 440), arco(13.4, 31, 10, 9, -88, 160)],
 [[(18.5, 40), (18.5, 4), (3.8, 30), (24.4, 30)]],
 [[(22, 4), (6.6, 4), (5.6, 20)], arco(13.4, 28.4, 10, 11.6, -140, 150)],
 [arco(14, 29.6, 9.6, 10.4, 0, 360), [(4.4, 29.6), (5.4, 21), (9, 13), (17.5, 4)]],
 [[(4.4, 4), (23.6, 4), (10.6, 40)]],
 [arco(14, 13, 8.6, 9, 0, 360), arco(14, 31, 9.8, 9, 0, 360)],
 [arco(14, 14.4, 9.6, 10.4, 0, 360), [(23.6, 14.4), (22.6, 23), (19, 31), (10.5, 40)]]]
def dist(p, a, b):
    vx, vy = b[0] - a[0], b[1] - a[1]; l = vx * vx + vy * vy
    t = 0 if l == 0 else max(0, min(1, ((p[0] - a[0]) * vx + (p[1] - a[1]) * vy) / l))
    return math.hypot(p[0] - a[0] - t * vx, p[1] - a[1] - t * vy)
o += 'static const uint8_t numero[10][44][7] = {\n'
for d in D:
    o += ' {'
    for y in range(44):
        f = []
        for x in range(28):
            m = min(dist((x + .5, y + .5), a, b) for l in d for a, b in zip(l, l[1:])); f.append(max(0, min(3, round((3.3 - m + .5) * 3))))
        o += '{' + ','.join(str(sum(f[i + k] << (6 - 2 * k) for k in range(4))) for i in range(0, 28, 4)) + '},'
    o += '},\n'
o += '};\n'
# ---- cartas
PAL = [(255,0,255),(250,244,228),(46,38,60),(232,56,62),(150,28,48),(52,132,232),(28,58,140),(255,208,60),(246,140,40),(66,190,110),(146,84,210),(255,222,190),(120,120,140),(200,200,214),(255,140,180),(20,18,30)]
F = {'A':'757 5'.replace(' ','')}
ABC = {c: v for c, v in zip('ABCDEFGHIJKLMNOPQRSTUVWXYZ', "25755 65656 34443 65556 74647 74644 34553 55755 72227 11152 55655 44447 57755 65555 25552 65644 25563 65655 34216 72222 55557 55552 55775 55255 55222 71247".split())}
class C:
    def __init__(s, fondo=1):
        s.p = [[0] * 40 for _ in range(56)]
        for y in range(56):
            for x in range(40):
                ex, ey = max(3 - x, x - 36, 0), max(3 - y, y - 52, 0)
                if ex * ex + ey * ey <= 11: s.p[y][x] = 2 if (min(x, y, 39 - x, 55 - y) == 0 or ex * ex + ey * ey > 5) else 13 if min(x, y, 39 - x, 55 - y) == 1 else fondo
    def s_(s, x, y, c):
        x, y = int(x), int(y)
        if 2 <= x < 38 and 2 <= y < 54: s.p[y][x] = c
    def cir(s, cx, cy, rx, ry, c, b=None):
        for y in range(56):
            for x in range(40):
                d = ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2
                if d <= 1: s.s_(x, y, c)
        if b is not None:
            for y in range(56):
                for x in range(40):
                    d = lambda X, Y: ((X + .5 - cx) / rx) ** 2 + ((Y + .5 - cy) / ry) ** 2 <= 1
                    if d(x, y) and not all(d(x + i, y + j) for i, j in ((1,0),(-1,0),(0,1),(0,-1))): s.s_(x, y, b)
    def pol(s, pts, c, b=None):
        def dentro(x, y):
            r = False
            for (x1, y1), (x2, y2) in zip(pts, pts[1:] + pts[:1]):
                if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1: r = not r
            return r
        m = [[dentro(x + .5, y + .5) for x in range(40)] for y in range(56)]
        for y in range(56):
            for x in range(40):
                if m[y][x]: s.s_(x, y, b if b is not None and not all(0 <= y + j < 56 and 0 <= x + i < 40 and m[y + j][x + i] for i, j in ((1,0),(-1,0),(0,1),(0,-1))) else c)
    def txt(s, x, y, t, c, vert=False):
        for ch in t:
            for r, v in enumerate(ABC[ch]):
                for i in range(3):
                    if int(v) >> (2 - i) & 1: s.s_(x + i, y + r, c)
            if vert: y += 6
            else: x += 4
    def giro(s, x0, y0, w, h):       # copia la esquina de arriba, de cabeza, a la de abajo
        for y in range(h):
            for x in range(w): s.p[55 - y0 - y][39 - x0 - x] = s.p[y0 + y][x0 + x]
    def sale(s): return '{' + ','.join('{' + ','.join(str(s.p[y][x] << 4 | s.p[y][x + 1]) for x in range(0, 40, 2)) + '}' for y in range(56)) + '}'
def comodin():
    c = C(); c.txt(4, 5, 'COMODIN', 4, True)
    c.pol([(12,27),(9,14),(5,17),(10,7),(18,10),(20,20)], 3, 2); c.pol([(14,22),(16,10),(22,4),(28,10),(29,22)], 7, 2); c.pol([(24,20),(26,10),(34,8),(36,18),(31,14),(31,27)], 5, 2)
    for x, y in ((8,18),(22,5),(34,18)): c.cir(x, y, 2.5, 2.5, 8, 2)
    c.cir(21.5, 30, 10, 10.5, 11, 2); c.pol([(11,25),(32,25),(31,21),(12,21)], 10, 2)
    for x in (17, 26):
        c.cir(x, 28.5, 2.6, 3, 1, 2); c.s_(x, 29, 2); c.s_(x, 28, 2); c.s_(x - 1, 32, 3); c.s_(x, 33, 3)
    c.cir(21.5, 32, 2, 2, 3)
    for i in range(-7, 8): y = 38.4 - i * i / 14; c.s_(21.5 + i, y, 2); c.s_(21.5 + i, y - 1, 1 if abs(i) < 6 else 2)
    c.pol([(8,53),(13,41),(17,45),(21,41),(25,45),(30,41),(36,53)], 9, 2); c.pol([(18,53),(21,43),(25,53)], 7, 2); return c
def asp():
    c = C(); c.txt(4, 4, 'A', 2)
    def pica(x, y, r, k, b=None): c.pol([(x, y - r * 1.5), (x + r * 1.25, y + r * .35), (x, y + r * .55), (x - r * 1.25, y + r * .35)], k); c.cir(x - r * .62, y + r * .32, r * .68, r * .68, k); c.cir(x + r * .62, y + r * .32, r * .68, r * .68, k); c.pol([(x, y), (x + r * .55, y + r * 1.5), (x - r * .55, y + r * 1.5)], k)
    pica(5.5, 13, 2, 2); pica(20, 27, 11.5, 15); pica(19, 25.5, 7.6, 6); pica(18.4, 24.6, 4, 5); c.cir(14.5, 27, 1.4, 1.4, 13); c.giro(3, 3, 6, 15); return c
def rey():
    c = C(); c.txt(4, 4, 'R', 3)
    c.pol([(5.5,17),(3,13),(4,11),(5.5,12),(7,11),(8,13)], 3)
    c.pol([(8,53),(11,40),(29,40),(33,53)], 3, 2); c.pol([(17,53),(20,40),(23,53)], 7, 2); c.cir(20, 30, 8.5, 9.5, 11, 2)
    c.pol([(11,31),(13,36),(20,33),(27,36),(29,31),(28,42),(20,49),(12,42)], 12, 2); c.pol([(14,37),(20,34),(26,37),(20,38)], 13)
    for x in (16.5, 23.5): c.cir(x, 28.5, 1.6, 1.8, 1, 2); c.s_(x, 28, 5)
    c.pol([(11,24),(9,10),(15,16),(20,7),(25,16),(31,10),(29,24)], 7, 2); c.pol([(12,24),(28,24),(28,21),(12,21)], 8, 2)
    for x, k in ((14, 3), (20, 5), (26, 9)): c.cir(x, 22.5, 1.3, 1.3, k)
    c.cir(9.5, 10, 1.6, 1.6, 3); c.cir(20, 7, 1.8, 1.8, 3); c.cir(30.5, 10, 1.6, 1.6, 3); c.giro(3, 3, 6, 15); return c
def calavera():
    c = C(6)
    for i in range(40): x = (i * 17 + 5) % 36 + 2; y = (i * 29 + 3) % 52 + 2; c.s_(x, y, 5 if i % 3 else 13)
    for k in range(12): a = k * math.pi / 6; c.pol([(20 + 21 * math.cos(a), 25 + 21 * math.sin(a)), (20 + 12 * math.cos(a + .2), 25 + 12 * math.sin(a + .2)), (20 + 12 * math.cos(a - .2), 25 + 12 * math.sin(a - .2))], 10)
    c.cir(20, 23, 12.5, 12, 1, 15); c.pol([(13,31),(27,31),(26,40),(14,40)], 1, 15)
    for x in (15, 25): c.cir(x, 24, 3.9, 4.2, 15); c.cir(x + .5, 24.5, 1.6, 1.6, 9)
    c.pol([(20,27),(22.5,32),(17.5,32)], 15)
    for x in (16, 18, 20, 22, 24): 
        for y in range(35, 40): c.s_(x, y, 12)
    c.cir(20, 16.5, 1.8, 1.8, 14); c.txt(9, 46, 'SUERTE', 7); return c
def sol():
    c = C(8)
    for k in range(16): a = k * math.pi / 8; c.pol([(20 + 26 * math.cos(a), 24 + 26 * math.sin(a)), (20 + 13 * math.cos(a + .19), 24 + 13 * math.sin(a + .19)), (20 + 13 * math.cos(a - .19), 24 + 13 * math.sin(a - .19))], 7 if k & 1 else 3)
    c.cir(20, 24, 12, 12, 7, 4)
    for x in (15.5, 24.5): c.cir(x, 22, 2.2, 2.6, 2); c.s_(x - 1, 21, 1)
    for i in range(-6, 7): c.s_(20 + i, 30.4 - i * i / 12, 4); c.s_(20 + i, 31.2 - i * i / 9, 4)
    c.cir(12, 27, 1.8, 1.4, 14); c.cir(28, 27, 1.8, 1.4, 14); c.pol([(3,53),(3,44),(37,44),(37,53)], 1, 2); c.txt(9, 46, 'EL SOL'.replace(' ', 'X'), 4)
    for y in range(46, 51):
        for x in range(17, 20): c.s_(x, y, 1)
    return c
T = [comodin(), asp(), rey(), calavera(), sol()]
q = '#pragma once\n/* Generado por tablas.py */\n'
q += 'static const uint16_t pal_carta[16] = {' + ','.join('0x%04X' % (r >> 3 << 11 | g >> 2 << 5 | b >> 3) for r, g, b in PAL) + '};\n'
def rle(c):       # tramos: color << 4 | (largo - 1)
    p = [c.p[y][x] for y in range(56) for x in range(40)]; r = []; i = 0
    while i < 2240:
        j = i
        while j < 2240 and p[j] == p[i] and j - i < 16: j += 1
        r.append(p[i] << 4 | j - i - 1); i = j
    return r
open('tablas.h', 'w', newline='\n').write(o); open('tablas_carta.h', 'w', newline='\n').write(q)
if len(sys.argv) > 1:               # hoja de prueba
    im = bytearray(160 * 128 * 3 * 2)
    def pix(k, x, y, rgb): i = (k * 128 * 160 + y * 160 + x) * 3; im[i:i + 3] = bytes(rgb)
    for n in range(5):
        for y in range(56):
            for x in range(40): pix(0, (n % 4) * 40 + x, (n // 4) * 60 + y, PAL[T[n].p[y][x]] if T[n].p[y][x] else (30, 90, 60))
    import re
    N = eval(re.search(r'numero\[10\]\[44\]\[7\] = (\{.*?\n\});', o, re.S)[1].replace('{', '[').replace('}', ']'))
    for d in range(10):
        for y in range(44):
            for x in range(28): v = N[d][y][x >> 2] >> (6 - 2 * (x & 3)) & 3; pix(1, d % 5 * 31 + x, d // 5 * 50 + y, (v * 85,) * 3)
    for k in range(2): open(f'{sys.argv[1]}{k}.ppm', 'wb').write(b'P6 160 128 255\n' + im[k * 61440:(k + 1) * 61440])
