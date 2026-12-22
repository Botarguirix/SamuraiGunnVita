#!/usr/bin/env bash
# Partida en red entre N copias del runner en este PC (127.0.0.1) y comparacion de huellas.
# Uso: tools/red_pc.sh NOMBRE N PERDIDA% FRAMES PUERTO "<carpeta de Steam>" [opciones de vsrunner, p. ej. --turbo]
T=$1; N=$2; PERD=$3; F=$4; P=$5; G=$6; shift 6; cd "$(dirname "$0")/.."
export PATH=/c/msys64/ucrt64/bin:$PATH SDL_AUDIODRIVER=dummy VS_REDPERDIDA=$PERD VS_PADS=1
for ((i = 0; i < N; i++)); do
  D=work/red/$T$i; mkdir -p $D; rm -f $D/*.dat $D/*.ini $D/log.txt; O=""
  for ((j = 0; j < N; j++)); do [ $j != $i ] && O="$O 127.0.0.1:$((P + j))"; done
  VS_PADSEMILLA=$((100 + i)) VS_RED="$((P + i)) $N$O" timeout ${LIMITE:-55} build/pc/vsrunner.exe work/datos2/vsdata "$G" $D --warp rm_title 20 ${SALA:-for_canyon} --frames $F --hash 50 "$@" > $D/log.txt 2>&1 &
done; wait
for ((i = 0; i < N; i++)); do grep ^hash work/red/$T$i/log.txt > work/red/$T$i/h; done
IG=si; for ((i = 1; i < N; i++)); do cmp -s work/red/${T}0/h work/red/$T$i/h || IG=NO; done
echo "$T: $(wc -l < work/red/${T}0/h) huellas, iguales: $IG; $(grep -h '^fin' work/red/${T}0/log.txt)"; grep -h '\[red\]\|perdido\|error' work/red/$T*/log.txt | sort | uniq -c | head -${LINEAS:-12}
