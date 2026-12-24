#!/bin/bash
# Graba varias escenas del original en paralelo: tanda.sh CARPETA SEGUNDOS CLIC ESCENA[:INSTRUCCION]...
# FOTOS="--fotos 7 --max-fotos 60" agrega las fotos para comparar_fotos.
# Usa los prefijos XUSE_OG_DIR, XUSE_OG_DIR1, XUSE_OG_DIR2... que existan, o solo los de XUSE_OG_COPIAS (0 es el que no lleva numero), como par.py.
# Para el guion entero, barrido.py: elige solo donde entrar.
AQUI=$(dirname "$(realpath "$0")"); COP=$XUSE_OG_COPIAS; [[ $FOTOS == --* ]] && F=$FOTOS || F=        # local.sh pisa las dos, y su FOTOS es una carpeta
[ -f "$AQUI/../local.sh" ] && . "$AQUI/../local.sh"; O=${XUSE_OG_DIR:?ver tools/local.sh.example}; S=$1 T=$2 C=$3; shift 3; mkdir -p "$S"
P=(); for k in ${COP:-${XUSE_OG_COPIAS:-0 1 2 3 4 5 6 7}}; do d=$O${k#0}; [ -d "$d/pfx" ] && P+=("$d"); done; E=("$@")
for k in "${!P[@]}"; do (
    for ((i = k; i < ${#E[@]}; i += ${#P[@]})); do
        XUSE_OG_DIR=${P[k]} python3 "$AQUI/grabar.py" "$S/${E[i]/:/i}-c$C.trz" "${E[i]%:*}" $([[ ${E[i]} == *:* ]] && echo --desde "${E[i]#*:}") --clic "$C" --segundos "$T" $F --log "$S/log$k" 2>&1 | tail -1
    done) & done; wait
