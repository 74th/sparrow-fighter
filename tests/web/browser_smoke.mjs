// Drives web/ in headless Firefox (via geckodriver) with a mocked navigator.hid.
// Usage: node tests/web/browser_smoke.mjs [screenshot-dir]   (skips if no Firefox/geckodriver)
import { createServer } from "node:http";
import { spawn, spawnSync } from "node:child_process";
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import assert from "node:assert/strict";

const shots = process.argv[2];
if (shots) mkdirSync(shots, { recursive: true });
if (spawnSync("which", ["geckodriver"]).status !== 0) { console.log("SKIP: geckodriver not found"); process.exit(0); }

const types = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css" };
const server = createServer((req, res) => {
  let path = req.url.split("?")[0];
  if (path === "/") path = "/index.html";
  let body;
  try {
    if (path === "/__mock.js") body = readFileSync("tests/web/mock-hid.js");
    else body = readFileSync("web" + path);
  } catch { res.writeHead(404).end(); return; }
  if (path === "/index.html") body = Buffer.from(body.toString().replace("<script type=\"module\"", '<script src="__mock.js"></script><script type="module"'));
  res.writeHead(200, { "content-type": types[path.slice(path.lastIndexOf("."))] || "text/plain" }).end(body);
});
await new Promise((r) => server.listen(0, "127.0.0.1", r));
const base = `http://127.0.0.1:${server.address().port}/`;
const port = 4444 + Math.floor(Math.random() * 500);
const gd = spawn("geckodriver", ["--port", String(port)], { stdio: "ignore" });
const wd = async (method, path, body) => {
  const r = await fetch(`http://127.0.0.1:${port}${path}`, { method, headers: { "content-type": "application/json" }, body: body ? JSON.stringify(body) : undefined });
  const j = await r.json();
  if (j.value?.error) throw new Error(j.value.error + ": " + j.value.message);
  return j.value;
};
let session;
const cleanup = async () => { try { if (session) await wd("DELETE", `/session/${session}`); } catch {} gd.kill(); server.close(); };
try {
  for (let i = 0; i < 50; i++) { try { await fetch(`http://127.0.0.1:${port}/status`); break; } catch { await new Promise((r) => setTimeout(r, 100)); } }
  const s = await wd("POST", "/session", { capabilities: { alwaysMatch: { browserName: "firefox", "moz:firefoxOptions": { args: ["-headless"] } } } });
  session = s.sessionId;
  const S = `/session/${session}`;
  await wd("POST", `${S}/window/rect`, { width: 1100, height: 1000 });
  const ELEM = "element-6066-11e4-a52e-4f735466cecf";
  const q = async (css) => (await wd("POST", `${S}/element`, { using: "css selector", value: css }))[ELEM];
  const click = async (css) => {
    await exec("document.querySelector(arguments[0]).scrollIntoView({ block: 'center' })", [css]);
    return wd("POST", `${S}/element/${await q(css)}/click`, {});
  };
  const text = async (css) => wd("GET", `${S}/element/${await q(css)}/text`);
  const exec0 = null;
  const exec = (script, args = []) => wd("POST", `${S}/execute/sync`, { script, args });
  const wait = async (fn, what) => { for (let i = 0; i < 60; i++) { if (await fn()) return; await new Promise((r) => setTimeout(r, 100)); } throw new Error("timeout waiting for " + what); };
  const shot = async (name) => { if (shots) writeFileSync(`${shots}/${name}.png`, Buffer.from(await wd("GET", `${S}/screenshot`), "base64")); };

  await wd("POST", `${S}/url`, { url: base });
  assert.equal(await text("#status"), "未接続");
  await shot("1-disconnected");
  await click("#connect");
  await wait(async () => (await text("#status")).startsWith("接続済み"), "connected");
  const keyText = (i) => exec("return Array.from(document.querySelectorAll('[data-input=\"' + arguments[0] + '\"] .tok')).map((e) => e.textContent).join(',')", [i]);
  assert.equal(await exec("return document.querySelectorAll('#layout .key').length"), 62);
  assert.equal(await keyText(17), "↑"); // row 1, col 3
  assert.equal(await keyText(0), "次P");
  // physical layout: thumb keys are rotated, wide keys are wider than one unit
  const style = (i, prop) => exec("return document.querySelector('[data-input=\"' + arguments[0] + '\"]').style[arguments[1]]", [i, prop]);
  assert.match(await style(59, "transform"), /rotate\(-15deg\)/); // row 4, col 3
  assert.match(await style(66, "transform"), /rotate\(15deg\)/);  // row 4, col 10
  assert.equal(await style(0, "transform"), "");
  assert.match(await style(21, "width"), /\* 2 /);                 // row 1, col 7 is 2u wide
  await shot("2-connected");
  assert.equal(await exec("return !!(document.querySelector('#h-layout').compareDocumentPosition(document.querySelector('#h-stick')) & Node.DOCUMENT_POSITION_FOLLOWING)"), true);
  await wd("POST", `${S}/window/rect`, { width: 375, height: 900 });
  assert.equal(await exec("const e = document.querySelector('.stick-control-inputs'); return e.scrollWidth <= e.clientWidth"), true);
  assert.equal(await exec("const e = document.querySelector('.stick-plot'); return e.getBoundingClientRect().right <= innerWidth"), true);
  await shot("2-mobile");
  await wd("POST", `${S}/window/rect`, { width: 1100, height: 1000 });
  await exec("__mock.state.stick = {x: 220, y: 128}");
  await wait(async () => (await text("#stick-live")).includes("X 220"), "live stick");
  assert.equal(await exec("return document.querySelector('#stick-dot-output').hidden"), false);
  assert.equal(await exec("return document.querySelector('#stick-dot-output').style.top"), "50%");
  assert.ok(parseFloat(await exec("return document.querySelector('#stick-dot-output').style.left")) > 50);
  await exec("__mock.state.stick = {x: 128, y: 220}");
  await wait(async () => (await text("#stick-live")).includes("Y 220"), "upward stick");
  assert.ok(parseFloat(await exec("return document.querySelector('#stick-dot-output').style.top")) < 50);
  assert.match(await text("#stick-live"), /プレビュー X 0 \/ Y 32766/);
  await exec("__mock.state.stick = {x: 128, y: 36}");
  await wait(async () => (await text("#stick-live")).includes("Y 36"), "downward stick");
  assert.ok(parseFloat(await exec("return document.querySelector('#stick-dot-output').style.top")) > 50);
  await exec("__mock.state.stick = {x: 220, y: 128}");
  await wait(async () => (await text("#stick-live")).includes("X 220"), "rightward stick");
  await exec("const e = document.querySelector('#stick-0-deadzone-slider'); e.value = 10; e.dispatchEvent(new Event('input', {bubbles:true}));");
  assert.equal(await exec("return document.querySelector('#stick-0-deadzone').value"), "10");
  await exec("const e = document.querySelector('#stick-0-deadzone'); e.value = 0; e.dispatchEvent(new Event('change', {bubbles:true}));");
  assert.equal(await exec("return document.querySelector('#stick-0-deadzone-slider').value"), "0");
  await exec("const e = document.querySelector('#stick-0-positive'); e.value = 22000; e.dispatchEvent(new Event('change', {bubbles:true}));");
  assert.match(await text("#stick-live"), /プレビュー X 32766/);
  await exec("const e = document.querySelector('#stick-0-positive'); e.value = 32766; e.dispatchEvent(new Event('change', {bubbles:true})); __mock.state.stick = null;");
  await wait(async () => (await text("#stick-live")).includes("未接続"), "stick disconnected");
  assert.equal(await exec("return document.querySelector('#stick-dot-output').hidden"), true);
  await exec("const e = document.querySelector('#stick-0-deadzone'); e.value = 100; e.dispatchEvent(new Event('change', {bubbles:true}));");
  assert.equal(await exec("return document.querySelector('#save').disabled"), true);
  assert.match(await text("#stick-validity"), /デッドゾーン/);
  await exec("const e = document.querySelector('#stick-0-deadzone'); e.value = 0; e.dispatchEvent(new Event('change', {bubbles:true}));");
  await exec("const e = document.querySelector('#gamepad-mode'); e.value = '1'; e.dispatchEvent(new Event('change', {bubbles:true}));");
  assert.equal(await keyText(37), "A");
  assert.match(await text('[data-fk="p16"]'), /A/);
  assert.deepEqual(await exec("return Array.from(document.querySelectorAll('#palette button[data-fk]')).filter(e => +e.dataset.fk.slice(1) >= 16 && +e.dataset.fk.slice(1) <= 524288).map(e => e.textContent)"), ["A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Back", "Start", "Guide", "未対応 14", "未対応 15", "未対応 16"]);
  await exec("const e = document.querySelector('#gamepad-mode'); e.value = '0'; e.dispatchEvent(new Event('change', {bubbles:true}));");

  // select a key, give it several outputs -> unsaved
  await click('[data-input="1"]');
  await click('[data-fk="p524288"]');            // button 16
  await click('[data-fk="p1"]');                 // + up
  assert.equal(await text("#status"), "未保存の変更あり");
  assert.equal(await keyText(1), "↑,B16");
  await click('[data-fk="p1"]');                 // toggle up off again
  assert.equal(await keyText(1), "B16");
  // a fixed, profile-independent switch key: clears its outputs everywhere, blocks assignment
  await click('[data-input="22"]');
  await click('[data-fk="sw-next"]');
  assert.equal(await keyText(22), "次P");
  await click('[data-fk="t1"]');
  assert.equal(await keyText(22), "次P");        // same in every profile
  assert.equal(await exec("return document.querySelector('[data-fk=\"p524288\"]').disabled"), true);
  await click('[data-fk="t0"]');
  await click('[data-input="23"]');
  await click('[data-fk="sw-prev"]');
  assert.equal(await keyText(23), "前P");
  // LED colour and Japanese name
  await exec("const c = document.getElementById('color'); c.value = '#102030'; c.dispatchEvent(new Event('input', { bubbles: true }))");
  await wd("POST", `${S}/element/${await q("#name")}/clear`, {});
  await wd("POST", `${S}/element/${await q("#name")}/value`, { text: "格闘ゲーム" });
  await shot("3-dirty");
  await click("#save");
  await wait(async () => (await text("#status")).includes("保存済み"), "saved");
  assert.match(await text("#save-state"), /保存しました/);
  assert.equal(await exec("return new TextDecoder().decode(__mock.blob.subarray(4,4+15)).replace(/\\0+$/,'')"), "格闘ゲーム");
  assert.deepEqual(await exec("return Array.from(__mock.blob.subarray(4+24, 4+27))"), [0x10, 0x20, 0x30]);
  assert.deepEqual(await exec("return Array.from(__mock.blob.subarray(4+27+3, 4+30+3))"), [0x00, 0x00, 0x08]); // B16
  assert.deepEqual(await exec("return Array.from(__mock.blob.subarray(0, 3))"), [0, 22, 23]);               // active, next, prev
  assert.deepEqual(await exec("const o = 4 + 27 + 22 * 3; return Array.from(__mock.blob.subarray(o, o + 3))"), [0, 0, 0]);
  await shot("4-saved");

  // board-side switch is shown within a poll interval
  await exec("__mock.setRunning(2)");
  await wait(async () => (await text('[data-fk="t2"]')).includes("使用中"), "running profile shown");

  // switch active profile 2
  await click('[data-fk="t1"]');
  await click("#activate");
  await wait(async () => (await exec("return __mock.blob[0]")) === 1, "active");

  // stale: another tab saves, we then save -> rejected, state stays unsaved
  await exec("__mock.bumpRevision()");
  await click('[data-input="1"]');
  await click('[data-fk="p1"]');
  await click("#save");
  await wait(async () => (await text("#message")).includes("他で更新"), "stale message");
  assert.equal(await text("#status"), "未保存の変更あり");
  await shot("5-stale");
  await click("#reload");  // confirm dialog
  await wd("POST", `${S}/alert/accept`, {});
  await wait(async () => (await text("#status")).startsWith("接続済み・保存済み"), "reloaded");

  // disconnect
  await exec("__mock.disconnect()");
  await wait(async () => (await text("#status")) === "切断されました", "lost");
  assert.equal(await exec("return document.getElementById('save').disabled"), true);
  await shot("6-lost");
  // keyboard navigation between keys
  await click("#connect");
  await wait(async () => (await text("#status")).startsWith("接続済み"), "reconnected");
  await exec("document.querySelector('[data-input=\"0\"]').focus()");
  await wd("POST", `${S}/actions`, { actions: [{ type: "key", id: "k", actions: [{ type: "keyDown", value: "" }, { type: "keyUp", value: "" }] }] });
  assert.equal(await exec("return document.activeElement.dataset.input"), "1");
  console.log("browser smoke test passed");
} catch (e) {
  console.error("browser smoke test FAILED:", e);
  process.exitCode = 1;
} finally { await cleanup(); }
