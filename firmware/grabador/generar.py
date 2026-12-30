# Genera grabar.gdb (el firmware nuevo) y restaurar.gdb (el respaldo original completo)
import os, zlib
B = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/'); G = B + '/grabador'
RESPALDO = os.path.dirname(B) + '/respaldo/ft03_original.bin'
fw = open(B + '/firmware.bin', 'rb').read(); fw += b'\xff' * (-len(fw) % 4096); assert len(fw) <= 60 * 1024
open(G + '/firmware_4k.bin', 'wb').write(fw)
# El respaldo es el que cada quien saca de SU placa (programador/respaldar.gdb). Sin el no se generan los guiones que lo necesitan
o = open(RESPALDO, 'rb').read() if os.path.exists(RESPALDO) else b''
assert not o or len(o) == 65536 and o[2:4] == b'\x00\x20' and o[7] == 8, 'el respaldo no parece un firmware de 64 KB'
CAB = '''# Generado por generar.py
set pagination off
set confirm off
set mem inaccessible-by-default off
set remotetimeout 60
set logging file %s/resultado.txt
set logging overwrite on
set logging enabled on
target extended-remote 192.168.4.1:2345
monitor frequency 400000
monitor halt_timeout 5000
monitor connect_rst enable
monitor swdp_scan
attach 1
load
compare-sections
define orden
  set {unsigned int}0x20000700 = $arg0
  set {unsigned int}0x20000704 = $arg1
  set {unsigned int}0x20000708 = $arg2
  set {unsigned int}0x2000070c = 0
  set $sp = 0x20002000
  set $pc = entrada
  continue
  if {unsigned int}0x2000070c != 0x600d600d
    printf "ERROR 0x%%x en 0x%%x. NO QUITES LA PILA Y MANDAME ESTE TEXTO.\\n", {unsigned int}0x2000070c, {unsigned int}0x20000710
    detach
    quit 1
  end
end
'''
# ---- imagenes en la memoria externa: solo escribe lo que cambio; el sello va al final
im = open(B + '/imagenes.bin', 'rb').read(); assert len(im) == 0x30000
open(G + '/sin_sello.bin', 'wb').write(im[:16] + b'\xff' * 4 + im[20:4096])
def crc(b): return hex(zlib.crc32(b))
Z = '{unsigned int}0x20000710'; NOR = '''define ordenf
  set {unsigned int}0x20000700 = $arg0
  set {unsigned int}0x20000704 = $arg1
  set {unsigned int}0x20000708 = $arg2
  set {unsigned int}0x2000070c = 0
  set $sp = 0x20002000
  set $pc = entrada
  continue
  if {unsigned int}0x2000070c != 0x600d600d
    printf "ERROR 0x%x en 0x%x, memoria 0x%x. TU FIRMWARE ANTERIOR SIGUE INTACTO. MANDAME ESTE TEXTO.\\n", {unsigned int}0x2000070c, {unsigned int}0x20000710, {unsigned int}0x20000708
    set $sp = {unsigned int}0x08000000
    set $pc = {unsigned int}0x08000004
    detach
    quit 1
  end
end
echo == BUSCANDO LUGAR PARA LAS IMAGENES. PUEDE TARDAR 1 MINUTO ==\\n
ordenf 4 0 0
set $b = {unsigned int}0x20000710
set $e = {unsigned int}0x20000704
printf "== MEMORIA 0x%06x, ZONA 0x%06x, ESTADO %d ==\\n", {unsigned int}0x20000708, $b, $e
if $e == 3
  echo == RESPALDANDO ESA ZONA EN TU COMPUTADORA ==\\n
  set $k = 0
  while $k < 48
    ordenf 5 $b+$k*4096 0
    if $k == 0
      eval "dump binary memory ZZRUTAZZ_%06x.bin 0x20000800 0x20001800", $b
    else
      eval "append binary memory ZZRUTAZZ_%06x.bin 0x20000800 0x20001800", $b
    end
    set $k = $k + 1
  end
  echo == RESPALDO DE IMAGENES LISTO ==\\n
end
'''.replace('ZZRUTAZZ', os.path.dirname(B) + '/respaldo/imagenes_original')
NOR += f'ordenf 7 $b {crc(im[:4096])}\nif {Z} == 0\n  restore {G}/sin_sello.bin binary 0x20000800\n  ordenf 6 $b 0\nend\n'
for k in range(1, 48):
    NOR += f'ordenf 7 $b+{k * 4096} {crc(im[k * 4096:k * 4096 + 4096])}\nif {Z} == 0\n  restore {B}/imagenes.bin binary {0x20000800 - k * 4096:#x} {k * 4096} {k * 4096 + 4096}\n  ordenf 6 $b+{k * 4096} 0\nend\n'
    if k % 8 == 7: NOR += f'echo == IMAGENES {k + 1} DE 48 ==\\n\n'
NOR += f'restore {B}/imagenes.bin binary 0x20000800 0 4096\nordenf 8 $b 0\necho == IMAGENES GUARDADAS ==\\n\n'
def guion(nombre, archivo, datos, prueba, antes, final):
    t = CAB % G + antes
    if prueba: t += 'echo == PROBANDO LA FLASH EN UNA ZONA VACIA ==\\n\norden 1 0 0\necho == PRUEBA CORRECTA ==\\n\n'
    n = len(datos) // 4096
    for k in range(n):
        t += f'restore {archivo} binary {0x20000800 - k * 4096:#x} {k * 4096} {k * 4096 + 4096}\n' + f'orden 2 {0x08000000 + k * 4096:#x} 4096\necho == GRABADO {k + 1} DE {n} ==\\n\n'
    open(f'{G}/{nombre}.gdb', 'w', newline='\n').write(t + final)
# El original debe seguir completo e igual al respaldo antes de reemplazarlo la primera vez
igual = '''echo == COMPARANDO TU CHIP CON EL RESPALDO ==\\n
'''
for k in range(13):      # 0x0000-0xCFFF; despues de 0xD000 el original guarda ajustes que pueden cambiar
    igual += f'restore {RESPALDO} binary {0x20000800 - k * 4096:#x} {k * 4096} {k * 4096 + 4096}\norden 3 {0x08000000 + k * 4096:#x} 4096\n'
igual += 'echo == EL RESPALDO COINCIDE ==\\n\n'
arr = '''set $sp = {unsigned int}0x08000000
set $pc = {unsigned int}0x08000004
echo == %s ==\\n
detach
quit
'''
if o: guion('grabar_primera_vez', G + '/firmware_4k.bin', fw, 1, igual + NOR, arr % 'LISTO: FIRMWARE GRABADO')
guion('grabar', G + '/firmware_4k.bin', fw, 0, NOR, arr % 'LISTO: FIRMWARE GRABADO')
if o: guion('restaurar', RESPALDO, o, 0, '', arr % 'LISTO: FIRMWARE ORIGINAL RESTAURADO')
print('bloques', len(fw) // 4096, '' if o else '(falta respaldo/ft03_original.bin: solo se genero grabar.gdb)')
