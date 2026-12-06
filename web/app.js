import * as P from "./protocol.js";
import { LAYOUT_KEYS, LAYOUT_SIZE } from "./layout.js";

const $ = (id) => document.getElementById(id);
const make = (tag, props = {}, ...kids) => { const e = document.createElement(tag); Object.assign(e, props); e.append(...kids); return e; };

const state = {
  phase: "disconnected", // disconnected | connecting | connected | lost
  busy: false,
  hid: null, dev: null,
  revision: 0, saved: null, draft: null, running: 0, poll: null, stickPoll: null, stickBusy: false, sample: null,
  editing: 0, selected: null, // selected input index
  flash: "", // transient result text
};

// ---- helpers -----------------------------------------------------------------
const clone = (c) => structuredClone(c);
const dirty = () => state.draft && JSON.stringify(state.draft) !== JSON.stringify(state.saved);
const draftValid = () => state.draft.profiles.every((p) => P.encodeName(p.name).length > 0) && state.draft.axes.every(P.axisValid);
const xboxNames = ["A", "B", "X", "Y", "LB", "RB", "Back", "Start", "LS", "RS", "LT", "RT", "Guide", "未対応 14", "未対応 15", "未対応 16"];
// Presentation order only; button numbers remain stable in saved profiles.
const xboxOrder = [1, 2, 3, 4, 5, 6, 11, 12, 9, 10, 7, 8, 13, 14, 15, 16];
const buttonName = (n) => state.draft?.mode === 1 ? xboxNames[n - 1] : `ボタン ${n}`;
const buttonOrder = () => state.draft?.mode === 1 ? xboxOrder : Array.from({length: P.ACT.BUTTON_COUNT}, (_, i) => i + 1);

/** Output names of a mask, in display order. */
function tokens(mask) {
  const t = [];
  if (mask & P.ACT.UP) t.push(["↑", "十字キー 上"]);
  if (mask & P.ACT.DOWN) t.push(["↓", "十字キー 下"]);
  if (mask & P.ACT.LEFT) t.push(["←", "十字キー 左"]);
  if (mask & P.ACT.RIGHT) t.push(["→", "十字キー 右"]);
  for (const n of buttonOrder()) if (mask & P.buttonAction(n)) t.push([state.draft?.mode === 1 ? buttonName(n) : "B" + n, buttonName(n)]);
  return t;
}
/** A fixed profile-switch key shows its role instead of a per-profile mapping. */
function switchRole(idx) {
  if (state.draft.nextKey === idx) return ["次P", "プロファイル切替キー（次へ）"];
  if (state.draft.prevKey === idx) return ["前P", "プロファイル切替キー（前へ）"];
  return null;
}
function actionLabel(mask, idx) {
  const role = switchRole(idx);
  if (role) return { tokens: [role[0]], long: role[1], kind: "switch" };
  const t = tokens(mask);
  const kind = mask === 0 ? "none" : mask & 0xf && !(mask >> 4) ? "dpad" : "button";
  return { tokens: t.map((x) => x[0]), long: t.length ? t.map((x) => x[1]).join(" + ") : "なし", kind };
}
const inputName = (i) => i === P.INPUT_C ? "ヌンチャク C" : i === P.INPUT_Z ? "ヌンチャク Z" : `行${Math.floor(i / P.COLS) + 1} 列${(i % P.COLS) + 1}`;

function showMessage(text, kind = "") {
  const m = $("message");
  m.hidden = !text;
  m.className = "notice " + kind;
  m.textContent = text || "";
}

$("layout").style.setProperty("--lw", LAYOUT_SIZE.w);
$("layout").style.setProperty("--lh", LAYOUT_SIZE.h);

