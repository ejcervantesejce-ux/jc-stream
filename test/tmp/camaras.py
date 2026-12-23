"""Qué cámaras DirectShow ven JC Stream y OBS, con la cámara virtual apagada y encendida."""
import glob, json, os, subprocess, threading, time
import imageio_ffmpeg, numpy, pyvirtualcam, websocket

APPDATA = os.environ["APPDATA"]
APPS = {"JC Stream": (r"C:\t\jc\bin\64bit\JCStream.exe", APPDATA + r"\jc-stream"),
        "OBS 32.0.2": (r"C:\t\obs\bin\64bit\obs64.exe", APPDATA + r"\obs-studio")}

def pedir(ws, tipo, datos):
    ws.send(json.dumps({"op": 6, "d": {"requestType": tipo, "requestId": tipo, "requestData": datos}}))
    while True:
        r = json.loads(ws.recv())
        if r["op"] == 7 and r["d"]["requestId"] == tipo:
            return r["d"]

def mirar(caso):
    for nombre, (exe, ajustes) in APPS.items():
        os.makedirs(ajustes + r"\plugin_config\obs-websocket", exist_ok=True)
        json.dump({"alerts_enabled": False, "auth_required": False, "first_load": False, "server_enabled": True,
                   "server_password": "x", "server_port": 4455}, open(ajustes + r"\plugin_config\obs-websocket\config.json", "w"))
        for f in ("global.ini", "user.ini"):
            open(ajustes + "\\" + f, "w").write("[General]\nFirstRun=true\n")
        p = subprocess.Popen([exe, "--multi", "--disable-shutdown-check"], cwd=os.path.dirname(exe))
        try:
            for _ in range(60):
                try:
                    ws = websocket.create_connection("ws://127.0.0.1:4455", timeout=20)
                    break
                except OSError:
                    time.sleep(1)
            ws.recv(); ws.send(json.dumps({"op": 1, "d": {"rpcVersion": 1, "eventSubscriptions": 0}})); ws.recv()
            time.sleep(8)
            escena = pedir(ws, "GetSceneList", {})["responseData"]["currentProgramSceneName"]
            r = pedir(ws, "CreateInput", {"sceneName": escena, "inputName": "Prueba", "inputKind": "dshow_input", "inputSettings": {}})
            print(caso, "|", nombre, "| crear", r["requestStatus"], flush=True)
            r = pedir(ws, "GetInputPropertiesListPropertyItems", {"inputName": "Prueba", "propertyName": "video_device_id"})
            print(caso, "|", nombre, "| cámaras", r.get("responseData"), r["requestStatus"], flush=True)
            pedir(ws, "RemoveInput", {"inputName": "Prueba"})
        except Exception as e:
            print(caso, "|", nombre, "| error", repr(e), flush=True)
        subprocess.run(["taskkill", "/im", os.path.basename(exe)], capture_output=True)
        time.sleep(5); p.kill(); time.sleep(2)
        for l in sorted(glob.glob(ajustes + r"\logs\*.txt"))[-1:]:
            for linea in open(l, encoding="utf8", errors="replace"):
                if any(x in linea.lower() for x in ("dshow", "blocked", "deviceid", "enumaudio", ".dll' ")):
                    print("   ", linea.rstrip(), flush=True)

def ffmpeg():
    r = subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "x"], capture_output=True, text=True)
    print(r.stderr, flush=True)

ffmpeg(); mirar("apagada")
def emitir():
    with pyvirtualcam.Camera(2560, 1440, 30, fmt=pyvirtualcam.PixelFormat.NV12, backend="obs") as c:
        print("lista", c.device, flush=True)
        f = numpy.full(2560 * 1440 * 3 // 2, 128, numpy.uint8)
        while True:
            c.send(f); c.sleep_until_next_frame()
threading.Thread(target=emitir, daemon=True).start(); time.sleep(4)
ffmpeg(); mirar("encendida")
