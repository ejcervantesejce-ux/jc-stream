/* Las apps de JC Hub. Para sumar una app nueva basta con agregarla aquí.
   fuente.manifiesto: latest.yml que publica electron-builder junto al instalador.
   fuente.zip:        la app no tiene descarga pública; se instala eligiendo su archivo .zip. */
module.exports = [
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
    fuente: { zip: /^jc-stream-(\d+(?:\.\d+)+).*\.zip$/i, dentro: 'bin/64bit/JCStream.exe' },
  },
];
