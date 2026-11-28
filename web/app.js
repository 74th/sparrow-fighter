import * as P from "./protocol.js";
import { LAYOUT_KEYS } from "./layout.js";

const $ = (id) => document.getElementById(id);
const make = (tag, props = {}, ...kids) => { const e = document.createElement(tag); Object.assign(e, props); e.append(...kids); return e; };

const state = {
  phase: "disconnected", // disconnected | connecting | connected | lost
  busy: false,
  hid: null, dev: null,
  revision: 0, saved: null, draft: null,
  editing: 0, selected: null, // selected input index
  flash: "", // transient result text
};

// ---- helpers -----------------------------------------------------------------
const clone = (c) => structuredClone(c);
const dirty = () => state.draft && JSON.stringify(state.draft) !== JSON.stringify(state.saved);
const draftValid = () => state.draft.profiles.every((p) => P.encodeName(p.name).length > 0);

function actionLabel(a) {
  if (a === P.ACT.NONE) return { short: "", long: "なし", kind: "none" };
  const dir = { [P.ACT.UP]: ["↑", "十字キー 上"], [P.ACT.DOWN]: ["↓", "十字キー 下"], [P.ACT.LEFT]: ["←", "十字キー 左"], [P.ACT.RIGHT]: ["→", "十字キー 右"] }[a];
  if (dir) return { short: dir[0], long: dir[1], kind: "dpad" };
  const n = a - P.ACT.BUTTON_BASE + 1;
  return { short: "B" + n, long: "ボタン " + n, kind: "button" };
}
const inputName = (i) => i === P.INPUT_C ? "ヌンチャク C" : i === P.INPUT_Z ? "ヌンチャク Z" : `行${Math.floor(i / P.COLS) + 1} 列${(i % P.COLS) + 1}`;

function showMessage(text, kind = "") {
  const m = $("message");
  m.hidden = !text;
  m.className = "notice " + kind;
  m.textContent = text || "";
}

// ---- rendering ---------------------------------------------------------------
function render() {
  const focusKey = document.activeElement?.dataset?.fk;
  render0();
  if (focusKey && document.activeElement?.dataset?.fk !== focusKey) document.querySelector(`[data-fk="${focusKey}"]`)?.focus();
}

function render0() {
  const connected = state.phase === "connected";
  const d = dirty();
  const badge = $("status");
  let text, st;
  if (state.phase === "connecting") [text, st] = ["接続中…", "connecting"];
  else if (state.phase === "lost") [text, st] = ["切断されました", "lost"];
  else if (state.phase === "disconnected") [text, st] = ["未接続", "disconnected"];
  else if (state.busy) [text, st] = ["処理中…", "busy"];
  else if (d) [text, st] = ["未保存の変更あり", "dirty"];
  else [text, st] = ["接続済み・保存済み", "saved"];
  badge.textContent = text;
  badge.dataset.state = st;

  $("connect").hidden = connected || state.phase === "connecting";
  $("connect").textContent = state.phase === "lost" ? "再接続" : "デバイスに接続";
  $("disconnect").hidden = !connected;
  $("save").hidden = $("discard").hidden = !state.draft;
  $("intro").hidden = !!state.draft;
  $("editor").hidden = !state.draft;
  if (!state.draft) return;

  const act = state.draft.active;
  const prof = state.draft.profiles[state.editing];

  // profile tabs
  const box = $("profiles");
  box.replaceChildren(...state.draft.profiles.map((p, i) => {
    const b = make("button", { type: "button" }, make("span", {}, `${i + 1}. ${p.name || "（名前なし）"}`), make("span", { className: "tag" }, i === act ? "● 使用中" : ""));
    b.dataset.fk = "t" + i;
    b.setAttribute("aria-pressed", String(i === state.editing));
    b.onclick = () => { state.editing = i; render(); };
    return b;
  }));
  const nameInput = $("name");
  if (document.activeElement !== nameInput || nameInput.value !== prof.name) nameInput.value = prof.name;
  $("name-count").textContent = `${P.nameBytesUsed(prof.name)} / ${P.NAME_LEN - 1} バイト（日本語は 1 文字 3 バイト）` + (prof.name ? "" : " 名前を入力してください");

  const writable = connected && !state.busy;
  $("activate").disabled = !writable || d || state.editing === act;
  $("activate").title = d ? "先に保存または破棄してください" : "";
  $("reset-profile").disabled = !state.draft;
  const sel = $("copy-from");
  const prev = sel.value;
  sel.replaceChildren(...state.draft.profiles.map((p, i) => i === state.editing ? null : make("option", { value: i, textContent: `${i + 1}. ${p.name}` })).filter(Boolean));
  if (prev && [...sel.options].some((o) => o.value === prev)) sel.value = prev;

  // keys
  const kids = LAYOUT_KEYS.map((k) => keyButton(k.row * P.COLS + k.col, prof, k));
  const layout = $("layout");
  layout.replaceChildren(...kids);
  for (const [id, idx] of [["key-c", P.INPUT_C], ["key-z", P.INPUT_Z]]) decorate($(id), idx, prof);

  renderPalette(prof);

  // save area
  let ss = "保存済み", valid = draftValid();
  if (state.phase === "lost") ss = "切断されています。再接続してから保存してください。";
  else if (state.busy) ss = "処理中…";
  else if (d) ss = valid ? "未保存の変更があります" : "名前が空のプロファイルがあります";
  else if (state.flash) ss = state.flash;
  $("save-state").textContent = ss;
  $("save").disabled = !(connected && !state.busy && d && valid);
  $("discard").disabled = !(d && !state.busy);
  $("reload").disabled = !connected || state.busy;
}

