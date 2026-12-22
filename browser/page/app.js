// Verbindet die Oberflaeche des Plugins (WebAssembly, gezeichnet in <canvas>) mit Maus, Tastatur, MIDI und dem Klang im AudioWorklet.
'use strict';
const stage = document.getElementById('stage'), startButton = document.getElementById('start'), statusText = document.getElementById('status'), typing = document.getElementById('typing');
const HOME = '/home/web_user', DATA = HOME + '/.config/NeonForge';
let nf, node, audio, running = false, fit = 1, originX = 0, originY = 0;
const windows = new Map();

function fail(err) {
  console.error(err);
  startButton.classList.remove('gone');
  startButton.disabled = true;
  statusText.textContent = 'NeonForge konnte nicht starten: ' + (err && err.message || err);
}
const send = (message, transfer) => { if (node) node.port.postMessage(message, transfer || []); };

//------------------------------------------------------------------ Fenster der Oberflaeche
const hooks = {
  nfWindow(id, transparent, ignoresMouse) {
    const canvas = document.createElement('canvas');
    canvas.style.visibility = 'hidden';
    if (ignoresMouse) canvas.style.pointerEvents = 'none';
    stage.appendChild(canvas);
    windows.set(id, { id, canvas, transparent: !!transparent, ctx: canvas.getContext('2d', { alpha: !!transparent }) });
    canvas.dataset.id = id;
  },
  nfClose(id) { const w = windows.get(id); if (w) { w.canvas.remove(); windows.delete(id); } },
  nfPlace(id, x, y, width, height, scale) {
    const w = windows.get(id);
    if (w.canvas.width !== width * scale || w.canvas.height !== height * scale) { w.canvas.width = width * scale; w.canvas.height = height * scale; }
    Object.assign(w, { x, y, width, height });
    place(w);
  },
  nfShow(id, on) { windows.get(id).canvas.style.visibility = on ? 'visible' : 'hidden'; },
  nfAlpha(id, a) { windows.get(id).canvas.style.opacity = a; },
  nfRaise(id) { const c = windows.get(id).canvas; if (stage.lastChild !== c) stage.appendChild(c); },
  nfBlit(id, data, imgW, imgH, x, y, w, h) {
    const win = windows.get(id);
    if (!win.transparent) {
      win.ctx.putImageData(new ImageData(new Uint8ClampedArray(nf.HEAPU8.buffer, data, imgW * imgH * 4), imgW, imgH), 0, 0, x, y, w, h);
      return;
    }
    const part = win.ctx.createImageData(w, h), out = part.data, src = nf.HEAPU8;      // vormultipliziert -> einfache Deckkraft
    for (let row = 0, o = 0; row < h; row++)
      for (let i = data + ((y + row) * imgW + x) * 4, end = i + w * 4; i < end; i += 4, o += 4) {
        const a = src[i + 3];
        if (a) { const f = 255 / a; out[o] = src[i] * f; out[o + 1] = src[i + 1] * f; out[o + 2] = src[i + 2] * f; out[o + 3] = a; }
      }
    win.ctx.putImageData(part, x, y);
  },
  nfCursor(name) { stage.style.cursor = name; },
  nfCopy(text) { if (navigator.clipboard) navigator.clipboard.writeText(text).catch(() => {}); },
  nfText(on) { if (on) { typing.value = ' '; typing.focus({ preventScroll: true }); } else if (document.activeElement === typing) typing.blur(); },
  nfNote(note, velocity) { send({ type: 'midi', bytes: velocity > 0 ? [0x90, note, Math.max(1, Math.round(velocity * 127))] : [0x80, note, 0] }); },
  nfParams(from, ptr, count) { const values = nf.HEAPF32.slice(ptr / 4, ptr / 4 + count); send({ type: 'params', from, values }, [values.buffer]); },
  nfPreview(phrase) { send({ type: 'preview', phrase }); },
};

function place(w) {
  const s = w.canvas.style;
  s.left = originX + w.x * fit + 'px'; s.top = originY + w.y * fit + 'px'; s.width = w.width * fit + 'px'; s.height = w.height * fit + 'px';
}
function layout() {
  const W = nf._nf_ui_width(), H = nf._nf_ui_height();
  fit = Math.min(innerWidth / W, innerHeight / H, 2);
  nf._nf_ui_screen(Math.floor(innerWidth / fit), Math.floor(innerHeight / fit));
  for (const w of windows.values()) place(w);
}

//------------------------------------------------------------------ Maus und Finger
let touching = false;
const fingers = new Map();        // pointerId -> Nummer
const mods = (e) => (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) | (e.metaKey ? 8 : 0);
const buttons = (e) => (e.buttons & 1 ? 16 : 0) | (e.buttons & 2 ? 32 : 0) | (e.buttons & 4 ? 64 : 0);
const windowOf = (e) => Number(e.target.dataset && e.target.dataset.id) || 0;
const held = new Map();           // pointerId -> Fenster, in dem gedrueckt wurde

