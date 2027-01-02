# JC Stream

Programa para grabar y transmitir en directo a varias plataformas a la vez, para Windows y Mac.

JC Stream está basado en [OBS Studio](https://github.com/obsproject/obs-studio) 33.0.3, del
Proyecto OBS y sus colaboradores. No está afiliado al Proyecto OBS ni cuenta con su respaldo.

## Estado

- [x] Base de OBS con nombre, icono, carpeta de ajustes y cámara virtual propios.
- [x] Panel de multistream y formato vertical.
- [x] Panel Plataformas: un botón por plataforma para poner su clave y ver si está lista.
- [x] Ensayo sin transmitir, con revisión de calidad.
- [x] Panel Servicio: bienvenida, alabanza, prédica y versículo, con la letra de JC Lyrics.
- [x] Panel Overlays: nombres, avisos y marco sobre la cámara, y cuenta regresiva que pasa sola a la escena siguiente.
- [x] Entrada y salida ASIO (Windows) y plugins VST3 (Windows y Mac), traídos de OBS 33.1.0-beta1.
- [x] Efecto de sonido propio (JC Audio) y volumen final con protección contra saturación.
- [ ] Cuentas de cada plataforma y chat unido.
- [ ] Instalador firmado y actualizaciones automáticas.

## Interfaz: modo Sencillo y modo Completo

JC Stream abre con una sola ventana, sin paneles sueltos. La barra de la izquierda cambia lo que se ve abajo (Momentos,
Overlays, Cuenta regresiva, Escenas listas, Cámaras, JC Lyrics, Sonido y Plataformas) y la imagen que sale nunca se tapa.

- **Sencillo:** un toque en un momento y sale al aire. Teclas: 1 a 9 para los momentos, E pantalla de espera, S silencio,
  G quitar overlays.
- **Completo:** vista previa, botón Enviar (corte, fundido o por negro), contenido de cada escena y pantalla de espera.
- **Revisar:** antes de transmitir avisa si una cámara no da imagen, no llega sonido o falta la clave de una plataforma.
- **Rojo** solo significa que se está transmitiendo.
- La interfaz de paneles sigue ahí: **Más opciones > Vista > Interfaz clásica**.

El código está en `frontend/studio`. Los iconos son de Lucide (licencia ISC) y la letra de los títulos es Instrument Sans
(licencia OFL).

## Botones y escenas listas

**Agregar botón**, en el panel Servicio, agrega escenas ya diseñadas (seis para todo el año y ocho de temporada), una
cámara o cualquier escena que ya exista. El engranaje de cada botón le cambia el nombre o lo quita; la escena no se borra.

Las escenas listas no llevan el nombre ni el logo de ninguna iglesia. Se les cambian el título, el texto, los colores, la
imagen de fondo y el logo. Las imágenes salen de una carpeta, `Imágenes/JC Stream` si no se elige otra.
`ReadyScene.cpp` dibuja cada una como imagen en 16:9 y en 9:16, sin navegador ni internet, y `VerticalTwins` pone la
segunda en el lienzo vertical. Las tipografías, Marcellus y Crimson Text, están en `frontend/worship/fonts` con su
licencia OFL.

## Overlays

El panel **Overlays** pone sobre la imagen al aire nombres (pastor, pastores, quien dirige la alabanza, tema), franjas
(bienvenida, empezamos en breve, oración, ofrenda, aviso, despedida) y un marco. Un clic muestra y otro quita. A cada uno
se le cambian el texto, la foto, el lugar y los segundos que tarda en quitarse solo. **Estilo y logo** cambia el kit
(Clásico, Sobrio o Claro), los colores y el logo de todos. La lista está en `overlays.json`, en la carpeta de ajustes.

Los nombres se quitan al cambiar de escena, y el marco se esconde en las escenas que llenan la pantalla. `Overlay.cpp`
los dibuja en 16:9 y en 9:16, sin navegador ni internet. `OverlayOutput` los pone en un canal de salida por encima de las
escenas, así que salen igual en la transmisión, la grabación y el ensayo, y no cambian las fuentes de nadie.

## Cuenta regresiva

**Agregar botón → Cuenta regresiva con mi video**, en el panel Servicio, crea una escena con el video elegido
(`Countdown`). Cada vez que sale al aire empieza desde el principio, y cuando termina pasa sola a la escena o cámara
elegida. El panel muestra cuánto falta. En el lienzo vertical el video se ve entero, para no cortar los números. La
consola no suena en esa escena, porque el video trae su propio sonido.

## Retraso de la transmisión

El menú **Retraso** muestra y cambia cuántos segundos sale más tarde toda la transmisión. Es el mismo ajuste de
**Ajustes → Avanzado**, se guarda en el perfil y vale para todas las plataformas del panel Multistream. Se aplica al
empezar a transmitir. Al detener, primero se envía lo que el retraso tiene guardado; **Cortar ahora** lo descarta.

## Ensayo

**Ensayar sin transmitir**, en el panel Multistream, codifica lo mismo que saldría en vivo pero lo graba en la carpeta
`ensayo` de los ajustes, sin conectarse a ninguna plataforma (`Rehearsal`). Mientras dura, ningún botón ni atajo puede
iniciar una transmisión. Al terminar muestra el video de cada plataforma y revisa el sonido, los cuadros perdidos y la
velocidad de subida, con consejos y ajustes sugeridos (`RehearsalReport`). La velocidad se mide enviando bytes al azar a
`speed.cloudflare.com`. Solo se guarda el último ensayo, de 15 minutos como máximo.

## Panel Servicio y JC Lyrics

**Preparar escenas** crea las cuatro escenas del culto y pide la cámara de cada una. La letra y los versículos
salen de [JC Lyrics](https://github.com/ejcervantesejce-ux/jc-lyrics), abierto en la misma computadora o en otra de
la red (**Buscar** la encuentra), con fuentes de navegador que apuntan a `/salida/…`. JC Lyrics no necesita ningún
cambio. Si la red se corta, la letra que estaba al aire se queda y las páginas se vuelven a cargar cuando regresa.

Hasta tres iPhone envían su video por Wi-Fi con la app Blackmagic Camera (`PhoneCamera`). Cada uno llama por SRT a su
propio puerto UDP, del 5001 al 5003, y **Conectar iPhone** le da los ajustes con un código QR. Llega con cerca de un
segundo de retraso; **Atrasar el sonido** ajusta los micrófonos.

En el lienzo vertical la letra no se recorta: `VerticalTwins` pone en su lugar la versión 9:16 que da JC Lyrics.

Con **Seguir a la persona**, en el panel Vertical, el recorte acompaña a quien predica y lo deja en el centro:
`FaceFinder` busca las caras con [libfacedetection](deps/libfacedetection), en la misma computadora, y
`SubjectFollower` mueve la imagen con suavidad. Solo busca en las escenas que tienen una cámara o un video.

Las escenas y fuentes se reconocen por una marca en sus ajustes privados, así que se pueden renombrar y editar.

## Sonido: JC Audio y Volumen final

**JC Audio** es un filtro de audio con ecualizador de 6 puntos que se mueven sobre la curva, corte de graves, reducción de
ruido, suavizador de eses y compresor, con ajustes listos para prédica, canto, música y consola. El panel **Volumen final**
mide la mezcla en LUFS y baja los picos que pasan de −1 dB en todas las salidas (`obs_set_master_audio_callback`, en libobs).

El procesamiento está en `shared/jc-audio`, sin depender de OBS. `test/audio/medir.c` lo mide y lo compara con los
filtros de OBS:

```sh
gcc -O2 -Ishared/jc-audio test/audio/medir.c -lm -o /tmp/medir && /tmp/medir
```

## Consola por USB (ASIO) y plugins VST3

En Windows, con el driver ASIO de la consola o interfaz instalado, agrega a una escena la fuente **Entrada ASIO**,
elige el driver y qué canal va a la izquierda y cuál a la derecha. Al guardar **Preparar escenas**, la fuente se
añade a las cuatro escenas del culto, para que el sonido no se corte al cambiar, y **Atrasar el sonido** también la ajusta.

Un plugin VST3 se agrega como filtro de audio. Se buscan en las carpetas normales del sistema.

Estos módulos (`win-asio`, `asio-output-ui`, `obs-vst3`) y el mezclador de monitoreo son los de OBS 33.1.0-beta1, copiados
commit por commit. Al pasar a OBS 33.1 estable hay que quedarse con la versión de OBS.

## Compilar

En GitHub: **Actions → Compilar → Run workflow**. Al terminar, los programas quedan en *Artifacts*, dentro de esa ejecución.
Los pasos locales son los mismos que los de OBS; su documentación original está en
[README.obs.rst](README.obs.rst).

## Diferencias con OBS

- Los ajustes y plugins están en `jc-stream`, no en `obs-studio`, así que ambos programas pueden convivir.
- Los textos con el nombre JC Stream están en `frontend/data/locale/jc`, encima de las traducciones de OBS.
- El idioma de fábrica es el español, sin importar el del sistema (`NATIVE_LANG` en `OBSApp.cpp`). Se cambia en Ajustes → General → Idioma.
- Están desactivados el actualizador, las novedades y el envío de registros, que usan servidores del Proyecto OBS.
- `JC_STREAM_VERSION`, en `cmake/common/bootstrap.cmake`, es la versión de esta aplicación.

## Traer mejoras de OBS

```sh
git remote add upstream https://github.com/obsproject/obs-studio.git
git fetch upstream tag <versión>
git merge <versión>   # y actualizar OBS_VERSION_OVERRIDE en bootstrap.cmake
```

## Licencia

El código de JC Stream es GNU GPL, versión 2 o posterior. Ver [COPYING](COPYING) y [AUTHORS](AUTHORS).

Los módulos ASIO y VST3 son GNU GPL, versión 3 o posterior, así que los programas compilados que los incluyen se
distribuyen con la [versión 3](plugins/win-asio/data/COPYING.GPLv3). ASIO es una marca de Steinberg Media Technologies GmbH.
