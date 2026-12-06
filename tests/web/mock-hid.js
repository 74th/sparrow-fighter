// Test-only WebHID mock with a tiny in-page implementation of protocol v4.
(() => {
  const BLOB = 986, NAME = 24, INPUTS = 72, PSIZE = NAME + 3 + INPUTS * 3;
  const crc = (b) => { let c = ~0; for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; } return ~c >>> 0; };
  const blob = new Uint8Array(BLOB);
  const names = ["Default", "Profile 2", "Profile 3", "Profile 4"];
  blob[1] = 0; blob[2] = 255; blob[3] = 1; // (0,0) switches profile; XInput default
  blob.set([43, 128, 213, 10, 100, 43, 128, 213, 10, 100], 976);
  const colors = [[0, 80, 255], [0, 200, 60], [255, 120, 0], [220, 0, 160]];
  names.forEach((n, i) => {
    const o = 4 + i * PSIZE;
    blob.set(new TextEncoder().encode(n), o);
    blob.set(colors[i], o + NAME);
    const a = (cell, v) => { const q = o + NAME + 3 + cell * 3; blob[q] = v & 255; blob[q + 1] = (v >> 8) & 255; blob[q + 2] = (v >> 16) & 255; };
    a(1 * 14 + 3, 1); a(2 * 14 + 2, 4); a(2 * 14 + 3, 2); a(2 * 14 + 4, 8);
    for (const [r, c, b] of [[0,11,12],[0,12,6],[0,13,7],[1,9,2],[1,10,3],[1,11,4],[1,12,5],[2,9,0],[2,10,1],[2,11,10],[2,12,11],[3,12,8],[3,13,9],[4,5,4],[4,6,10],[4,8,0],[4,9,1]]) a(r * 14 + c, 1 << (4 + b));
    a(70, 1 << 8); a(71, 1 << 14);
  });
  let revision = 0, staged = null, running = 0;
  const state = { device: null, failNextCommit: false, sent: 0, stick: null };
  const listeners = {};
  const u32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;
  const w32 = (b, o, v) => { for (let i = 0; i < 4; i++) b[o + i] = (v >>> 8 * i) & 255; };
  function handle(q) {
    const r = new Uint8Array(64); r[0] = q[0]; r[1] = q[1];
    switch (q[0]) {
      case 1: r.set([4, 4, 24, 5, 14, blob[0], revision ? 0 : 1, BLOB & 255, BLOB >> 8], 3); w32(r, 12, revision); r[16] = 48; r[17] = running; break;
      case 2: { const off = q[2] | q[3] << 8, len = q[4]; r[3] = q[2]; r[4] = q[3]; r[5] = len; r.set(blob.subarray(off, off + len), 6); break; }
      case 3: if (u32(q, 2) !== revision) r[2] = 4; else staged = new Uint8Array(0); break;
      case 4: { const off = q[2] | q[3] << 8, len = q[4]; if (!staged) r[2] = 3; else if (off !== staged.length) r[2] = 2; else staged = Uint8Array.from([...staged, ...q.subarray(5, 5 + len)]); break; }
      case 5:
        if (u32(q, 2) !== revision) r[2] = 4;
        else if (state.failNextCommit) { state.failNextCommit = false; r[2] = 6; }
        else if (!staged || staged.length !== BLOB || crc(staged) !== u32(q, 8)) r[2] = 2;
        else { blob.set(staged); revision++; w32(r, 3, revision); }
        break;
      case 6: if (u32(q, 2) !== revision) r[2] = 4; else if (q[6] > 3) r[2] = 2; else { blob[0] = q[6]; running = q[6]; revision++; w32(r, 3, revision); } break;
      case 7: if (state.stick) r.set([1, state.stick.x, state.stick.y], 3); break;
      default: r[2] = 1;
    }
    return r;
  }
  const device = {
    vendorId: 0xcafe, productId: 0x4011, opened: false,
    collections: [{ usagePage: 0xff5f, usage: 1 }],
    async open() { this.opened = true; },
    async close() { this.opened = false; },
    addEventListener(t, f) { (listeners[t] ||= new Set()).add(f); },
    removeEventListener(t, f) { listeners[t]?.delete(f); },
    async sendReport(id, data) {
      state.sent++;
      const res = handle(new Uint8Array(data));
      setTimeout(() => listeners.inputreport?.forEach((f) => f({ data: new DataView(res.buffer) })), 5);
    },
  };
  const hidTarget = new EventTarget();
  Object.defineProperty(navigator, "hid", {
    configurable: true,
    value: {
      requestDevice: async () => [device],
      getDevices: async () => [],
      addEventListener: (t, f) => hidTarget.addEventListener(t, f),
    },
  });
  window.__mock = {
    state, blob, device,
    disconnect() { hidTarget.dispatchEvent(Object.assign(new Event("disconnect"), { device })); },
    bumpRevision() { revision++; }, // simulates another tab saving
    setRunning(i) { running = i; }, // simulates a board-side profile switch
  };
})();
