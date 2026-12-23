"""El culto de prueba. Maneja JC Hub y JC Stream con el ratón, como lo haría una persona. Lo lanza el flujo Simulación."""
import json
import os
import pathlib
import re
import subprocess
import sys
import threading
import time
import traceback
import urllib.request

sys.coinit_flags = 0  # la automatización de Windows se usa desde dos hilos
import comtypes
import mss
import mss.tools
import pywinauto
import websocket
from pywinauto.keyboard import send_keys

AQUI = pathlib.Path(__file__).parent
SALIDA = pathlib.Path(os.environ["SALIDA"])
IP_A = os.environ["IP_A"]
ZIP = os.environ["JC_STREAM_ZIP"]
AJUSTES = pathlib.Path(os.environ["APPDATA"]) / "jc-stream"
PUERTOS = {"Facebook": 1935, "Instagram": 1936, "TikTok": 1937}
LETRAS = [
    "Santo, santo es el Señor\ntoda la tierra canta su gloria",
    "Grande es tu fidelidad\nnueva cada mañana",
    "Con mi voz te alabaré\ncon mi vida te honraré",
    "Aleluya, aleluya\npor siempre reinarás",
]
eventos, fallas = [], []


def anotar(tipo, texto):
    eventos.append({"t": time.time(), "tipo": tipo, "texto": texto})
    print(f"{time.strftime('%H:%M:%S')} [{tipo}] {texto}", flush=True)
    (SALIDA / "eventos.json").write_text(json.dumps(eventos, ensure_ascii=False, indent=1), "utf8")


def comprobar(que, bien, detalle=""):
    anotar("bien" if bien else "FALLA", f"{que}{': ' + str(detalle) if detalle != '' else ''}")
    if not bien:
        fallas.append(que)
    return bien


def esperar(que, condicion, segundos, exigir=True):
    inicio = time.time()
    while time.time() - inicio < segundos:
        try:
            if valor := condicion():
                comprobar(que, True, f"{time.time() - inicio:.1f} s")
                return valor
        except Exception:  # la ventana todavía no está lista
            pass
        time.sleep(0.25)
    comprobar(que, False, f"no ocurrió en {segundos} s")
    if exigir:
        raise RuntimeError(que)
    return None


def foto(nombre):
    with mss.mss() as pantalla:
        imagen = pantalla.grab(pantalla.monitors[1])
        mss.tools.to_png(imagen.rgb, imagen.size, output=str(SALIDA / f"{nombre}.png"))


# ------------------------------------------------ la computadora de las letras
def en_a(*orden):
    subprocess.run(["wsl", "-d", "Ubuntu-24.04", "-u", "root", "--", "bash", os.environ["GUION_A"], *orden], check=True, timeout=60)


def proyectar(**cambio):
    """Lo que hace quien maneja JC Lyrics: poner algo al aire. Se hace en la computadora A."""
    cuerpo = json.dumps(cambio)
    guion = "curl -sS --fail -H 'Content-Type: application/json' --data-binary @- http://127.0.0.1:4000/api/vivo"
    subprocess.run(["wsl", "-d", "Ubuntu-24.04", "-u", "root", "--", "bash", "-c", guion], input=cuerpo.encode(), check=True,
                   timeout=30, stdout=subprocess.DEVNULL)


def cancion(i):
    proyectar(texto={"tipo": "cancion", "ref": "", "texto": LETRAS[i]})
    anotar("letra", LETRAS[i].split("\n")[0])


# ------------------------------------------------ JC Hub
class Hub:
    def __init__(self):
        paginas = json.load(urllib.request.urlopen("http://127.0.0.1:9222/json", timeout=3))
        pagina = next(p for p in paginas if p["type"] == "page" and p["url"].endswith("index.html"))
        self.cable = websocket.create_connection(pagina["webSocketDebuggerUrl"], timeout=30, suppress_origin=True)
        self.turno, self.n = threading.Lock(), 0

    def js(self, expresion):
        with self.turno:
            self.n += 1
            self.cable.send(json.dumps({"id": self.n, "method": "Runtime.evaluate",
                                        "params": {"expression": expresion, "awaitPromise": True, "returnByValue": True}}))
            while True:
                r = json.loads(self.cable.recv())
                if r.get("id") == self.n:
                    return r["result"]["result"].get("value")

    def estado(self):
        return self.js("hub.accion('estado')")["ok"]

    def app(self, id):
        return next(a for a in self.estado()["apps"] if a["id"] == id)

    def pulsar(self, id):
        if not self.js(f"(b => b && (b.click(), true))(document.getElementById('{id}'))"):
            raise RuntimeError(f"JC Hub no tiene el botón {id}")


