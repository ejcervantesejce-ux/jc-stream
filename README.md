# JC Stream

Programa para grabar y transmitir en directo a varias plataformas a la vez, para Windows y Mac.

JC Stream está basado en [OBS Studio](https://github.com/obsproject/obs-studio) 33.0.3, del
Proyecto OBS y sus colaboradores. No está afiliado al Proyecto OBS ni cuenta con su respaldo.

## Estado

- [x] Base de OBS con nombre, icono, carpeta de ajustes y cámara virtual propios.
- [x] Panel de multistream y formato vertical.
- [ ] Cuentas de cada plataforma y chat unido.
- [ ] Instalador firmado y actualizaciones automáticas.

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
