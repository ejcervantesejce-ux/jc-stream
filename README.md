# JC Stream

Programa para grabar y transmitir en directo a varias plataformas a la vez, para Windows y Mac.

JC Stream está basado en [OBS Studio](https://github.com/obsproject/obs-studio) 33.0.3, del
Proyecto OBS y sus colaboradores. No está afiliado al Proyecto OBS ni cuenta con su respaldo.

## Estado

- [x] Base de OBS con nombre, icono, carpeta de ajustes y cámara virtual propios.
- [x] Panel de multistream y formato vertical.
- [x] Panel Servicio: bienvenida, alabanza, prédica y versículo, con la letra de JC Lyrics.
- [x] Entrada y salida ASIO (Windows) y plugins VST3 (Windows y Mac), traídos de OBS 33.1.0-beta1.
- [x] Efecto de sonido propio (JC Audio) y volumen final con protección contra saturación.
- [ ] Cuentas de cada plataforma y chat unido.
- [ ] Instalador firmado y actualizaciones automáticas.

## Panel Servicio y JC Lyrics

**Preparar escenas** crea las cuatro escenas del culto y pide la cámara de cada una. La letra y los versículos
salen de [JC Lyrics](https://github.com/ejcervantesejce-ux/jc-lyrics), abierto en la misma computadora o en otra de
la red (**Buscar** la encuentra), con fuentes de navegador que apuntan a `/salida/…`. JC Lyrics no necesita ningún
cambio. Si la red se corta, la letra que estaba al aire se queda y las páginas se vuelven a cargar cuando regresa.

Hasta tres iPhone envían su video por Wi-Fi con la app Blackmagic Camera (`PhoneCamera`). Cada uno llama por SRT a su
propio puerto UDP, del 5001 al 5003, y **Conectar iPhone** le da los ajustes con un código QR. Llega con cerca de un
segundo de retraso; **Atrasar el sonido** ajusta los micrófonos.

En el lienzo vertical la letra no se recorta: `VerticalTwins` pone en su lugar la versión 9:16 que da JC Lyrics.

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