// Both raw axes increase toward positive XInput values; positive Y is up.
const rawToSigned = (raw) => Math.max(-127, raw - 128) * 258;
const signedToRaw = (value) => Math.max(0, Math.min(255, Math.round(128 + value / 258)));
for (let i = 0; i < 2; ++i) {
  const row = make("div", {className: "stick-axis"}, make("h3", {textContent: i ? "Y 軸" : "X 軸"}));
  for (const [name, label, min, max, step] of [["negative", "負側の到達値", -32766, 32766, 258], ["positive", "正側の到達値", -32766, 32766, 258], ["center", "中心（生値）", 1, 254, 1], ["deadzone", "デッドゾーン %", 0, 99, 1], ["saturation", "サチュレーション %", 1, 100, 1]]) {
    const field = make("input", {type: "number", min, max, step, id: `stick-${i}-${name}`});
    const slider = make("input", {type: "range", min, max, step, id: `stick-${i}-${name}-slider`});
    slider.setAttribute("aria-label", `${i ? "Y" : "X"} 軸 ${label} スライダー`);
    const update = (source) => {
      const a = state.draft.axes[i], value = Number(source.value);
      if (!Number.isFinite(value) || source.value === "") return;
      if (name === "negative" || name === "positive") {
        const key = name === "negative" ? "min" : "max";
        a[key] = signedToRaw(value);
      } else a[name] = Math.round(value);
      render();
    };
    field.onchange = () => update(field);
    slider.oninput = () => update(slider);
    const title = make("label", {htmlFor: field.id, textContent: label});
    const controls = make("div", {className: "stick-control-inputs"}, slider, field);
    row.append(make("div", {className: "stick-control"}, title, controls));
  }
  $("stick-fields").append(row);
}

function renderStick() {
  if (!state.draft) return;
  state.draft.axes.forEach((a, i) => {
    const vals = {negative: rawToSigned(a.min), positive: rawToSigned(a.max), center: a.center, deadzone: a.deadzone, saturation: a.saturation};
    for (const [k, v] of Object.entries(vals)) {
      const field = $(`stick-${i}-${k}`);
      if (document.activeElement !== field) field.value = v;
      $(`stick-${i}-${k}-slider`).value = v;
    }
  });
  const valid = state.draft.axes.every(P.axisValid);
  $("stick-validity").textContent = valid ? "" : "中心は負側と正側の間、デッドゾーンはサチュレーション未満にしてください。";
  const s = state.sample;
  const connected = !!s && state.phase === "connected";
  $("stick-plot").dataset.connected = String(connected);
  $("stick-dot-raw").hidden = $("stick-dot-output").hidden = !connected;
  if (!connected) { $("stick-live").textContent = "ヌンチャク未接続"; return; }
  const x = P.calibrateAxis(state.draft.axes[0], s.x) * 258;
  const y = P.calibrateAxis(state.draft.axes[1], s.y) * 258;
  for (const [id, px, py] of [["stick-dot-raw", rawToSigned(s.x), rawToSigned(s.y)], ["stick-dot-output", x, y]]) {
    $(id).style.left = `${50 + Math.max(-1, Math.min(1, px / 32766)) * 50}%`;
    $(id).style.top = `${50 - Math.max(-1, Math.min(1, py / 32766)) * 50}%`;
  }
  $("stick-live").textContent = `生値 X ${s.x} / Y ${s.y}、未補正 X ${rawToSigned(s.x)} / Y ${rawToSigned(s.y)}、プレビュー X ${x} / Y ${y}`;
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
  renderStick();
  $("gamepad-mode").value = String(state.draft.mode);

  const act = state.draft.active;
  const prof = state.draft.profiles[state.editing];

  // profile tabs
  const box = $("profiles");
  box.replaceChildren(...state.draft.profiles.map((p, i) => {
    const tag = [i === state.running ? "● 使用中" : "", i === act ? "起動時" : ""].filter(Boolean).join(" / ");
    const swatch = make("span", { className: "swatch" });
    swatch.style.background = P.colorToHex(p.color);
    const b = make("button", { type: "button" }, make("span", {}, swatch, `${i + 1}. ${p.name || "（名前なし）"}`), make("span", { className: "tag" }, tag));
    b.dataset.fk = "t" + i;
    b.setAttribute("aria-pressed", String(i === state.editing));
    b.onclick = () => { state.editing = i; render(); };
    return b;
  }));
  const nameInput = $("name");
  if (document.activeElement !== nameInput || nameInput.value !== prof.name) nameInput.value = prof.name;
  if ($("color").value !== P.colorToHex(prof.color)) $("color").value = P.colorToHex(prof.color);
  $("name-count").textContent = `${P.nameBytesUsed(prof.name)} / ${P.NAME_LEN - 1} バイト（日本語は 1 文字 3 バイト）` + (prof.name ? "" : " 名前を入力してください");

  const writable = connected && !state.busy;
  $("activate").disabled = !writable || d || (state.editing === act && state.editing === state.running);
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
  else if (d) ss = valid ? "未保存の変更があります" : "プロファイル名またはスティック校正値を確認してください";
  else if (state.flash) ss = state.flash;
  $("save-state").textContent = ss;
  $("save").disabled = !(connected && !state.busy && d && valid);
  $("discard").disabled = !(d && !state.busy);
  $("reload").disabled = !connected || state.busy;
}

