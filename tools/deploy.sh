#!/bin/bash
# Sube $VPK a la Vita con nombre único, lo instala y lanza $TITLE_ID. Uso: tools/deploy.sh [--no-launch]
# Reglas: un fs upload sobre un archivo existente no surte efecto -> nombre único; nunca fs trash sobre rutas reutilizadas.
cd "$(dirname "$0")/.."; . tools/local.env
VA=tools/va.sh
p=$(pwd -W 2>/dev/null || pwd); d=${p:0:1}; W="/mnt/${d,,}${p:2}"
snap=$($VA system snapshot)
echo "$snap" | grep -o '"ip_address": *"[^"]*"' | head -1
echo "$snap" | grep -q '"title_id": *null' || echo "aviso: hay una app en primer plano (¿el usuario está jugando?)"
$VA app close "$TITLE_ID" >/dev/null 2>&1; sleep 3
name="$(basename "$VPK" .vpk)_$(date +%m%d%H%M%S).vpk"
out=$($VA fs upload --yes "$W/$VPK" "ux0:downloads/$name")
echo "$out" | grep -q '"complete": *true' || { echo "subida fallida"; echo "$out" | tail -c 400; exit 1; }
st=$($VA app install --yes --timeout 400 "ux0:downloads/$name" | grep -o '"state": *"[a-z]*"')
echo "instalación: $st"
echo "$st" | grep -q installed || exit 1
[ "$1" = "--no-launch" ] && exit 0
$VA app launch "$TITLE_ID" | grep -o '"foreground":{[^}]*}'
mkdir -p build/capturas
sleep "${ESPERA:-20}"; $VA screen capture --output "$W/build/capturas/deploy_$(date +%H%M%S).jpg" | grep -o '"status": *"[a-z_]*"'
