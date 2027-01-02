/* Dibuja el estado que manda el programa. Los nombres vienen de otras computadoras: siempre como texto, nunca como HTML. */
const $ = id => document.getElementById(id);

function crear(etiqueta, propiedades = {}, ...hijos) {
  const nodo = Object.assign(document.createElement(etiqueta), propiedades);
  nodo.append(...hijos.filter(Boolean));
  return nodo;
}

async function pedir(nombre, dato) {
  $('error').hidden = true;
  const r = await hub.accion(nombre, dato);
  if (r.error) { $('error').textContent = r.error; $('error').hidden = false; }
  return r.ok;
}

const boton = (texto, accion, dato, principal, clave) =>
  crear('button', { textContent: texto, className: principal ? 'principal' : '', onclick: () => pedir(accion, dato), id: `${accion}-${clave || dato}` });

// ------------------------------------------------ apps
function dibujarApp(a, e) {
  const instalar = a.desdeArchivo ? 'instalarArchivo' : 'instalar';
  let detalle = a.version ? `Versión ${a.version}` : 'Instalada';
  if (e.preparando) detalle = 'Revisando…';
  else if (a.tarea) detalle = a.tarea.progreso === null ? 'Instalando…' : `Descargando… ${Math.round(a.tarea.progreso * 100)} %`;
  else if (a.abierta) {
    detalle = ['Abierta', a.version && `versión ${a.version}`, a.nueva && `ciérrala para actualizar a la ${a.nueva}`].filter(Boolean).join(' · ');
  } else if (!e.windows) detalle = 'Por ahora, solo en Windows';
  else if (!a.instalada) detalle = a.sinPublicar ? 'Su descarga todavía no está publicada' : a.disponible ? `Sin instalar · versión ${a.disponible}` : 'Sin instalar';
  else if (a.privada) detalle += ' · tu versión privada, JC Hub no la cambia';
  else if (a.nueva) detalle += ` · hay una nueva: ${a.nueva}`;
  else if (a.version && a.version === a.disponible) detalle += ' · al día';

  const pie = crear('div', { className: 'pie' }, crear('span', { className: `detalle${a.abierta && !a.tarea ? ' vivo' : ''}`, textContent: detalle }));
  if (!e.preparando && !a.tarea && e.windows) {
    if (a.instalada && a.desdeArchivo && !a.abierta) pie.append(boton('Actualizar desde archivo…', instalar, a.id));
    if (a.nueva && !a.abierta) pie.append(boton('Actualizar', instalar, a.id));
    if (a.instalada) pie.append(boton('Abrir', 'abrir', a.id, true));
    else if (a.desdeArchivo || !a.sinPublicar) pie.append(boton(a.desdeArchivo ? 'Instalar desde archivo…' : 'Instalar', instalar, a.id, true));
  }

  const barra = a.tarea && crear('progress', { max: 1 });
  if (barra && a.tarea.progreso !== null) barra.value = a.tarea.progreso;
  return crear('article', { className: 'app' },
    a.icono ? crear('img', { src: a.icono, alt: '' }) : crear('div', { className: 'sin-icono', textContent: a.nombre.replace(/^JC /, '')[0] }),
    crear('h3', { textContent: a.nombre }), crear('p', { textContent: a.descripcion }),
    crear('ul', { className: 'para', ariaLabel: 'Dispositivos' }, ...a.dispositivos.map(d => crear('li', { textContent: d }))), pie, barra,
    a.otras.length && crear('div', { className: 'otras' }, ...a.otras.map(d => crear('div', {},
      crear('b', { textContent: `Para ${d.para}` }), crear('span', { textContent: `Versión ${d.version}` }),
      crear('button', { textContent: 'Descargar', ariaLabel: `Descargar ${a.nombre} para ${d.para}`, id: `otra-${a.id}-${d.para}`, onclick: () => abrirOtra(a, d) })))));
}

/** La descarga para otro dispositivo: desde aquí o, en Android, con la cámara. */
function abrirOtra(a, d) {
  $('t-otra').textContent = `${a.nombre} ${d.version} para ${d.para}`;
  $('pasos-otra').textContent = d.pasos;
  $('qr-otra').hidden = !d.qr;
  if (d.qr) $('qr-otra').src = d.qr;
  $('enlace-otra').href = d.url;
  $('dialogo-otra').showModal();
}

function textoRevision({ revisado, apps, hub }) {
  if (!revisado) return '';
  if (revisado.fallaron.length) return `No pude revisar ${revisado.fallaron.join(', ')}. Comprueba el internet e inténtalo otra vez.`;
  const hora = new Date(revisado.hora).toLocaleTimeString('es', { hour: 'numeric', minute: '2-digit' });
  return `${hub.nueva || apps.some(a => a.nueva) ? 'Hay versiones nuevas.' : 'No hay versiones nuevas.'} Revisado a las ${hora}.`;
}