function pointer(e) {
  const isTouch = e.pointerType === 'touch', down = e.type === 'pointerdown', up = e.type === 'pointerup' || e.type === 'pointercancel';
  touching = isTouch;
  let id = held.get(e.pointerId) || windowOf(e);
  if (down && id) { held.set(e.pointerId, id); e.target.setPointerCapture(e.pointerId); }
  let finger = -1;
  if (isTouch) {
    if (down) { const used = new Set(fingers.values()); let n = 0; while (used.has(n)) n++; fingers.set(e.pointerId, n); }
    if (!fingers.has(e.pointerId)) return;
    finger = fingers.get(e.pointerId);
  }
  if (id && windows.has(id)) {
    const list = e.type === 'pointermove' && e.getCoalescedEvents ? e.getCoalescedEvents().slice(-1) : [];
    const p = list[0] || e, flags = up && isTouch ? mods(e) : isTouch ? mods(e) | 16 : mods(e) | buttons(e);
    nf._nf_ui_mouse(id, (p.clientX - originX) / fit, (p.clientY - originY) / fit, flags, finger);
    if (up && isTouch) nf._nf_ui_touch_end(id, finger);
  }
  if (up) { fingers.delete(e.pointerId); if (e.type === 'pointercancel' || !e.buttons) held.delete(e.pointerId); }
  if (down && !isTouch) e.preventDefault();
}
function listen() {
  for (const t of ['pointerdown', 'pointermove', 'pointerup', 'pointercancel']) stage.addEventListener(t, pointer);
  stage.addEventListener('contextmenu', (e) => e.preventDefault());
  stage.addEventListener('wheel', (e) => {
    e.preventDefault();
    const id = windowOf(e); if (!id) return;
    const unit = e.deltaMode === 1 ? 16 : 1;
    nf._nf_ui_wheel(id, (e.clientX - originX) / fit, (e.clientY - originY) / fit, -e.deltaX * unit / 400, -e.deltaY * unit / 400, e.deltaMode === 0 ? 1 : 0);
  }, { passive: false });
  addEventListener('keydown', key); addEventListener('keyup', key);
  addEventListener('paste', (e) => {
    if (!nf._nf_ui_typing()) return;
    const ptr = nf.stringToNewUTF8(e.clipboardData.getData('text')); nf._nf_ui_clipboard(ptr); nf._free(ptr);
    nf._nf_ui_key(1, 0x56, 0, 8); nf._nf_ui_key(0, 0x56, 0, 0);
    e.preventDefault();
  });
  // Text laeuft ueber ein unsichtbares Eingabefeld: so gehen Akzente, Emojis und die Bildschirmtastatur am Handy
  const insert = (text) => { for (const c of text || '') tap(c.toLowerCase().codePointAt(0), c.codePointAt(0)); typing.value = ' '; };
  typing.addEventListener('input', (e) => { if (e.isComposing) return; if (e.inputType === 'deleteContentBackward') { tap(8, 8); typing.value = ' '; } else insert(e.data); });
  typing.addEventListener('compositionend', (e) => insert(e.data));
  addEventListener('blur', () => nf._nf_ui_active(0));
  addEventListener('focus', () => nf._nf_ui_active(1));
  addEventListener('resize', layout);
  document.addEventListener('visibilitychange', () => { if (document.hidden) save(); });
}

//------------------------------------------------------------------ Tastatur
const X = 0x10000000;
const special = { Enter: 13, Escape: 27, Backspace: 8, Tab: 9, ' ': 32, ArrowLeft: 0x51 | X, ArrowUp: 0x52 | X, ArrowRight: 0x53 | X, ArrowDown: 0x54 | X,
  PageUp: 0x55 | X, PageDown: 0x56 | X, End: 0x57 | X, Home: 0x50 | X, Insert: 0x63 | X, Delete: 0xff | X };
const tap = (code, character) => { nf._nf_ui_key(1, code, character, 0); nf._nf_ui_key(0, code, 0, 0); };
const pressed = new Map();        // e.code -> gemeldeter Code, damit das Loslassen immer passt
function key(e) {
  if (!running || e.isComposing) return;
  const command = e.metaKey || e.ctrlKey;
  if (e.target === typing && e.type === 'keydown' && !command && !special[e.key]) return;            // kommt als input-Ereignis
  const typingNow = nf._nf_ui_typing();
  if (command && (!typingNow || !'acvxz'.includes(e.key.toLowerCase()) || e.key.toLowerCase() === 'v')) return;   // Browser-Kuerzel bleiben beim Browser
  const flags = mods(e);
  if (e.type === 'keyup') { const code = pressed.get(e.code); pressed.delete(e.code); nf._nf_ui_key(0, code || 0, 0, flags); return; }
  // JUCE will Buchstaben hier als kleine Codes; die Klaviatur prueft, ob genau diese Taste noch unten ist
  const code = special[e.key] || (e.key.length === 1 ? e.key.toLowerCase().codePointAt(0) : 0);
  if (code) pressed.set(e.code, code);
  const character = e.key.length === 1 && !command ? e.key.codePointAt(0) : 0;
  if (nf._nf_ui_key(1, code, character, flags) || typingNow || e.key === ' ') e.preventDefault();
}

