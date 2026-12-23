#!/usr/bin/env bash
# La computadora de las letras, dentro de WSL. Uso: computadora-a.sh instalar <repo> | encender | red|internet cortar|volver
set -euo pipefail
export PATH=/opt/node/bin:$PATH HOME=/root
export DEBIAN_FRONTEND=noninteractive

regla() { # <cortar|volver> <puertos>
  local accion=-A; [ "$1" = volver ] && accion=-D
  # Se descartan los paquetes sin avisar, como cuando se cae el Wi-Fi
  iptables $accion INPUT ! -i lo -p tcp -m multiport --dports "$2" -j DROP
  iptables $accion OUTPUT ! -o lo -p tcp -m multiport --sports "$2" -j DROP
}

case "$1" in
instalar)
  apt-get update -qq
  apt-get install -y -qq xvfb iptables iproute2 curl git xz-utils ffmpeg libgtk-3-0t64 libnss3 libasound2t64 libgbm1 libxss1 >/dev/null
  mkdir -p /opt/node
  curl -fsSL https://nodejs.org/dist/v22.21.1/node-v22.21.1-linux-x64.tar.xz | tar -xJ --strip-components=1 -C /opt/node
  git clone -q --depth 1 https://github.com/ejcervantesejce-ux/jc-lyrics /opt/jc-lyrics
  cp -r "$2/jc-hub" /opt/jc-hub
  cd /opt/jc-hub && npm ci --no-audit --no-fund --loglevel=error
  ;;
encender)
  hostname pc-letras
  # Dirección fija cerca de la de Windows, como en la red de una casa
  puerta=$(ip route show default | awk '{print $3; exit}')
  red=$(ip -4 -o addr show eth0 | awk '{print $4; exit}')
  ip="${puerta%.*}.50"
  ip addr flush dev eth0
  ip addr add "$ip/${red#*/}" broadcast + dev eth0
  ip route replace default via "$puerta"
  mkdir -p /srv/datos /srv/grabado
  # Un servidor por plataforma. Graba lo que llega y, si se corta, vuelve a esperar.
  for par in facebook:1935 instagram:1936 tiktok:1937; do
    setsid nohup bash "$0" plataforma "${par%:*}" "${par#*:}" > "/srv/${par%:*}.txt" 2>&1 < /dev/null &
  done
  cd /opt/jc-lyrics
  JC_DATOS=/srv/datos PUERTO=4000 setsid nohup node server.js --no-abrir > /srv/lyrics.txt 2>&1 < /dev/null &
  cd /opt/jc-hub
  setsid nohup xvfb-run -a -s '-screen 0 1100x800x24' npx electron . --no-sandbox --disable-gpu > /srv/hub.txt 2>&1 < /dev/null &
  curl -sS --retry 30 --retry-delay 1 --retry-connrefused --fail http://localhost:4000/api/ping >&2
  curl -sS --retry 40 --retry-delay 1 --retry-connrefused --fail http://localhost:4050/jc-hub >&2
  echo "$ip"
  ;;
red) regla "$2" 4000,4050 ;;
internet) regla "$2" 1935,1936,1937 ;;
telefono) # <cortar|volver|dirección srt://>: un iPhone con Blackmagic Camera en el mismo Wi-Fi
  case "$2" in
  cortar|volver)
    accion=-A; [ "$2" = volver ] && accion=-D
    iptables $accion OUTPUT -p udp --dport 5001 -j DROP
    iptables $accion INPUT -p udp --sport 5001 -j DROP
    ;;
  *) setsid nohup bash "$0" enviar "$2" > /srv/telefono.txt 2>&1 < /dev/null &
    # Si este guion termina antes de que arranque, WSL se lo lleva
    sleep 3 ;;
  esac
  ;;
enviar)
  while true; do
    ffmpeg -hide_banner -loglevel warning -re -stream_loop -1 -i /mnt/c/sim/camara.mp4 -f lavfi -i sine=frequency=440 \
      -map 0:v -map 1:a -c:v copy -c:a aac -f mpegts "$2?mode=caller&latency=300000" || true
    sleep 1
  done
  ;;
plataforma)
  mkdir -p "/srv/grabado/$2"
  while true; do
    ffmpeg -hide_banner -loglevel warning -rw_timeout 10000000 -listen 1 -i "rtmp://0.0.0.0:$3/$2" -map 0:v -map 0:a -c copy "/srv/grabado/$2/temporal.mkv" -y || true
    # El nombre es el momento en que llegó el primer cuadro
    if [ -s "/srv/grabado/$2/temporal.mkv" ]; then
      fin=$(stat -c %.6Y "/srv/grabado/$2/temporal.mkv")
      dura=$(ffprobe -v error -show_entries packet=pts_time -select_streams v -of csv=p=0 "/srv/grabado/$2/temporal.mkv" | tail -n 1 | tr -d ,)
      mv "/srv/grabado/$2/temporal.mkv" "/srv/grabado/$2/$(awk -v f="$fin" -v d="$dura" 'BEGIN { printf "%.6f", f - d }' | tr . -).mkv"
    fi
  done
  ;;
esac
