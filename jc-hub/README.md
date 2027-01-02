# JC Hub

La "tienda" de las apps JC. Se instala igual en todas las computadoras y desde ahí se instalan, actualizan y abren
JC Lyrics, JC Stream y Backstage Tracks. Cada app dice para qué dispositivos es; las de Mac y Android se descargan desde ahí. También conecta JC Stream con el JC Lyrics de otra computadora, por Wi-Fi o por cable.

## Usarlo en dos computadoras

1. Instalar JC Hub en las dos. Si Windows pregunta por la red, elegir **Permitir**.
2. En la de las letras, abrir JC Lyrics desde JC Hub.
3. En la de la transmisión, presionar **Conectar** junto al nombre de la otra, y abrir JC Stream.

La elección se recuerda. Si la dirección cambia, o se pasa de Wi-Fi a cable, se vuelve a conectar sola.

## Cómo se conectan

- Cada JC Hub dice quién es en `http://<ip>:4050/jc-hub` (solo lectura) y se anuncia por UDP en el mismo puerto.
  El botón **Buscar** pregunta además a cada dirección de la red local, porque algunos Wi-Fi bloquean los anuncios.
- En la computadora de JC Stream, JC Hub abre un puente en `localhost:4000`, la dirección predeterminada de JC Stream, y lo pasa
  al JC Lyrics elegido. Solo escucha en esa computadora.
- JC Lyrics también usa el puerto 4000. Si se abre en la misma computadora, el puente le deja el lugar.

## Desarrollo

```sh
npm ci
npm start
npm test
npm run instalador   # Windows; queda en instaladores/
```

JC Lyrics y JC Stream se descargan de sus versiones públicas en GitHub. Mientras no haya ninguna de JC Stream, se instala
eligiendo su `.zip`. JC Hub busca versiones nuevas al abrirse, cada hora y con **Buscar actualizaciones**. Solo avisa: nunca
actualiza por su cuenta ni con la app abierta.

## Agregar una app

La lista está en `catalogo.json`. JC Hub lee la de `main` en GitHub, así que al unir el cambio la app aparece en todas las
computadoras, sin reinstalar JC Hub (el repositorio tiene que ser público).

1. Publicar la app en *Releases* de un repositorio público de la cuenta `ejcervantesejce-ux`. Las descargas de otra cuenta no se aceptan.
2. Poner su ícono, `.png` cuadrado, en `ui/`.
3. Agregarla a `catalogo.json`:
   - Con instalador de electron-builder, como JC Lyrics: `fuente.manifiesto` es su `latest.yml` y `nombreWindows`, el nombre con el que queda en Windows.
   - En `.zip`, como JC Stream: `fuente.publicaciones`, `etiqueta`, `archivo` (con `{version}`) y `dentro`, el programa que trae.

   - Con instalador de Inno Setup, como Backstage Tracks: igual que con electron-builder, más `"instalador": "inno"`.
   - Para Mac o Android: `dispositivos`, cada uno con `para`, `pasos` y su `manifiesto`. JC Hub muestra la descarga y, en Android, un código QR.
   - Si en algunas computadoras hay una versión privada que no se debe reemplazar: `privadaSiTrae`, una carpeta que solo trae esa.

Backstage Tracks se publica en la rama `jc-hub` de `jc-tracks-descargas`: los instaladores públicos y un `.yml` por dispositivo
(`version`, `path` y `sha512` en base64).

## Publicar una versión

En GitHub: **Actions → Publicar → Run workflow**, y elegir la app. Publica en *Releases* la última compilación correcta de `main`.
Es siempre a mano: nada se publica solo. JC Hub avisa cuando hay una versión nueva, de las apps o de sí mismo, y se actualiza con un botón.

El ícono está en `recursos/` (`icono.ico` y `icono.png`) y el logo de la ventana en `ui/logo.svg`.

## Licencia

GNU GPL versión 2 o posterior, la misma de JC Stream. El texto está en `LICENSE`.