//------------------------------------------------------------------ MIDI-Geraete
async function connectMidi() {
  if (!navigator.requestMIDIAccess) return;
  let access;
  try { access = await navigator.requestMIDIAccess(); } catch { return; }
  const refresh = () => {
    const names = [];
    for (const input of access.inputs.values()) if (input.state === 'connected') { names.push(input.name || 'MIDI'); input.onmidimessage = midi; }
    const ptr = nf.stringToNewUTF8(names.join('\n')); nf._nf_ui_midi_devices(ptr); nf._free(ptr);
  };
  access.onstatechange = refresh; refresh();
}
function midi(e) {
  const [status, d1, d2] = e.data, type = status & 0xf0;
  if (status >= 0xf0) return;
  if (type === 0x90 || type === 0x80) nf._nf_ui_note(d1, type === 0x90 ? d2 / 127 : 0);
  else send({ type: 'midi', bytes: [status, d1, d2 || 0] });
}

//------------------------------------------------------------------ Eigene Presets und Favoriten bleiben im Browser (IndexedDB)
const sync = (load) => new Promise((done) => nf.FS.syncfs(load, (err) => { if (err) console.warn(err); done(); }));
let saving = false;
async function save() { if (saving) return; saving = true; await sync(false); saving = false; }

//------------------------------------------------------------------ Start
async function startAudio() {
  audio = new AudioContext({ latencyHint: 'interactive' });
  const resumed = audio.resume();
  if (!audio.audioWorklet) throw new Error('Dieser Browser oder diese Adresse erlaubt kein AudioWorklet (https oder localhost noetig).');
  await audio.audioWorklet.addModule('neonforge-worklet.js');
  node = new AudioWorkletNode(audio, 'neonforge', { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { wasm: wasmBytes } });
  await new Promise((done, bad) => {
    node.onprocessorerror = () => { const e = new Error('Die Klangerzeugung ist abgestuerzt. Bitte die Seite neu laden.'); bad(e); fail(e); };
    node.port.onmessage = ({ data }) => {
      if (data.type === 'meters') { nf.HEAPF32.set(data.values, nf._nf_meters() / 4); nf._nf_ui_meters_arrived(); }
      else if (data.type === 'ready') done();
      else if (data.type === 'error') bad(new Error(data.text));
      else if (data.type === 'log') console.warn(data.text);
    };
    const all = nf._nf_param_values() / 4;               // alle Regler einmal hinueberschicken
    send({ type: 'params', from: 0, values: nf.HEAPF32.slice(all, all + nf._nf_param_count()) });
  });
  node.connect(audio.destination);
  await resumed;
}

let wasmBytes;
(async () => {
  const get = async (url) => { const r = await fetch(url); if (!r.ok) throw new Error(url + ': ' + r.status); return new Uint8Array(await r.arrayBuffer()); };
  const [wasm, regular, bold] = await Promise.all(['neonforge.wasm', 'fonts/NotoSans-Regular.ttf', 'fonts/NotoSans-Bold.ttf'].map(get));
  wasmBytes = wasm;
  nf = await createNeonForge({ ...hooks, wasmBinary: wasm, preRun: [(m) => {
    m.ENV.HOME = HOME; m.ENV.JUCE_FONT_PATH = '/fonts';
    m.FS.mkdirTree('/fonts'); m.FS.mkdirTree(DATA); m.FS.mkdirTree(HOME + '/.Trash');
    m.FS.writeFile('/fonts/NotoSans-Regular.ttf', regular); m.FS.writeFile('/fonts/NotoSans-Bold.ttf', bold);
    m.FS.mount(m.IDBFS, {}, DATA);
  }] });
  await sync(true);
  nf._nf_ui_start(0);
  layout(); listen();
  const frame = () => { nf._nf_ui_frame(); requestAnimationFrame(frame); };
  requestAnimationFrame(frame);
  setInterval(save, 3000);
  statusText.textContent = 'Klicken oder Taste drücken, um zu spielen';
  startButton.disabled = false;
  startButton.focus();
  startButton.onclick = async () => {
    startButton.disabled = true; statusText.textContent = 'Klang wird gestartet …';
    try { await startAudio(); } catch (err) { return fail(err); }
    running = true; startButton.classList.add('gone'); startButton.blur();
    connectMidi();
  };
  window.neonforge = { nf, get audio() { return audio; }, windows };      // fuer Pruefungen in der Konsole
})().catch(fail);
