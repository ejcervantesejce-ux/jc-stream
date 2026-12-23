/* Las apps de JC Hub. Para sumar una app nueva basta con agregarla aquí.
   fuente.manifiesto: latest.yml que publica electron-builder junto al instalador.
   fuente.publicaciones: versiones de GitHub cuya etiqueta empieza con fuente.etiqueta y que traen fuente.archivo.
   Si ese archivo es un .zip, fuente.dentro es el programa que trae. Mientras no haya ninguna versión publicada, la app se
   instala eligiendo su .zip. */
const PUBLICACIONES = 'https://api.github.com/repos/ejcervantesejce-ux/jc-stream/releases?per_page=30';

const catalogo = [
  {
    id: 'lyrics',
    nombre: 'JC Lyrics',
    descripcion: 'Letras, Biblia y anuncios para el proyector y la transmisión.',
    icono: 'jc-lyrics.png',
    programa: 'J.C. Lyrics.exe',
    nombreWindows: 'J.C. Lyrics',
    fuente: { manifiesto: 'https://github.com/ejcervantesejce-ux/jc-lyrics/releases/latest/download/latest.yml' },
  },
  {
    id: 'stream',
    nombre: 'JC Stream',
    descripcion: 'Transmite el culto a Facebook, Instagram, TikTok y YouTube a la vez.',
    icono: 'jc-stream.png',
    programa: 'JCStream.exe',
    fuente: {
      publicaciones: PUBLICACIONES,
      etiqueta: 'jc-stream-v',
      archivo: /^jc-stream-(\d+(?:\.\d+)+).*\.zip$/i,
      dentro: 'bin/64bit/JCStream.exe',
    },
  },
];

/* JC Hub mismo, para actualizarse. */
const hub = {
  id: 'hub',
  nombre: 'JC Hub',
  fuente: { publicaciones: PUBLICACIONES, etiqueta: 'jc-hub-v', archivo: /^JC-Hub-(\d+(?:\.\d+)+)-Windows\.exe$/ },
};

module.exports = { catalogo, hub };
