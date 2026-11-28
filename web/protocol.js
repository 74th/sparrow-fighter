// Sparrow Fighter configuration protocol v1 (see firmware/config_proto.h).
// DOM-free so that it can be tested in Node with a mock HIDDevice.

export const FILTER = { vendorId: 0xcafe, productId: 0x4011, usagePage: 0xff5f, usage: 0x01 };
export const PACKET = 64;
export const PROFILES = 4;
export const NAME_LEN = 24;
export const ROWS = 5;
export const COLS = 14;
export const CELLS = ROWS * COLS;
export const INPUTS = CELLS + 2; // + Nunchuk C, Z
export const INPUT_C = CELLS;
export const INPUT_Z = CELLS + 1;
export const BLOB_SIZE = 4 + PROFILES * (NAME_LEN + INPUTS);
export const MAX_CHUNK = 48;

export const ACT = { NONE: 0, UP: 1, DOWN: 2, LEFT: 3, RIGHT: 4, BUTTON_BASE: 0x10, BUTTON_COUNT: 16 };
export const CMD = { HELLO: 1, READ: 2, BEGIN: 3, WRITE: 4, COMMIT: 5, SET_ACTIVE: 6 };
export const STATUS = { OK: 0, BAD_CMD: 1, BAD_ARG: 2, BAD_STATE: 3, STALE: 4, INVALID: 5, FLASH: 6 };
export const STORAGE = { LOADED: 0, EMPTY: 1, RECOVERED: 2 };

export class ProtocolError extends Error {
  constructor(message, { status = null, kind = "protocol" } = {}) {
    super(message);
    this.name = "ProtocolError";
    this.status = status;
    this.kind = kind; // "protocol" | "timeout" | "closed"
  }
  get stale() { return this.status === STATUS.STALE; }
}

let crcTable;
export function crc32(bytes) {
  if (!crcTable) {
    crcTable = new Uint32Array(256);
    for (let n = 0; n < 256; n++) {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      crcTable[n] = c >>> 0;
    }
  }
  let crc = 0xffffffff;
  for (const b of bytes) crc = crcTable[(crc ^ b) & 0xff] ^ (crc >>> 8);
  return (crc ^ 0xffffffff) >>> 0;
}

export const actionValid = (a) => (a >= 0 && a <= ACT.RIGHT) || (a >= ACT.BUTTON_BASE && a < ACT.BUTTON_BASE + ACT.BUTTON_COUNT);
export const buttonAction = (n) => ACT.BUTTON_BASE + n - 1; // n: 1-based

// ---- names -----------------------------------------------------------------

/** UTF-8 bytes of `name`, cut at a character boundary to at most NAME_LEN-1 bytes. */
export function encodeName(name) {
  const enc = new TextEncoder();
  let out = "";
  let used = 0;
  for (const ch of String(name).replace(/[\u0000-\u001f\u007f-\u009f]/g, "")) {
    const n = enc.encode(ch).length;
    if (used + n > NAME_LEN - 1) break;
    out += ch;
    used += n;
  }
  return enc.encode(out);
}
export const clampName = (name) => new TextDecoder().decode(encodeName(name));
export function nameBytesUsed(name) { return encodeName(name).length; }

// ---- blob ------------------------------------------------------------------

/** config: { active, profiles: [{ name, actions: number[INPUTS] }] } */
export function encodeConfig(config) {
  if (config.profiles.length !== PROFILES) throw new RangeError("profile count");
  const out = new Uint8Array(BLOB_SIZE);
  out[0] = config.active;
  let p = 4;
  for (const prof of config.profiles) {
    const name = encodeName(prof.name);
    if (name.length === 0) throw new RangeError("プロファイル名が空です");
    out.set(name, p);
    p += NAME_LEN;
    if (prof.actions.length !== INPUTS) throw new RangeError("action count");
    for (const a of prof.actions) {
      if (!actionValid(a)) throw new RangeError("invalid action " + a);
      out[p++] = a;
    }
  }
  return out;
}

