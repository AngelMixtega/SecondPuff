# Uso, desde la carpeta principal del proyecto: arm-none-eabi-gdb -q -batch -x programador/respaldar.gdb
# Solo LECTURA: no borra ni escribe la memoria flash del Chipsea.
set pagination off
set confirm off
set mem inaccessible-by-default off
set remotetimeout 25
set logging file lectura.txt
set logging overwrite on
set logging enabled on
target extended-remote 192.168.4.1:2345
monitor frequency 400000
monitor halt_timeout 5000
monitor connect_rst enable
monitor swdp_scan
attach 1
set $obr = *(unsigned int*)0x4002201c
printf "\n== FLASH_OBR = 0x%08x ==\n", $obr
printf "== ID = 0x%08x ==\n", *(unsigned int*)0x40015800
if ($obr & 6) == 0
  echo SIN PROTECCION: respaldando 64 KB...\n
  dump binary memory respaldo/ft03_original.bin 0x08000000 0x08010000
  echo RESPALDO GUARDADO\n
end
if ($obr & 6) == 2
  echo PROTEGIDO NIVEL 1: no se puede respaldar, si se puede borrar\n
end
if ($obr & 4) != 0
  echo PROTECCION PERMANENTE O VALOR INESPERADO\n
end
echo == FIN DE LECTURA ==\n
detach
quit
