// Im AudioWorklet fehlen einige Browser-Objekte, die der Emscripten-Lader erwartet.
globalThis.performance ??= { now: () => Date.now(), timeOrigin: 0 };
globalThis.crypto ??= { getRandomValues: (a) => { const b = new Uint8Array(a.buffer, a.byteOffset, a.byteLength); for (let i = 0; i < b.length; i++) b[i] = Math.random() * 256; return a; } };
globalThis.self ??= globalThis;
