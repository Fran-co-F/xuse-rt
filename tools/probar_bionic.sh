#!/bin/sh
# las pruebas del motor compiladas para Android x86_64 (estaticas, con la libc de Android), corridas en esta PC. Lo llama `make probar_bionic`.
#   probar_bionic.sh CARPETA_DE_LOS_BINARIOS [CARPETA_DEL_JUEGO]      con TRAZAS=carpeta tambien compara con las trazas del original
# TMPDIR: la libc de Android busca los temporales en /data/local/tmp
b=$1 j=$2 mal=0; mkdir -p build/rutas_bionic; TMPDIR=${TMPDIR:-/tmp}; export TMPDIR
correr() { n=$1; shift; if "$b/$n" "$@" > "$b/$n.log" 2>&1; then echo "bien  $n  $(tail -1 "$b/$n.log" | grep -v "\\.cd" | cut -c1-150)"; else echo "MAL   $n (ver $b/$n.log)"; mal=1; fi; }
correr prueba_gestos build/rutas_bionic
for p in ops ui guardar lectura mineria; do correr prueba_$p; done; correr prueba_texto ${XUSE_FUENTE:+"$XUSE_FUENTE"}; mkdir -p build/prueba_mods; correr prueba_mods
n=/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc; if [ -f $n ]; then correr prueba_fuente $n ${XUSE_FUENTE:+"$XUSE_FUENTE"}; fi
if [ -n "$j" ]; then
    correr corromper "$j"
    for p in ui guardar lectura; do correr prueba_$p "$j/HD"; done
    correr prueba_mineria "$j/HD/CDFiles"; correr prueba_mezcla "$j/HD" "$j/CD"; correr prueba_partida "$j/HD/CDFiles" build/rutas_bionic/paso.xrt
    correr manifiesto "$j"; ./manifiesto "$j" 2>/dev/null | cmp - "$b/manifiesto.log" && echo "bien  manifiesto igual que en Linux" || mal=1
    correr prueba_guion "$j/HD/CDFiles" registros; correr prueba_guion "$j/HD/CDFiles"
    if [ -n "$TRAZAS" ]; then correr comparar_traza "$j/HD/CDFiles" "$TRAZAS"/*.trz; fi
fi
exit $mal