export function decodeConfig(blob) {
  if (blob.length !== BLOB_SIZE) throw new ProtocolError("設定データの長さが不正です");
  const dec = new TextDecoder("utf-8", { fatal: true });
  const profiles = [];
  let p = 4;
  for (let i = 0; i < PROFILES; i++) {
    const field = blob.subarray(p, p + NAME_LEN);
    const end = field.indexOf(0);
    let name;
    try { name = dec.decode(field.subarray(0, end < 0 ? NAME_LEN : end)); }
    catch { throw new ProtocolError("プロファイル名が不正です"); }
    p += NAME_LEN;
    const actions = Array.from(blob.subarray(p, p + INPUTS));
    p += INPUTS;
    if (!actions.every(actionValid)) throw new ProtocolError("割り当て値が不正です");
    profiles.push({ name, actions });
  }
  if (blob[0] >= PROFILES) throw new ProtocolError("有効プロファイルが不正です");
  return { active: blob[0], profiles };
}

/** The factory layout (must match cfg_default in firmware/config.c). */
export function defaultProfile(name) {
  const a = new Array(INPUTS).fill(ACT.NONE);
  a[1 * COLS + 2] = ACT.UP;
  a[2 * COLS + 1] = ACT.LEFT;
  a[2 * COLS + 2] = ACT.DOWN;
  a[2 * COLS + 3] = ACT.RIGHT;
  for (let row = 0; row < 2; row++) for (let col = 0; col < 6; col++) a[row * COLS + col + 8] = buttonAction(row * 6 + col + 1);
  a[INPUT_C] = buttonAction(13);
  a[INPUT_Z] = buttonAction(14);
  return { name, actions: a };
}

// ---- device ----------------------------------------------------------------

const u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;
const put32 = (b, o, v) => { for (let i = 0; i < 4; i++) b[o + i] = (v >>> (8 * i)) & 0xff; };

const MESSAGES = {
  [STATUS.BAD_CMD]: "デバイスが未対応のコマンドです",
  [STATUS.BAD_ARG]: "デバイスが要求を拒否しました（引数が不正）",
  [STATUS.BAD_STATE]: "デバイスの状態が不正です。もう一度お試しください",
  [STATUS.STALE]: "デバイスの設定が他で更新されています。再読み込みしてください",
  [STATUS.INVALID]: "デバイスが設定内容を拒否しました",
  [STATUS.FLASH]: "デバイスのフラッシュ書き込みに失敗しました",
};

/** Request/response client over a WebHID-like object. */
export class ConfigDevice {
  /** @param hid object with sendReport(id, data), addEventListener/removeEventListener */
  constructor(hid, { timeoutMs = 2000, saveTimeoutMs = 8000 } = {}) {
    this.hid = hid;
    this.timeoutMs = timeoutMs;
    this.saveTimeoutMs = saveTimeoutMs;
    this.seq = 0;
    this.pending = null;
    this.queue = Promise.resolve();
    this.closed = false;
    this.onReport = (event) => this.#receive(event);
    hid.addEventListener("inputreport", this.onReport);
  }

  close() {
    this.closed = true;
    this.hid.removeEventListener("inputreport", this.onReport);
    if (this.pending) this.pending.reject(new ProtocolError("デバイスが切断されました", { kind: "closed" }));
  }