function decorate(btn, idx, prof) {
  const l = actionLabel(prof.actions[idx], idx);
  btn.dataset.input = idx;
  btn.dataset.fk = "k" + idx;
  btn.dataset.kind = l.kind;
  const shown = l.tokens.length > 3 ? [...l.tokens.slice(0, 2), "+" + (l.tokens.length - 2)] : l.tokens;
  const label = idx >= P.CELLS ? [idx === P.INPUT_C ? "C" : "Z", ...shown] : shown.length ? shown : ["·"];
  const kids = label.map((x) => make("span", { className: "tok", textContent: x }));
  if (idx < P.CELLS) kids.unshift(make("span", { className: "sub", textContent: `${Math.floor(idx / P.COLS)},${idx % P.COLS}` }));
  btn.replaceChildren(...kids);
  btn.setAttribute("aria-pressed", String(state.selected === idx));
  btn.setAttribute("aria-label", `${inputName(idx)}: ${l.long}`);
  btn.title = `${inputName(idx)}: ${l.long}`;
  btn.onclick = () => { state.selected = idx; render(); };
}

function keyButton(idx, prof, k) {
  const b = make("button", { type: "button", className: "key" });
  const u = "var(--u)";
  b.style.left = `calc(${u} * ${k.x})`;
  b.style.top = `calc(${u} * ${k.y})`;
  b.style.width = `calc(${u} * ${k.w} - 3px)`;
  b.style.height = `calc(${u} * ${k.h} - 3px)`;
  if (k.r) {
    b.style.transformOrigin = `calc(${u} * ${k.rx - k.x}) calc(${u} * ${k.ry - k.y})`;
    b.style.transform = `rotate(${k.r}deg)`;
  }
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
    const dx = k.x + k.w / 2 - (from.x + from.w / 2), dy = k.y + k.h / 2 - (from.y + from.h / 2);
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
  const role = sel === null ? null : switchRole(sel);
  const mask = sel === null ? 0 : prof.actions[sel];
  $("picker-title").textContent = sel === null ? "選択中: 未選択（スイッチを選んでください）" : `選択中: ${inputName(sel)}（現在: ${actionLabel(mask, sel).long}）`;
  const items = [];
  const add = (bits, label, none = false) => {
    const b = make("button", { type: "button", textContent: label });
    b.disabled = sel === null || !!role;
    b.dataset.fk = "p" + bits;
    b.setAttribute("aria-pressed", String(sel !== null && !role && (none ? mask === 0 : (mask & bits) === bits)));
    b.onclick = () => assign(bits);
    items.push(b);
  };
  const sep = (t) => items.push(make("span", { className: "sep", textContent: t }));
  add(0, "すべて解除", true);
  sep("十字キー");
  add(P.ACT.UP, "↑ 上"); add(P.ACT.DOWN, "↓ 下"); add(P.ACT.LEFT, "← 左"); add(P.ACT.RIGHT, "→ 右");
  sep("ボタン（複数選択可）");
  for (const n of buttonOrder()) add(P.buttonAction(n), state.draft.mode === 1 ? buttonName(n) : String(n));
  sep("プロファイル切替キー（全プロファイル共通・固定。出力には使われません）");
  for (const [field, id, label] of [["prevKey", "sw-prev", "前のプロファイル"], ["nextKey", "sw-next", "次のプロファイル"]]) {
    const b = make("button", { type: "button", textContent: label });
    b.disabled = sel === null;
    b.dataset.fk = id;
    b.setAttribute("aria-pressed", String(sel !== null && state.draft[field] === sel));
    b.onclick = () => setSwitchKey(field);
    items.push(b);
  }
  $("palette").replaceChildren(...items);
}

// ---- edits -------------------------------------------------------------------
/** Toggles the selected input as the shared next/previous profile key. */
function setSwitchKey(field) {
  const sel = state.selected;
  if (sel === null) return;
  const other = field === "nextKey" ? "prevKey" : "nextKey";
  if (state.draft[field] === sel) state.draft[field] = null;
  else {
    state.draft[field] = sel;
    if (state.draft[other] === sel) state.draft[other] = null;
    for (const p of state.draft.profiles) p.actions[sel] = 0; // a switch key has no output
  }
  state.flash = "";
  render();
}
/** Switch keys never carry per-profile outputs. */
function stripSwitchKeys(prof) {
  for (const k of [state.draft.nextKey, state.draft.prevKey]) if (k !== null) prof.actions[k] = 0;
}

