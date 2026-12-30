# Genera dibujos.h. Cada personaje es la mitad izquierda (8x16); la derecha es su espejo. .=nada #=borde o=cuerpo +=detalle
P = {
'huevo': "........ ......## .....#oo ....#ooo ...#oo++ ...#oo++ ..#ooooo ..#ooooo .#o++ooo .#o++ooo .#oooooo .#ooooo+ .#oooo++ ..#ooooo ...#oooo ....####",
'bebe':  "........ ........ ........ ........ ........ ........ ......## ....##oo ...#oooo ..#ooooo ..#ooooo ..#ooooo ..#+oooo ..#ooooo ...#oooo ....####",
'nino':  "........ ..##.... .#oo#... .#o+o### .#oooooo ..#ooooo .#oooooo .#oooooo .#oooooo .#++oooo .#oooooo ..#ooooo ...##### ...#oo#. ...#oo#. ....##..",
'joven': "......#. .....#o# ......#o ....#### ..##oooo .#oooooo .#oooooo .#oooooo .#oooooo .#++oooo ..#ooooo ##.#oooo #o##o+++ .##oo+++ ..#oo### ..####..",
'bueno': ".##..... #oo#.... #o+o#... #o++o### .#oooooo .#oooooo #ooooooo #ooooooo #ooooooo #+++oooo .#oooooo ..###### .#o#++++ #oo#++++ .##oo+++ ...####.",
'malo':  "#...#... ##.#o#.# #o#ooo#o #ooooooo .#oooooo #ooooooo #ooooooo #ooooooo #ooooooo .#oooooo .#oooooo ..#ooooo .#oo++++ #ooo++++ .###o+++ ...####.",
'tumba': "........ .....### ...##ooo ..#ooooo ..#oooo+ ..#oooo+ ..#oo+++ ..#oooo+ ..#oooo+ ..#oooo+ ..#ooooo ..#ooooo ..#ooooo .####### #+++++++ ########",
}
I = {
'COMIDA': (0x08,0x10,0x76,0xFF,0xFF,0xFF,0x7E,0x3C), 'LUZ': (0x3C,0x7E,0x7E,0x7E,0x3C,0x18,0x3C,0x18),
'JUEGO': (0x00,0x3C,0x7E,0xDB,0xFF,0xFF,0xE7,0x42), 'CRUZ': (0x3C,0x3C,0xFF,0xFF,0xFF,0xFF,0x3C,0x3C),
'GOTA': (0x10,0x18,0x3C,0x3C,0x7E,0x7E,0x7E,0x3C), 'BARRAS': (0x03,0x03,0x1B,0x1B,0xDB,0xDB,0xDB,0xFF),
'VOZ': (0x02,0x0E,0x7E,0xFE,0xFE,0x7E,0x2E,0x22), 'AVISO': (0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x18),
'CORAZON': (0x66,0xFF,0xFF,0xFF,0x7E,0x3C,0x18,0x00), 'CACA': (0x10,0x08,0x18,0x3C,0x3C,0x7E,0xFF,0xFF),
'ARROZ': (0x18,0x3C,0x7E,0x7E,0xFF,0xE7,0xE7,0x7E), 'DULCE': (0x00,0x83,0xDB,0x7E,0x7E,0xDB,0xC1,0x00),
'VOLVER': (0x10,0x30,0x7E,0xFF,0x7F,0x33,0x13,0x1E), 'CACTUS': (0x18,0x18,0xDB,0xDB,0xDF,0x78,0x18,0x18),
'CRANEO': (0x3C,0x7E,0xDB,0xDB,0x7E,0x3C,0x3C,0x00),
}
o = '#pragma once\n/* Generado por dibujos.py */\nenum { ' + ', '.join(f'S_{k.upper()}' for k in P) + ' };\nenum { ' + ', '.join('I_' + k for k in I) + ' };\n'
o += 'static const uint16_t __attribute__((unused)) figura[][16] = {   /* 2 bits por celda, de izquierda a derecha */\n'
for k, v in P.items():
    f = v.split(); assert len(f) == 16 and all(len(x) == 8 for x in f), (k, len(f), [x for x in f if len(x) != 8])
    o += '    {' + ','.join('0x%04X' % sum('.#o+'.index(c) << (14 - 2 * i) for i, c in enumerate(r)) for r in f) + '},\n'
o += '};\nstatic const uint8_t __attribute__((unused)) icono8[][8] = {\n' + ''.join('    {' + ','.join('0x%02X' % b for b in v) + '},\n' for v in I.values()) + '};\n'
open('dibujos.h', 'w', newline='\n').write(o)