// ------------------------------------------------ conexión
function textoConexion(e) {
  const { estado, destino } = e.puente;
  if (!destino) {
    return e.lyricsAqui ? ['bien', 'JC Lyrics está abierto en esta computadora', 'JC Stream lo usa directamente. Las otras computadoras con JC Hub también pueden conectarse a él.'] : null;
  }
  const pc = e.computadoras.find(c => c.clave === destino.clave);
  if (estado === 'conectado') return ['bien', `Conectado a JC Lyrics en ${destino.nombre}`, 'Abre JC Stream: la letra ya le llega. Deja JC Hub abierto durante el culto.'];
  if (estado === 'ocupado') return ['mal', 'JC Lyrics también está abierto en esta computadora', `Ciérralo para poder usar el de ${destino.nombre}.`];
  if (pc && pc.conHub && !pc.lyricsAbierto) return ['mal', `JC Lyrics está cerrado en ${destino.nombre}`, 'Ábrelo allá y se conecta solo.'];
  return ['mal', `Buscando a ${destino.nombre}…`, 'Se conecta solo en cuanto conteste. Revisa que las dos computadoras estén en la misma red, por Wi-Fi o por cable.'];
}

function dibujarPc(pc, e) {
  const elegida = !!e.puente.destino && e.puente.destino.clave === pc.clave;
  const partes = [];
  if (pc.lyrics) partes.push('JC Lyrics abierto');
  else if (pc.lyricsAbierto) partes.push('JC Lyrics abierto, pero el firewall de esa computadora no deja llegar a él');
  if (pc.stream) partes.push('JC Stream abierto');
  if (pc.usaLyricsDe === e.miId) partes.push('usa el JC Lyrics de esta computadora');
  if (!partes.length) partes.push('Sin apps abiertas');
  let accion = null;
  if (elegida) accion = boton('Desconectar', 'desconectar', undefined, false, pc.clave);
  else if (pc.lyrics) accion = boton('Conectar', 'conectar', pc.clave, true);
  return crear('article', { className: `pc${elegida ? ' elegida' : ''}` },
    crear('div', {}, crear('h3', { textContent: pc.nombre }), crear('p', { textContent: partes.join(' · ') })), accion);
}

let anterior = '';
function dibujar(e) {
  const ahora = JSON.stringify(e);
  if (ahora === anterior) return;
  anterior = ahora;
  // Al volver a dibujar, el teclado se queda en el mismo botón
  const enfocado = document.activeElement && document.activeElement.id;

  if (enfocado !== 'nombre') $('nombre').value = e.nombre;
  $('apps').replaceChildren(...e.apps.map(a => dibujarApp(a, e)));

  $('buscar-versiones').disabled = e.revisando;
  $('buscar-versiones').textContent = e.revisando ? 'Buscando…' : 'Buscar actualizaciones';
  $('revision').textContent = textoRevision(e);

  const conexion = textoConexion(e);
  $('conexion').className = conexion ? conexion[0] : '';
  $('conexion').replaceChildren(...(conexion ? [crear('strong', { textContent: conexion[1] }), conexion[2]] : []));
  // Si la computadora elegida no está a la vista, igual se puede desconectar
  const pcs = [...e.computadoras];
  const d = e.puente.destino;
  if (d && !pcs.some(c => c.clave === d.clave)) pcs.unshift({ clave: d.clave, nombre: d.nombre, ips: [] });
  $('computadoras').replaceChildren(...pcs.map(pc => dibujarPc(pc, e)));

  $('version').textContent = e.hub.version;
  $('hub-nuevo').hidden = !e.hub.nueva;
  if (e.hub.nueva) {
    const { tarea } = e.hub;
    const texto = !tarea ? `Hay una versión nueva de JC Hub: ${e.hub.nueva}` :
      tarea.progreso === null ? 'Preparando la actualización…' : `Descargando JC Hub… ${Math.round(tarea.progreso * 100)} %`;
    $('hub-nuevo').replaceChildren(crear('span', { textContent: texto }), ...(tarea ? [] : [boton('Actualizar', 'actualizarHub', undefined, true, 'hub')]));
  }

  $('buscar').disabled = e.buscando;
  $('buscar').textContent = e.buscando ? 'Buscando…' : 'Buscar';
  $('vacio').textContent = pcs.length || e.buscando ? '' :
    'No encontré otra computadora. Abre JC Hub o JC Lyrics en la otra, conéctala a la misma red y presiona Buscar. Si Windows pregunta por la red, elige Permitir.';

  if (enfocado && document.getElementById(enfocado)) document.getElementById(enfocado).focus();
}

$('buscar').onclick = () => pedir('buscar');
$('buscar-versiones').onclick = () => pedir('buscarVersiones');
$('ayuda').onclick = () => $('dialogo-ayuda').showModal();
$('nombre').onchange = () => { pedir('nombre', $('nombre').value); $('nombre').blur(); };
$('nombre').onkeydown = ev => { if (ev.key === 'Enter') $('nombre').blur(); };
hub.alCambiar(dibujar);
pedir('estado').then(dibujar);
