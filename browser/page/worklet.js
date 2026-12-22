// Laeuft auf dem Audio-Thread des Browsers. build.sh setzt den Emscripten-Lader (createNeonForge) davor.
class NeonForgeWorklet extends AudioWorkletProcessor {
  constructor(options) {
    super();
    this.nf = null;
    this.waiting = [];                                   // Nachrichten, bevor der Klangkern bereit ist
    this.sinceMeters = 0;
    this.port.onmessage = (e) => (this.nf ? this.handle(e.data) : this.waiting.push(e.data));
    this.start(options.processorOptions.wasm).catch((err) => this.port.postMessage({ type: 'error', text: String(err && err.stack || err) }));
  }

  async start(bytes) {
    const nf = await createNeonForge({
      instantiateWasm: (imports, done) => {
        const module = new WebAssembly.Module(bytes);
        const instance = new WebAssembly.Instance(module, imports);
        done(instance, module);
        return instance.exports;
      },
      print: () => {}, printErr: (t) => this.port.postMessage({ type: 'log', text: t }),
    });
    nf._nf_audio_start(sampleRate, 128);
    this.values = nf._nf_param_values();
    this.meters = nf._nf_meters();
    this.meterSize = nf._nf_meter_size();
    this.nf = nf;
    for (const m of this.waiting) this.handle(m);
    this.waiting = [];
    this.port.postMessage({ type: 'ready' });
  }

  handle(m) {
    const nf = this.nf;
    if (m.type === 'params') {
      nf.HEAPF32.set(m.values, this.values / 4 + m.from);
      nf._nf_audio_params(m.from, m.values.length);
    } else if (m.type === 'midi') nf._nf_audio_midi(m.bytes[0], m.bytes[1] || 0, m.bytes[2] || 0, 0);
    else if (m.type === 'preview') nf._nf_audio_preview(m.phrase);
  }

  process(inputs, outputs) {
    const nf = this.nf, out = outputs[0];
    if (!nf) return true;
    const n = out[0].length;
    nf._nf_audio_render(n);
    for (let c = 0; c < out.length; c++) {
      const at = nf._nf_audio_channel(c & 1) / 4;
      out[c].set(nf.HEAPF32.subarray(at, at + n));
    }
    if ((this.sinceMeters += n) >= sampleRate / 40) {     // etwa 40-mal je Sekunde fuer Oszilloskop und Lauflichter
      this.sinceMeters = 0;
      nf._nf_audio_collect();
      const copy = nf.HEAPF32.slice(this.meters / 4, this.meters / 4 + this.meterSize);
      this.port.postMessage({ type: 'meters', values: copy }, [copy.buffer]);
    }
    return true;
  }
}
registerProcessor('neonforge', NeonForgeWorklet);
