// Sparrow Fighter configuration protocol v4 (see firmware/config_proto.h).
// DOM-free so that it can be tested in Node with a mock HIDDevice.

export const FILTER = { vendorId: 0xcafe, productId: 0x4011, usagePage: 0xff5f, usage: 0x01 };
export const FILTER_XINPUT = { ...FILTER, productId: 0x4012 };
export const PACKET = 64;
export const PROFILES = 4;
export const NAME_LEN = 24;
export const ROWS = 5;
export const COLS = 14;
export const CELLS = ROWS * COLS;
export const INPUTS = CELLS + 2; // + Nunchuk C, Z
export const INPUT_C = CELLS;
export const INPUT_Z = CELLS + 1;
export const BLOB_SIZE = 4 + PROFILES * (NAME_LEN + 3 + INPUTS * 3) + 10;
export const MAX_CHUNK = 48;

// An input maps to a set of outputs: a 24-bit mask.
export const ACT = { NONE: 0, UP: 1 << 0, DOWN: 1 << 1, LEFT: 1 << 2, RIGHT: 1 << 3, BUTTON_BASE: 4, BUTTON_COUNT: 16, VALID: 0x0fffff };
export const CMD = { HELLO: 1, READ: 2, BEGIN: 3, WRITE: 4, COMMIT: 5, SET_ACTIVE: 6, STICK: 7 };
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

export const actionValid = (a) => Number.isInteger(a) && a >= 0 && (a & ~ACT.VALID) === 0;
export const buttonAction = (n) => 1 << (ACT.BUTTON_BASE + n - 1); // n: 1-based
export const axisValid = (a) => [a.min, a.center, a.max, a.deadzone, a.saturation].every(Number.isInteger) &&
  a.min >= 0 && a.min < a.center && a.center < a.max && a.max <= 255 &&
  a.deadzone >= 0 && a.deadzone < a.saturation && a.saturation <= 100;
export function calibrateAxis(a, raw) {
  if (!axisValid(a)) return 0;
  const delta = raw - a.center;
  if (!delta) return 0;
  const range = delta < 0 ? a.center - a.min : a.max - a.center;
  const scaled = Math.abs(delta) * 100 - range * a.deadzone;
  if (scaled <= 0) return 0;
  return Math.sign(delta) * Math.min(127, Math.floor(scaled * 127 / (range * (a.saturation - a.deadzone))));
}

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