  #receive(event) {
    const data = new Uint8Array(event.data.buffer, event.data.byteOffset, event.data.byteLength);
    if (data.length !== PACKET || !this.pending) return; // e.g. gamepad reports
    const p = this.pending;
    if (data[0] !== p.cmd || data[1] !== p.seq) return; // stale or foreign response
    this.pending = null;
    clearTimeout(p.timer);
    p.resolve(data);
  }

  /** Serialized: one request in flight at a time. */
  request(cmd, args = [], timeoutMs = this.timeoutMs) {
    const run = () => this.#send(cmd, args, timeoutMs);
    const result = this.queue.then(run, run);
    this.queue = result.catch(() => {});
    return result;
  }

  async #send(cmd, args, timeoutMs) {
    if (this.closed) throw new ProtocolError("デバイスが切断されています", { kind: "closed" });
    const req = new Uint8Array(PACKET);
    this.seq = (this.seq % 255) + 1;
    req[0] = cmd;
    req[1] = this.seq;
    req.set(args, 2);
    const seq = this.seq;
    const response = new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        if (this.pending && this.pending.seq === seq) this.pending = null;
        reject(new ProtocolError("デバイスから応答がありません", { kind: "timeout" }));
      }, timeoutMs);
      this.pending = { cmd, seq, resolve, reject, timer };
    });
    response.catch(() => {}); // the awaited copy below still throws
    try {
      await this.hid.sendReport(0, req);
    } catch (e) {
      const p = this.pending;
      if (p) { clearTimeout(p.timer); this.pending = null; }
      response.catch(() => {});
      throw new ProtocolError("送信に失敗しました: " + (e && e.message ? e.message : e), { kind: "closed" });
    }
    const r = await response;
    if (r[2] !== STATUS.OK) throw new ProtocolError(MESSAGES[r[2]] || "不明なエラー (" + r[2] + ")", { status: r[2] });
    return r;
  }

  async hello() {
    const r = await this.request(CMD.HELLO);
    const info = {
      version: r[3], profiles: r[4], nameLen: r[5], rows: r[6], cols: r[7],
      active: r[8], storage: r[9], blobSize: r[10] | (r[11] << 8), revision: u32(r, 12), maxChunk: r[16],
    };
    if (info.version !== 1) throw new ProtocolError(`未対応のプロトコルバージョンです (${info.version})。ファームウェアまたはこのページを更新してください`);
    if (info.profiles !== PROFILES || info.nameLen !== NAME_LEN || info.rows !== ROWS || info.cols !== COLS || info.blobSize !== BLOB_SIZE || info.maxChunk < 1 || info.maxChunk > MAX_CHUNK)
      throw new ProtocolError("デバイスの構成がこのページと一致しません");
    return info;
  }

  async readBlob() {
    const blob = new Uint8Array(BLOB_SIZE);
    for (let off = 0; off < BLOB_SIZE; off += MAX_CHUNK) {
      const len = Math.min(MAX_CHUNK, BLOB_SIZE - off);
      const r = await this.request(CMD.READ, [off & 0xff, off >> 8, len]);
      if (r[3] !== (off & 0xff) || r[4] !== off >> 8 || r[5] !== len) throw new ProtocolError("読み取り応答が不正です");
      blob.set(r.subarray(6, 6 + len), off);
    }
    return blob;
  }

  /** Reads HELLO + blob; retries once if the revision changes mid-read. */
  async load() {
    for (let attempt = 0; attempt < 3; attempt++) {
      const info = await this.hello();
      const config = decodeConfig(await this.readBlob());
      const again = await this.hello();
      if (again.revision === info.revision) return { info: again, config };
    }
    throw new ProtocolError("読み取り中に設定が変更されました。もう一度お試しください");
  }

  /** Saves config guarded by `revision`; verifies by reading back. Returns the new revision. */
  async save(config, revision) {
    const blob = encodeConfig(config);
    const rev = new Uint8Array(4);
    put32(rev, 0, revision);
    await this.request(CMD.BEGIN, rev);
    for (let off = 0; off < blob.length; off += MAX_CHUNK) {
      const chunk = blob.subarray(off, Math.min(off + MAX_CHUNK, blob.length));
      await this.request(CMD.WRITE, [off & 0xff, off >> 8, chunk.length, ...chunk]);
    }
    const commit = new Uint8Array(10);
    put32(commit, 0, revision);
    commit[4] = blob.length & 0xff;
    commit[5] = blob.length >> 8;
    put32(commit, 6, crc32(blob));
    let r;
    try {
      r = await this.request(CMD.COMMIT, commit, this.saveTimeoutMs);
    } catch (e) {
      if (e.kind === "timeout") throw new ProtocolError("保存の応答がありません。結果を確認するため再読み込みしてください", { kind: "timeout" });
      throw e;
    }
    const newRevision = u32(r, 3);
    const back = await this.readBlob();
    if (back.length !== blob.length || back.some((v, i) => v !== blob[i])) throw new ProtocolError("保存後の読み戻しが一致しません");
    return newRevision;
  }

  async setActive(index, revision) {
    const args = new Uint8Array(5);
    put32(args, 0, revision);
    args[4] = index;
    const r = await this.request(CMD.SET_ACTIVE, args, this.saveTimeoutMs);
    return u32(r, 3);
  }
}
