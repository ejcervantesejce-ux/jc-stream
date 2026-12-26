# JC Stream

Programa para grabar y transmitir en directo a varias plataformas a la vez, para Windows y Mac.

JC Stream está basado en [OBS Studio](https://github.com/obsproject/obs-studio) 33.0.3, del
Proyecto OBS y sus colaboradores. No está afiliado al Proyecto OBS ni cuenta con su respaldo.

## Estado

- [x] Base de OBS con nombre, icono, carpeta de ajustes y cámara virtual propios.
- [x] Panel de multistream y formato vertical.
- [x] Panel Servicio: bienvenida, alabanza, prédica y versículo, con la letra de JC Lyrics.
- [ ] Cuentas de cada plataforma y chat unido.
- [ ] Instalador firmado y actualizaciones automáticas.

## Retraso de la transmisión

El menú **Retraso** muestra y cambia cuántos segundos sale más tarde toda la transmisión. Es el mismo ajuste de
**Ajustes → Avanzado**, se guarda en el perfil y vale para todas las plataformas del panel Multistream. Se aplica al
empezar a transmitir. Al detener, primero se envía lo que el retraso tiene guardado; **Cortar ahora** lo descarta.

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

GNU GPL, versión 2 o posterior. Ver [COPYING](COPYING) y [AUTHORS](AUTHORS).
