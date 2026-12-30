# Carga la prueba en RAM. NO borra ni escribe la flash: al quitar la pila vuelve el firmware original.
set pagination off
set confirm off
set mem inaccessible-by-default off
set remotetimeout 25
set logging file resultado.txt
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
set $sp = 0x20002000
set $pc = entrada
echo == PRUEBA CARGADA EN RAM: MIRA LA PANTALLA ==\n
detach
quit
