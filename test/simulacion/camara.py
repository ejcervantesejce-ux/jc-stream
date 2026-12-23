"""Cámara de prueba 2560x1440 (2K): un escenario con alguien que se mueve. Sin argumentos, la entrega como cámara de Windows."""
import math
import subprocess
import sys
import time

from PIL import Image, ImageDraw, ImageFont

ANCHO, ALTO, FPS, CUADROS = 3840, 2160, 30, 60  # el dibujo
SALIDA = (2560, 1440)  # lo que entrega la cámara, como el iPhone con Camo


def letra(tamano):
    for nombre in ("arialbd.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(nombre, tamano)
        except OSError:
            pass
    return ImageFont.load_default(tamano)


def fondo():
    chico = Image.new("RGB", (ANCHO // 8, ALTO // 8))
    d = ImageDraw.Draw(chico)
    for y in range(chico.height):
        t = y / chico.height
        d.line([(0, y), (chico.width, y)], fill=(int(28 + 40 * t), int(20 + 18 * t), int(52 + 30 * t)))
    for x, color in ((60, (120, 80, 190)), (170, (70, 110, 200)), (310, (70, 110, 200)), (420, (120, 80, 190))):
        haz = Image.new("L", chico.size)
        ImageDraw.Draw(haz).polygon([(x - 4, 0), (x + 4, 0), (x + 45, 215), (x - 45, 215)], fill=70)
        chico.paste(Image.new("RGB", chico.size, color), mask=haz)
    imagen = chico.resize((ANCHO, ALTO), Image.BICUBIC)
    d = ImageDraw.Draw(imagen)
    d.rectangle([0, 1720, ANCHO, ALTO], fill=(48, 30, 24))
    for x in range(-600, ANCHO + 600, 160):
        d.line([(ANCHO // 2 + (x - ANCHO // 2) * 0.8, 1720), (x, ALTO)], fill=(66, 43, 34), width=5)
    # Carta de detalle: líneas de 2, 4 y 8 píxeles para comparar la nitidez que llega
    d.rectangle([1500, 330, 2340, 640], fill=(235, 235, 230))
    d.text((1920, 390), "CÁMARA 2K DE PRUEBA", font=letra(58), fill=(20, 20, 30), anchor="mm")
    for i, grosor in enumerate((2, 4, 8)):
        for x in range(1540 + i * 270, 1540 + i * 270 + 220, grosor * 2):
            d.rectangle([x, 450, x + grosor - 1, 600], fill=(20, 20, 30))
    d.text((300, 300), "IZQUIERDA", font=letra(90), fill=(255, 210, 120))
    d.text((ANCHO - 300, 300), "DERECHA", font=letra(90), fill=(255, 210, 120), anchor="ra")
    return imagen


def persona(imagen, i):
    d = ImageDraw.Draw(imagen)
    fase = 2 * math.pi * i / CUADROS
    x, y = 1920 + 90 * math.sin(fase), 1000 + 14 * math.sin(2 * fase)
    brazo = 70 * math.sin(fase)
    d.ellipse([x - 280, 1900, x + 280, 1960], fill=(28, 18, 16))
    d.rounded_rectangle([x - 110, y + 480, x - 15, 1930], 40, fill=(30, 32, 44))
    d.rounded_rectangle([x + 15, y + 480, x + 110, 1930], 40, fill=(30, 32, 44))
    d.line([(x - 170, y + 200), (x - 330, y + 60 + brazo), (x - 400, y - 200 + brazo)], fill=(196, 60, 60), width=80, joint="curve")
    d.line([(x + 170, y + 200), (x + 250, y + 330), (x + 60, y + 120)], fill=(196, 60, 60), width=80, joint="curve")
    d.rounded_rectangle([x - 190, y + 130, x + 190, y + 560], 90, fill=(214, 70, 70))
    d.ellipse([x - 125, y - 170, x + 125, y + 120], fill=(222, 172, 136))
    d.pieslice([x - 135, y - 190, x + 135, y + 90], 180, 360, fill=(48, 32, 26))
    d.ellipse([x - 60, y - 40, x - 36, y - 10], fill=(30, 20, 20))
    d.ellipse([x + 36, y - 40, x + 60, y - 10], fill=(30, 20, 20))
    d.line([(x + 60, y + 120), (x + 20, y + 85)], fill=(20, 20, 20), width=36)
    return imagen


def nv12(ffmpeg):
    base = fondo()
    p = subprocess.Popen(
        [ffmpeg, "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{ANCHO}x{ALTO}", "-i", "-",
         "-vf", f"scale={SALIDA[0]}:{SALIDA[1]}:flags=area:out_color_matrix=bt709:out_range=tv", "-pix_fmt", "nv12", "-f", "rawvideo", "camara.nv12"],
        stdin=subprocess.PIPE)
    for i in range(CUADROS):
        p.stdin.write(persona(base.copy(), i).tobytes())
    p.stdin.close()
    if p.wait():
        raise SystemExit("No se pudo preparar la cámara")
    # La misma imagen en un video, por si JC Stream no ofrece la cámara virtual
    subprocess.run([ffmpeg, "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "nv12", "-s", f"{SALIDA[0]}x{SALIDA[1]}", "-r", str(FPS),
                    "-i", "camara.nv12", "-c:v", "libx264", "-preset", "veryfast", "-crf", "16", "-bf", "0", "-g", "60", "ciclo.mp4"], check=True)
    subprocess.run([ffmpeg, "-v", "error", "-y", "-stream_loop", "300", "-i", "ciclo.mp4", "-c", "copy", "camara.mp4"], check=True)


def main():
    if sys.argv[1:] == ["muestra"]:
        persona(fondo(), 15).resize((1280, 720)).save("camara.png")
        return
    import imageio_ffmpeg
    import numpy
    import pyvirtualcam

    nv12(imageio_ffmpeg.get_ffmpeg_exe())
    cuadros = numpy.fromfile("camara.nv12", numpy.uint8).reshape(CUADROS, -1)
    with pyvirtualcam.Camera(*SALIDA, FPS, fmt=pyvirtualcam.PixelFormat.NV12, backend="obs") as camara:
        print("lista", camara.device, flush=True)
        n, inicio, aviso = 0, time.time(), time.time()
        while True:
            camara.send(cuadros[n % CUADROS])
            camara.sleep_until_next_frame()
            n += 1
            if time.time() - aviso > 20:
                print(f"{n / (time.time() - inicio):.1f} cuadros por segundo", flush=True)
                aviso = time.time()


main()
