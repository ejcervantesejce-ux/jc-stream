"""Revisa lo que recibieron las plataformas: tamaño, cuadros, huecos e imágenes de cada momento."""
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

import imageio_ffmpeg
from PIL import Image, ImageChops, ImageStat

FF = imageio_ffmpeg.get_ffmpeg_exe()
SALIDA = pathlib.Path(sys.argv[1])
GRABADO = pathlib.Path(sys.argv[2])
eventos = json.loads((SALIDA / "eventos.json").read_text("utf8"))
resumen = {}


def ff(*a):
    return subprocess.run([FF, "-hide_banner", *a], capture_output=True, text=True, encoding="utf8", errors="replace")


def cuadro(partes, t, ancho=None):
    for p in partes:
        if p["inicio"] <= t < p["inicio"] + p["segundos"]:
            with tempfile.TemporaryDirectory() as carpeta:
                destino = pathlib.Path(carpeta) / "cuadro.png"
                ff("-y", "-ss", f"{t - p['inicio']:.3f}", "-i", p["archivo"], "-frames:v", "1",
                   *(["-vf", f"scale={ancho}:-2"] if ancho else []), str(destino))
                if destino.exists():
                    with Image.open(destino) as imagen:
                        return imagen.convert("RGB")
    return None


for plataforma in ("facebook", "instagram", "tiktok"):
    partes = []
    for archivo in sorted((GRABADO / plataforma).rglob("*-*.mkv")):
        inicio = float(re.match(r"(\d+)-(\d+)", archivo.stem).expand(r"\1.\2"))
        # Sin decodificar: basta con el momento de cada cuadro
        p = ff("-i", str(archivo), "-map", "0:v", "-c", "copy", "-f", "framecrc", "-")
        r = p.stderr
        base = re.search(r"#tb 0: (\d+)/(\d+)", p.stdout)
        escala = int(base[1]) / int(base[2]) if base else 0
        tiempos = sorted(int(linea.split(",")[2]) * escala for linea in p.stdout.splitlines() if linea and linea[0] != "#")
        datos = re.search(r"Video: (\w+).*?, (\d+)x(\d+).*?, (\d+) kb/s", r)
        audio = re.search(r"Audio: (\w+).*?, (\d+) Hz", r)
        if not tiempos:
            continue
        saltos = [(round(a, 2), round(b - a, 2)) for a, b in zip(tiempos, tiempos[1:]) if b - a > 0.1]
        partes.append({"archivo": str(archivo), "inicio": inicio, "segundos": tiempos[-1], "cuadros": len(tiempos),
                       "cuadros_por_segundo": round(len(tiempos) / max(tiempos[-1], 0.01), 2), "video": datos and datos.groups(),
                       "audio": audio and audio.groups(), "huecos": saltos[:20]})
    resumen[plataforma] = partes
    if plataforma == "tiktok":
        continue  # recibe lo mismo que Instagram, y se compara abajo
    pedidos, n = [], 0
    for e in eventos:
        if e["tipo"] not in ("momento", "letra", "corte"):
            continue
        for espera in (4,) if e["tipo"] != "corte" else (4, 14):
            n += 1
            nombre = re.sub(r"\W+", "-", e["texto"].lower())[:30]
            pedidos.append((e["t"] + espera, 960 if plataforma == "facebook" else 405, f"{plataforma}-{n:02}-{nombre}-{espera}s.jpg"))
    with ThreadPoolExecutor(4) as grupo:
        for (_, _, nombre), imagen in zip(pedidos, grupo.map(lambda x: cuadro(partes, x[0], x[1]), pedidos)):
            if imagen:
                imagen.save(SALIDA / nombre, quality=85)

# El fundido de Bienvenida a Alabanza, y el detalle de la cámara a tamaño real
cambio = next((e["t"] for e in eventos if e["tipo"] == "momento" and e["texto"] == "Versículo"), None)
if cambio:
    tira = [cuadro(resumen["facebook"], cambio + i * 0.25, 480) for i in range(0, 14)]
    tira = [i for i in tira if i]
    if tira:
        hoja = Image.new("RGB", (480 * 5, tira[0].height * 3))
        for i, imagen in enumerate(tira):
            hoja.paste(imagen, (480 * (i % 5), tira[0].height * (i // 5)))
        hoja.save(SALIDA / "fundido.jpg", quality=80)
bienvenida = next((e["t"] for e in eventos if e["tipo"] == "momento"), None)
if bienvenida:
    for plataforma in ("facebook", "instagram"):
        imagen = cuadro(resumen[plataforma], bienvenida + 8)
        if imagen:
            imagen.save(SALIDA / f"detalle-{plataforma}.png")

# ¿Instagram y TikTok reciben lo mismo?
if bienvenida:
    a, b = (cuadro(resumen[p], bienvenida + 8, 405) for p in ("instagram", "tiktok"))
    if a and b:
        resumen["diferencia_instagram_tiktok"] = sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3

(SALIDA / "resumen.json").write_text(json.dumps(resumen, ensure_ascii=False, indent=1), "utf8")
print(json.dumps(resumen, ensure_ascii=False, indent=1))

# Un solo video: a la izquierda Facebook y a la derecha Instagram
if os.environ.get("VIDEO") == "1" and resumen["facebook"] and resumen["instagram"]:
    h, v = resumen["facebook"][0], resumen["instagram"][0]
    desfase = v["inicio"] - h["inicio"]
    r = ff("-y", "-ss", f"{max(desfase, 0):.3f}", "-i", h["archivo"], "-ss", f"{max(-desfase, 0):.3f}", "-i", v["archivo"], "-filter_complex",
           "[0:v]fps=30,scale=1280:720[a];[1:v]fps=30,scale=404:720[b];[a][b]hstack=shortest=1", "-an", "-c:v", "libx264", "-preset", "medium",
           "-crf", "27", "-maxrate", "700k", "-bufsize", "2M", "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(SALIDA / "culto.mp4"))
    print(r.stderr[-800:])
