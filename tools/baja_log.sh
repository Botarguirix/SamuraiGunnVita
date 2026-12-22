#!/bin/bash
# Con el juego cerrado: aparta los registros en pruebas/ y los baja a build/capturas. Uso: VITA=75 tools/baja_log.sh NOMBRE [red]
# "red" = partida en red (su vsrunner.log va en save/red/).
cd "$(dirname "$0")/.."; . tools/local.env; p=$(pwd -W 2>/dev/null || pwd); d=${p:0:1}; W="/mnt/${d,,}${p:2}/build/capturas"; N=$1_$VITA_NUM; T=$(date +%H%M%S)
tools/va.sh system snapshot | grep -q "\"title_id\":\"$TITLE_ID\"" && { echo "$VITA_NUM: el juego sigue abierto"; exit 1; }
for f in ${2:+red/}vsrunner.log boot.txt; do e=${f##*.}; b=$(basename "${f%.*}")
tools/va.sh fs move --yes "$VITA_DATA/save/$f" "$VITA_DATA/pruebas/${b}_$1_$T.$e" | grep -q '"code":0' || { echo "$VITA_NUM $f: no movido"; continue; }
echo "$VITA_NUM $f $(tools/va.sh fs download "$VITA_DATA/pruebas/${b}_$1_$T.$e" "$W/${b}_$N.$e" | grep -o '"status":"[a-z_]*"')"; done
