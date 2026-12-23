#!/bin/bash
# Graba varias escenas del original en paralelo: tanda.sh CARPETA SEGUNDOS CLIC ESCENA[:INSTRUCCION]...
# FOTOS="--fotos 7 --max-fotos 60" agrega las fotos para comparar_fotos.
# Usa los prefijos XUSE_OG_DIR, XUSE_OG_DIR1, XUSE_OG_DIR2... que existan.
AQUI=$(dirname "$(realpath "$0")"); [ -f "$AQUI/../local.sh" ] && . "$AQUI/../local.sh"; O=${XUSE_OG_DIR:?ver tools/local.sh.example}; S=$1 T=$2 C=$3; shift 3; mkdir -p "$S"
P=("$O"); for d in "$O"[0-9]*; do [ -d "$d/pfx" ] && P+=("$d"); done; E=("$@")
for k in "${!P[@]}"; do (
    for ((i = k; i < ${#E[@]}; i += ${#P[@]})); do
        XUSE_OG_DIR=${P[k]} python3 "$AQUI/grabar.py" "$S/${E[i]/:/i}-c$C.trz" "${E[i]%:*}" $([[ ${E[i]} == *:* ]] && echo --desde "${E[i]#*:}") --clic "$C" --segundos "$T" $FOTOS --log "$S/log$k" 2>&1 | tail -1
    done) & done; wait
