#!/usr/bin/env bash
# Prepara la prueba del panel Servicio: abre JC Lyrics con una canción al aire
# y deja en la carpeta de ajustes indicada unas escenas que la muestran.
set -euo pipefail

ajustes=$1
vst3=$2 # carpeta donde quedó el plugin de test/vst3
aqui=$(cd "$(dirname "$0")" && pwd)
temporal=$(mktemp -d)

mkdir -p "$ajustes/basic/scenes"
sed "s|RUTA_VST3|$vst3/adelay.vst3|" "$aqui/Servicio.json" > "$ajustes/basic/scenes/Servicio.json"
cp "$aqui/user.ini" "$ajustes/user.ini"
cp "$aqui/user.ini" "$ajustes/global.ini"

git clone -q --depth 1 https://github.com/ejcervantesejce-ux/jc-lyrics "$temporal/jc-lyrics"
cd "$temporal/jc-lyrics"
JC_DATOS="$temporal/datos" PUERTO=4000 nohup node server.js --no-abrir > "$temporal/registro.txt" 2>&1 &

curl -sS --retry 20 --retry-delay 1 --retry-connrefused --fail http://localhost:4000/api/ping
curl -sS --fail -H 'Content-Type: application/json' --data-binary "@$aqui/letra.json" http://localhost:4000/api/vivo
echo