function assign(bits) {
  if (state.selected === null || switchRole(state.selected)) return;
  const acts = state.draft.profiles[state.editing].actions;
  acts[state.selected] = bits === 0 ? 0 : acts[state.selected] & bits ? acts[state.selected] & ~bits : acts[state.selected] | bits;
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
$("color").addEventListener("input", (e) => {
  state.draft.profiles[state.editing].color = P.hexToColor(e.target.value);
  state.flash = "";
  render();
});
$("reset-profile").onclick = () => {
  const p = state.draft.profiles[state.editing];
  p.actions = P.defaultProfile("", state.editing).actions;
  stripSwitchKeys(p);
  state.flash = "";
  render();
};
$("copy").onclick = () => {
  const src = Number($("copy-from").value);
  if (Number.isNaN(src)) return;
  state.draft.profiles[state.editing].actions = [...state.draft.profiles[src].actions];
  stripSwitchKeys(state.draft.profiles[state.editing]);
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
  const modeChanged = state.saved.mode !== state.draft.mode;
  const rev = await state.dev.save(state.draft, state.revision);
  state.revision = rev;
  state.saved = clone(state.draft);
  state.flash = `保存しました（リビジョン ${rev}）。読み戻しで一致を確認しました。` + (modeChanged ? " モードを切り替えるには USB を抜き差ししてください。" : "");
  showMessage("");
});

$("gamepad-mode").onchange = (event) => { state.draft.mode = Number(event.target.value); render(); };

$("activate").onclick = () => guarded(async () => {
  const rev = await state.dev.setActive(state.editing, state.revision);
  state.revision = rev;
  state.saved.active = state.editing;
  state.draft.active = state.editing;
  state.running = state.editing;
  state.flash = `プロファイル ${state.editing + 1} を使用中にしました。`;
});

async function reloadFromDevice() {
  const { info, config } = await state.dev.load();
  state.revision = info.revision;
  state.running = info.running;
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
function stopPolling() { clearInterval(state.poll); clearInterval(state.stickPoll); state.poll = state.stickPoll = null; state.sample = null; }

/** Shows the profile switched from the board and notices saves from elsewhere. */
function startPolling() {
  stopPolling();
  state.stickPoll = setInterval(async () => {
    if (state.phase !== "connected" || state.busy || state.stickBusy || !state.dev) return;
    state.stickBusy = true;
    try { state.sample = await state.dev.stick(); renderStick(); }
    catch (e) { state.sample = null; renderStick(); if (e instanceof P.ProtocolError && e.kind === "closed") lose(); }
    finally { state.stickBusy = false; }
  }, 250);
  state.poll = setInterval(async () => {
    if (state.phase !== "connected" || state.busy || !state.dev) return;
    try {
      const info = await state.dev.hello();
      if (state.busy) return;
      if (info.revision !== state.revision) {
        if (!dirty()) { await reloadFromDevice(); state.flash = "他で保存された設定を読み込みました。"; render(); return; }
        showMessage("デバイスの設定が他で更新されています。保存は拒否されます。「デバイスから再読み込み」で最新を読み込んでください。", "error");
      }
      if (info.running !== state.running) { state.running = info.running; render(); }
    } catch (e) {
      if (e instanceof P.ProtocolError && e.kind === "closed") lose(); // timeouts while flash is busy are ignored
    }
  }, 1000);
}

function lose() {
  stopPolling();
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
    startPolling();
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
    const [hid] = await navigator.hid.requestDevice({ filters: [P.FILTER, P.FILTER_XINPUT] });
    if (hid) await attach(hid);
  } catch (e) {
    showMessage("デバイスの選択に失敗しました: " + (e && e.message ? e.message : e), "error");
  }
};
$("disconnect").onclick = async () => {
  const hid = state.hid;
  stopPolling();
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
  return d.vendorId === P.FILTER.vendorId && [P.FILTER.productId, P.FILTER_XINPUT.productId].includes(d.productId) &&
    d.collections.some((c) => c.usagePage === P.FILTER.usagePage && c.usage === P.FILTER.usage);
}
render();