function decorate(btn, idx, prof) {
  const l = actionLabel(prof.actions[idx]);
  btn.dataset.input = idx;
  btn.dataset.fk = "k" + idx;
  btn.dataset.kind = l.kind;
  btn.textContent = idx >= P.CELLS ? (idx === P.INPUT_C ? "C" : "Z") + (l.short ? " " + l.short : "") : l.short || "·";
  btn.setAttribute("aria-pressed", String(state.selected === idx));
  btn.setAttribute("aria-label", `${inputName(idx)}: ${l.long}`);
  btn.title = `${inputName(idx)}: ${l.long}`;
  btn.onclick = () => { state.selected = idx; render(); };
}

function keyButton(idx, prof, k) {
  const b = make("button", { type: "button", className: "key" });
  b.style.left = `calc(var(--u) * ${k.x})`;
  b.style.top = `calc(var(--u) * ${k.y})`;
  decorate(b, idx, prof);
  b.onkeydown = (e) => arrowNav(e, k);
  return b;
}

function arrowNav(e, from) {
  const dir = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] }[e.key];
  if (!dir) return;
  e.preventDefault();
  let best = null, bestScore = Infinity;
  for (const k of LAYOUT_KEYS) {
    const dx = k.x - from.x, dy = k.y - from.y;
    const along = dx * dir[0] + dy * dir[1];
    if (along <= 0) continue;
    const across = Math.abs(dx * dir[1]) + Math.abs(dy * dir[0]);
    const score = along + across * 3;
    if (score < bestScore) { best = k; bestScore = score; }
  }
  if (best) $("layout").querySelector(`[data-input="${best.row * P.COLS + best.col}"]`)?.focus();
}

function renderPalette(prof) {
  const sel = state.selected;
  $("picker-title").textContent = sel === null ? "選択中: 未選択（スイッチを選んでください）" : `選択中: ${inputName(sel)}（現在: ${actionLabel(prof.actions[sel]).long}）`;
  const items = [];
  const add = (value, label) => {
    const b = make("button", { type: "button", textContent: label });
    b.disabled = sel === null;
    b.dataset.fk = "p" + value;
    b.setAttribute("aria-pressed", String(sel !== null && prof.actions[sel] === value));
    b.onclick = () => assign(value);
    items.push(b);
  };
  add(P.ACT.NONE, "なし");
  items.push(make("span", { className: "sep", textContent: "十字キー" }));
  add(P.ACT.UP, "↑ 上"); add(P.ACT.DOWN, "↓ 下"); add(P.ACT.LEFT, "← 左"); add(P.ACT.RIGHT, "→ 右");
  items.push(make("span", { className: "sep", textContent: "ボタン" }));
  for (let n = 1; n <= P.ACT.BUTTON_COUNT; n++) add(P.buttonAction(n), String(n));
  $("palette").replaceChildren(...items);
}

// ---- edits -------------------------------------------------------------------
function assign(value) {
  if (state.selected === null) return;
  state.draft.profiles[state.editing].actions[state.selected] = value;
  state.flash = "";
  render();
}

$("name").addEventListener("input", (e) => {
  const clamped = P.clampName(e.target.value);
  if (clamped !== e.target.value) e.target.value = clamped;
  state.draft.profiles[state.editing].name = clamped;
  state.flash = "";
  render();
});
$("reset-profile").onclick = () => {
  const p = state.draft.profiles[state.editing];
  p.actions = P.defaultProfile("").actions;
  state.flash = "";
  render();
};
$("copy").onclick = () => {
  const src = Number($("copy-from").value);
  if (Number.isNaN(src)) return;
  state.draft.profiles[state.editing].actions = [...state.draft.profiles[src].actions];
  state.flash = "";
  render();
};
$("discard").onclick = () => { state.draft = clone(state.saved); state.flash = ""; showMessage(""); render(); };