def vigilar(hub):
    antes = None
    while True:
        try:
            ahora = hub.estado()["puente"]["estado"]
        except Exception as e:
            ahora = f"JC Hub no contesta ({type(e).__name__})"
        if ahora != antes:
            anotar("puente", ahora)
            antes = ahora
        time.sleep(0.5)


# ------------------------------------------------ JC Stream
escritorio = pywinauto.Desktop(backend="uia")


def principal():
    return escritorio.window(title_re=r"^JC Stream .*")


def boton(ventana, texto):
    return ventana.child_window(title=texto, control_type="Button", found_index=0)


def boton_momento(nombre):
    """Los botones que quedan marcados aparecen como casillas para la automatización de Windows."""
    return principal().child_window(title=nombre, control_type="CheckBox", found_index=0)


def textos(ventana=None):
    return [t.window_text() for t in (ventana or principal()).descendants(control_type="Text") if t.window_text().strip()]


def momento(nombre):
    boton_momento(nombre).click_input()
    anotar("momento", nombre)


def vigilar_cuadros():
    """Cada dos segundos anota a cuántos cuadros por segundo va JC Stream, según su barra de abajo."""
    comtypes.CoInitializeEx(0)
    texto = next(t for t in principal().descendants(control_type="Text") if re.match(r"[\d.]+ / [\d.]+ FPS", t.window_text()))
    while True:
        try:
            anotar("cuadros", texto.window_text())
        except Exception:
            return
        time.sleep(2)


def agregar(plataforma, clave):
    boton(principal(), "Agregar plataforma").click_input()
    cuadro = principal().child_window(title="Agregar plataforma", control_type="Window")
    cuadro.wait("visible", 15)
    if plataforma != "Facebook":
        cuadro.descendants(control_type="ComboBox")[0].set_focus()
        send_keys(plataforma[:3])
    time.sleep(0.5)
    formato = "Vertical" if plataforma != "Facebook" else "Horizontal"
    campos = cuadro.descendants(control_type="Edit")
    comprobar(f"{plataforma} se elige y toma su formato", campos[0].window_text() == plataforma, campos[0].window_text())
    for campo, valor in ((campos[-2], f"rtmp://{IP_A}:{PUERTOS[plataforma]}/{plataforma.lower()}"), (campos[-1], clave)):
        campo.set_focus()
        send_keys("^a")
        send_keys(valor, with_spaces=True)
    foto(f"plataforma-{plataforma.lower()}")
    boton(cuadro, "Guardar").click_input()
    cuadro.wait_not("visible", 10)
    guardado = json.loads((AJUSTES / "multistream.json").read_text("utf8"))["destinations"][-1]
    comprobar(f"{plataforma} queda guardada en {formato}", guardado["platform"] == plataforma.lower()
              and guardado["vertical"] == (formato == "Vertical") and guardado["server"].endswith(plataforma.lower()), guardado["server"])


def estados():
    return [t for t in textos() if t.startswith(("Enviando", "Se perdió", "Conectando", "No se pudo", "La plataforma", "Falló", "Deteniendo"))]


def todas_en_vivo():
    e = estados()
    return len(e) == 3 and all(t.startswith("Enviando") for t in e)


