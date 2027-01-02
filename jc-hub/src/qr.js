/* Código QR de una dirección, como imagen, para abrirla con la cámara del teléfono. */
const qrcode = require('qrcode-generator');

const hechos = new Map();   // el estado se manda a la ventana seguido: cada código se dibuja una vez

function codigoQr(texto) {
  if (!hechos.has(texto)) {
    const qr = qrcode(0, 'M');
    qr.addData(texto);
    qr.make();
    hechos.set(texto, qr.createDataURL(6, 24));
  }
  return hechos.get(texto);
}

module.exports = { codigoQr };
