// Mock WebHID device backed by the real firmware protocol handler (build/proto_bridge).
import { spawn } from "node:child_process";

export function startBridge(imagePath, { dropNext = 0, delayMs = 0 } = {}) {
  const child = spawn("build/proto_bridge", imagePath ? [imagePath] : [], { stdio: ["pipe", "pipe", "inherit"] });
  const listeners = new Set();
  let buf = Buffer.alloc(0);
  const hid = {
    drop: dropNext, // number of upcoming responses to swallow
    sent: 0,
    addEventListener(type, fn) { if (type === "inputreport") listeners.add(fn); },
    removeEventListener(type, fn) { listeners.delete(fn); },
    async sendReport(id, data) {
      if (id !== 0 || data.length !== 64) throw new Error("bad report");
      hid.sent++;
      child.stdin.write(Buffer.from(data));
    },
    stop() { child.kill(); },
  };
  child.stdout.on("data", (chunk) => {
    buf = Buffer.concat([buf, chunk]);
    while (buf.length >= 64) {
      const pkt = new Uint8Array(buf.subarray(0, 64));
      buf = buf.subarray(64);
      if (hid.drop > 0) { hid.drop--; continue; }
      const emit = () => {
        // A real gamepad report on the other interface must be ignored.
        for (const fn of listeners) fn({ data: new DataView(new Uint8Array(11).buffer) });
        for (const fn of listeners) fn({ data: new DataView(pkt.buffer) });
      };
      delayMs ? setTimeout(emit, delayMs) : emit();
    }
  });
  return hid;
}