def culto():
    hub = esperar("JC Hub abre en la computadora de la transmisión", Hub, 90)
    esperar("JC Hub encuentra solo a la computadora de las letras",
            lambda: any(c["lyrics"] and c["conHub"] for c in hub.estado()["computadoras"]), 60)
    esperar("JC Hub termina de revisar las apps", lambda: not hub.estado()["preparando"], 60)
    foto("hub-1-encuentra")

    if hub.app("stream")["desdeArchivo"]:
        hub.pulsar("instalarArchivo-stream")
        cuadro = escritorio.window(title_re="Elige el archivo de JC Stream|JC Hub", top_level_only=True)
        time.sleep(4)
        foto("hub-2-elegir-archivo")
        send_keys(ZIP, with_spaces=True)
        send_keys("{ENTER}")
        del cuadro
    else:
        hub.pulsar("instalar-stream")
    esperar("JC Hub instala JC Stream", lambda: hub.app("stream")["instalada"] and not hub.app("stream")["tarea"], 240)

    clave = next(c["clave"] for c in hub.estado()["computadoras"] if c["lyrics"])
    hub.pulsar(f"conectar-{clave}")
    esperar("JC Hub se conecta al JC Lyrics de la otra computadora", lambda: hub.estado()["puente"]["estado"] == "conectado", 20)
    foto("hub-3-conectado")
    threading.Thread(target=vigilar, args=(hub,), daemon=True).start()

    # Solo se deja puesto el idioma, que en la computadora de J sale de Windows
    AJUSTES.mkdir(parents=True, exist_ok=True)
    (AJUSTES / "user.ini").write_text("[General]\nLanguage=es-ES\n", "utf8")
    hub.pulsar("abrir-stream")
    esperar("JC Stream abre desde JC Hub", lambda: principal().exists() and boton(principal(), "Preparar escenas").exists(), 120)
    time.sleep(5)
    foto("stream-1-primera-vez")
    try:
        principal().maximize()
    except Exception as e:
        anotar("nota", f"No se pudo maximizar: {e}")
    time.sleep(2)

    cancion(0)
    boton(principal(), "Preparar escenas").click_input()
    cuadro = principal().child_window(title="Preparar escenas", control_type="Window")
    cuadro.wait("visible", 20)
    opciones = cuadro.descendants(control_type="ComboBox")[:3]

    def elegir(lista, nombre):
        # Escribir el nombre de lo que ya está elegido saltaría a lo siguiente
        if lista.legacy_properties().get("Value", "") == nombre:
            return nombre
        lista.set_focus()
        send_keys(nombre, with_spaces=True, pause=0.01)
        time.sleep(0.8)
        return lista.legacy_properties().get("Value", "")

    camara = elegir(opciones[0], "Camara de prueba")
    comprobar("JC Stream ofrece la cámara virtual de Windows (como Camo)", camara == "Camara de prueba", camara)
    foto("stream-2-preparar-escenas")
    subprocess.run(["powershell", "-Command", "Get-CimInstance Win32_Process -Filter \"CommandLine LIKE '%camara.py%'\" | "
                    "Where-Object Name -like 'python*' | ForEach-Object { Stop-Process $_.ProcessId -Force }"])
    for lista in opciones:
        camara = elegir(lista, "iPhone 1")
        comprobar("Se elige el iPhone 1", camara == "iPhone 1", camara)
    for intento in range(1, 4):
        boton(cuadro, "Guardar").click_input()
        time.sleep(4)
        if not cuadro.exists():
            break
        anotar("nota", f"Preparar escenas sigue abierto después del clic {intento} en Guardar")
        foto(f"stream-2-guardar-{intento}")

    cuadro = principal().child_window(title="Conectar iPhone", control_type="Window")
    cuadro.wait("visible", 20)
    enlace = next(t for t in textos(cuadro) if t.startswith("http://"))
    ajustes = urllib.request.urlopen(enlace, timeout=10).read().decode()
    direccion = re.search(r"srt://[\d.]+:\d+", ajustes)[0]
    comprobar("El código para el iPhone trae la dirección de esta computadora", True, direccion)
    foto("stream-2-conectar-iphone")
    en_a("telefono", direccion)
    if not esperar("Llega el video del iPhone por la red", lambda: any("recibiendo video" in t for t in textos(cuadro)), 45, exigir=False):
        for orden in (["wsl", "-d", "Ubuntu-24.04", "-u", "root", "--", "tail", "-n", "20", "/srv/telefono.txt"],
                      ["powershell", "-Command", "Get-NetUDPEndpoint -LocalPort 5001 | Out-String; Get-NetFirewallApplicationFilter | "
                       "Where-Object Program -like '*JCStream*' | Get-NetFirewallRule | Select-Object DisplayName, Action, Enabled | Out-String"]):
            subprocess.run(orden, timeout=90)
        raise RuntimeError("Sin video del iPhone")
    foto("stream-2-iphone-conectado")
    send_keys("{ESC}")
    cuadro.wait_not("visible", 10)
    esperar("Aparecen los cuatro momentos", lambda: all(boton_momento(m).exists() for m in ("Bienvenida", "Alabanza", "Prédica", "Versículo")), 30)
    esperar("JC Stream recibe a JC Lyrics por el puente de JC Hub", lambda: "JC Lyrics conectado" in textos(), 30)

    for plataforma in ("Facebook", "Instagram", "TikTok"):
        agregar(plataforma, f"clave-{plataforma.lower()}")
    time.sleep(5)
    foto("stream-3-listo")

    boton(principal(), "Transmitir a todas").click_input()
    anotar("transmision", "Transmitir a todas")
    esperar("Las tres plataformas reciben la señal", todas_en_vivo, 40)

    threading.Thread(target=vigilar_cuadros, daemon=True).start()
    momento("Bienvenida")
    time.sleep(15)
    foto("culto-1-bienvenida")
    momento("Alabanza")
    for i in range(4):
        time.sleep(8)
        if i == 0:
            foto("culto-2-alabanza")
        if i < 3:
            cancion(i + 1)
    momento("Prédica")
    time.sleep(20)
    foto("culto-3-predica")
    proyectar(texto={"tipo": "biblia", "ref": "Juan 3:16", "texto":
                     "Porque de tal manera amó Dios al mundo, que ha dado a su Hijo unigénito, para que todo aquel que en él cree, no se pierda, mas tenga vida eterna."})
    time.sleep(1)
    momento("Versículo")
    time.sleep(12)
    foto("culto-4-versiculo")
    cancion(0)
    momento("Alabanza")
    time.sleep(8)

    en_a("red", "cortar")
    anotar("corte", "Se cae la red entre las dos computadoras")
    time.sleep(5)
    cancion(2)  # la letra cambia mientras no hay red
    esperar("JC Stream avisa que JC Lyrics no responde", lambda: any(t.startswith("JC Lyrics no responde") for t in textos()), 25, exigir=False)
    foto("corte-1-red")
    comprobar("La transmisión sigue durante el corte de la red de letras", todas_en_vivo(), estados())
    time.sleep(3)
    en_a("red", "volver")
    anotar("corte", "Vuelve la red")
    esperar("La letra se reconecta sola", lambda: "JC Lyrics conectado" in textos(), 60, exigir=False)
    time.sleep(8)
    foto("corte-2-red-de-vuelta")

    en_a("telefono", "cortar")
    anotar("corte", "El iPhone pierde el Wi-Fi")
    time.sleep(10)
    foto("corte-3-iphone")
    en_a("telefono", "volver")
    anotar("corte", "El iPhone recupera el Wi-Fi")
    esperar("El video del iPhone vuelve solo", lambda: any("iPhone 1: recibiendo" in t for t in textos()), 60, exigir=False)
    time.sleep(8)

    en_a("internet", "cortar")
    anotar("corte", "Se cae el internet")
    time.sleep(25)
    foto("corte-4-internet")
    anotar("nota", f"Durante el corte de internet, JC Stream dice: {estados()}")
    en_a("internet", "volver")
    anotar("corte", "Vuelve el internet")
    esperar("Las tres plataformas vuelven solas", todas_en_vivo, 90, exigir=False)
    time.sleep(12)
    momento("Prédica")
    time.sleep(12)
    foto("culto-5-final")
    anotar("nota", f"Al final, JC Stream dice: {estados()}")

    boton(principal(), "Detener todas").click_input()
    anotar("transmision", "Detener todas")
    esperar("La transmisión termina", lambda: not estados(), 30, exigir=False)
    principal().close()
    esperar("JC Stream se cierra bien", lambda: "JCStream.exe" not in subprocess.run(["tasklist"], capture_output=True, text=True).stdout, 40, exigir=False)


try:
    culto()
except Exception:
    traceback.print_exc()
    comprobar("El culto llegó hasta el final", False, traceback.format_exc(limit=1).strip().splitlines()[-1])
    foto("falla")
    try:
        anotar("nota", f"JC Hub: {json.dumps(Hub().estado(), ensure_ascii=False)}")
        puertos = subprocess.run(["netstat", "-ano", "-p", "TCP"], capture_output=True, text=True).stdout
        anotar("nota", [linea.split() for linea in puertos.splitlines() if ":4000 " in linea])
    except Exception:
        pass
    try:
        anotar("nota", f"Textos de JC Stream: {textos()[:60]}")
        anotar("nota", str([(c.element_info.control_type, c.window_text()) for c in principal().descendants() if c.window_text()][:150]))
    except Exception:
        pass
anotar("fin", f"{len(fallas)} fallas")
sys.exit(1 if fallas else 0)