/** config: { active, nextKey, prevKey (input index or null), profiles: [{ name, color: [r,g,b], actions: number[INPUTS] }] } */
export function encodeConfig(config) {
  if (config.profiles.length !== PROFILES) throw new RangeError("profile count");
  if (!(config.active >= 0 && config.active < PROFILES)) throw new RangeError("active profile");
  const out = new Uint8Array(BLOB_SIZE);
  out[0] = config.active;
  if (![0, 1].includes(config.mode)) throw new RangeError("gamepad mode");
  out[3] = config.mode;
  for (const [i, key] of [[1, config.nextKey], [2, config.prevKey]]) {
    if (key === null) out[i] = 0xff;
    else if (Number.isInteger(key) && key >= 0 && key < INPUTS) out[i] = key;
    else throw new RangeError("switch key");
  }
  if (config.nextKey !== null && config.nextKey === config.prevKey) throw new RangeError("switch keys must differ");
  let p = 4;
  for (const prof of config.profiles) {
    const name = encodeName(prof.name);
    if (name.length === 0) throw new RangeError("プロファイル名が空です");
    out.set(name, p);
    p += NAME_LEN;
    if (prof.color.length !== 3 || !prof.color.every((v) => Number.isInteger(v) && v >= 0 && v <= 255)) throw new RangeError("color");
    out.set(prof.color, p);
    p += 3;
    if (prof.actions.length !== INPUTS) throw new RangeError("action count");
    for (const [n, a] of prof.actions.entries()) {
      if (!actionValid(a)) throw new RangeError("invalid action " + a);
      if (a && (n === config.nextKey || n === config.prevKey)) throw new RangeError("切替キーには割り当てできません");
      out[p++] = a & 0xff; out[p++] = (a >> 8) & 0xff; out[p++] = (a >> 16) & 0xff;
    }
  }
  if (!Array.isArray(config.axes) || config.axes.length !== 2 || !config.axes.every(axisValid)) throw new RangeError("スティック校正値が不正です");
  for (const a of config.axes) for (const k of ["min", "center", "max", "deadzone", "saturation"]) out[p++] = a[k];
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
    const color = Array.from(blob.subarray(p, p + 3));
    p += 3;
    const actions = [];
    for (let k = 0; k < INPUTS; k++, p += 3) actions.push(blob[p] | (blob[p + 1] << 8) | (blob[p + 2] << 16));
    if (!actions.every(actionValid)) throw new ProtocolError("割り当て値が不正です");
    profiles.push({ name, color, actions });
  }
  if (blob[0] >= PROFILES) throw new ProtocolError("有効プロファイルが不正です");
  const key = (v) => { if (v === 0xff) return null; if (v >= INPUTS) throw new ProtocolError("切替キーが不正です"); return v; };
  if (blob[3] > 1) throw new ProtocolError("ゲームパッドモードが不正です");
  const axes = Array.from({length: 2}, () => ({ min: blob[p++], center: blob[p++], max: blob[p++], deadzone: blob[p++], saturation: blob[p++] }));
  if (!axes.every(axisValid)) throw new ProtocolError("スティック校正値が不正です");
  return { active: blob[0], nextKey: key(blob[1]), prevKey: key(blob[2]), mode: blob[3], profiles, axes };
}

export const DEFAULT_COLORS = [[0, 80, 255], [0, 200, 60], [255, 120, 0], [220, 0, 160]];
export const colorToHex = (c) => "#" + c.map((v) => v.toString(16).padStart(2, "0")).join("");
export const hexToColor = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));

/** The factory layout (must match cfg_default in firmware/config.c). */
export function defaultProfile(name, index = 0) {
  const a = new Array(INPUTS).fill(ACT.NONE);
  a[1 * COLS + 3] = ACT.UP;
  a[2 * COLS + 2] = ACT.LEFT;
  a[2 * COLS + 3] = ACT.DOWN;
  a[2 * COLS + 4] = ACT.RIGHT;
  for (const [row, col, button] of [[0,11,13], [0,12,7], [0,13,8], [1,9,3], [1,10,4], [1,11,5], [1,12,6], [2,9,1], [2,10,2], [2,11,11], [2,12,12], [3,12,9], [3,13,10], [4,5,5], [4,6,11], [4,8,1], [4,9,2]]) a[row * COLS + col] = buttonAction(button);
  a[INPUT_C] = buttonAction(5);
  a[INPUT_Z] = buttonAction(11);
  return { name, color: [...DEFAULT_COLORS[index]], actions: a };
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
      active: r[8], storage: r[9], blobSize: r[10] | (r[11] << 8), revision: u32(r, 12), maxChunk: r[16], running: r[17],
    };
    if (info.version !== 4) throw new ProtocolError(`未対応のプロトコルバージョンです (${info.version})。ファームウェア（UF2）とこのページを同じ版に更新してください`);
    if (info.profiles !== PROFILES || info.nameLen !== NAME_LEN || info.rows !== ROWS || info.cols !== COLS || info.blobSize !== BLOB_SIZE || info.maxChunk < 1 || info.maxChunk > MAX_CHUNK || info.running >= PROFILES)
      throw new ProtocolError("デバイスの構成がこのページと一致しません");
    return info;
  }

  async stick() {
    const r = await this.request(CMD.STICK);
    if (r[3] > 1) throw new ProtocolError("スティック応答が不正です");
    return r[3] ? {x: r[4], y: r[5]} : null;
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