// ---- device operations -----------------------------------------------------------
async function guarded(fn) {
  if (state.busy) return;
  state.busy = true; showMessage(""); render();
  try { await fn(); }
  catch (e) { handleError(e); }
  finally { state.busy = false; render(); }
}

function handleError(e) {
  if (e instanceof P.ProtocolError) {
    if (e.kind === "closed") { lose(); return; }
    showMessage(e.message, "error");
  } else {
    showMessage("予期しないエラー: " + (e && e.message ? e.message : e), "error");
  }
}

$("save").onclick = () => guarded(async () => {
  const rev = await state.dev.save(state.draft, state.revision);
  state.revision = rev;
  state.saved = clone(state.draft);
  state.flash = `保存しました（リビジョン ${rev}）。読み戻しで一致を確認しました。`;
  showMessage("");
});

$("activate").onclick = () => guarded(async () => {
  const rev = await state.dev.setActive(state.editing, state.revision);
  state.revision = rev;
  state.saved.active = state.editing;
  state.draft.active = state.editing;
  state.flash = `プロファイル ${state.editing + 1} を使用中にしました。`;
});

async function reloadFromDevice() {
  const { info, config } = await state.dev.load();
  state.revision = info.revision;
  state.saved = clone(config);
  state.draft = clone(config);
  if (state.selected === null) state.selected = null;
  state.editing = config.active;
  const notes = { [P.STORAGE.EMPTY]: "初期設定です（まだ保存されていません）。", [P.STORAGE.RECOVERED]: "保存データを読み出せなかったため初期設定を使っています。保存すると上書きされます。" };
  state.flash = notes[info.storage] || "";
  if (info.storage === P.STORAGE.RECOVERED) showMessage(state.flash, "");
}

$("reload").onclick = () => {
  if (dirty() && !confirm("未保存の変更は破棄されます。再読み込みしますか？")) return;
  guarded(reloadFromDevice);
};

// ---- connection --------------------------------------------------------------------
function lose() {
  state.dev?.close();
  state.dev = null;
  state.phase = "lost";
  state.busy = false;
  showMessage("デバイスとの接続が切れました。USB を確認して「再接続」を押してください。編集中の内容は画面に残っています。", "error");
  render();
}

async function attach(hid) {
  state.phase = "connecting"; render();
  try {
    if (!hid.opened) await hid.open();
    state.hid = hid;
    state.dev = new P.ConfigDevice(hid);
    const hadDraft = dirty();
    if (hadDraft && !confirm("未保存の変更があります。デバイスの内容で置き換えますか？")) {
      // keep the draft; revision from the device is still required for saves
      const { info } = await state.dev.load();
      state.revision = info.revision;
    } else {
      await reloadFromDevice();
    }
    state.phase = "connected";
    showMessage("");
  } catch (e) {
    state.dev?.close(); state.dev = null; state.phase = state.draft ? "lost" : "disconnected";
    if (e && e.name === "NotAllowedError" || /open the device/i.test(e?.message || "")) {
      showMessage("デバイスを開けませんでした。他のアプリが使用中か、OS の権限が必要です（Linux は下の説明を参照）。", "error");
    } else if (e instanceof P.ProtocolError && e.kind === "timeout") {
      showMessage("デバイスから応答がありません。Sparrow Fighter の設定対応ファームウェアか確認してください。", "error");
    } else handleError(e);
  }
  render();
}

$("connect").onclick = async () => {
  try {
    const [hid] = await navigator.hid.requestDevice({ filters: [P.FILTER] });
    if (hid) await attach(hid);
  } catch (e) {
    showMessage("デバイスの選択に失敗しました: " + (e && e.message ? e.message : e), "error");
  }
};
$("disconnect").onclick = async () => {
  const hid = state.hid;
  state.dev?.close(); state.dev = null; state.hid = null;
  state.phase = "disconnected"; state.draft = null; state.saved = null; state.flash = "";
  try { await hid?.close(); } catch { /* already gone */ }
  render();
};

window.addEventListener("beforeunload", (e) => { if (dirty()) { e.preventDefault(); e.returnValue = ""; } });

if (!("hid" in navigator)) {
  $("unsupported").hidden = false;
  $("connect").disabled = true;
} else {
  navigator.hid.addEventListener("disconnect", (e) => { if (e.device === state.hid) lose(); });
  navigator.hid.addEventListener("connect", (e) => { if (state.phase !== "connected" && state.phase !== "connecting" && matches(e.device)) attach(e.device); });
  navigator.hid.getDevices().then((list) => { const d = list.find(matches); if (d) attach(d); }).catch(() => {});
}
function matches(d) {
  return d.vendorId === P.FILTER.vendorId && d.productId === P.FILTER.productId &&
    d.collections.some((c) => c.usagePage === P.FILTER.usagePage && c.usage === P.FILTER.usage);
}
render();
