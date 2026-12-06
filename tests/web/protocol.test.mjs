import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import * as P from "../../web/protocol.js";
import { LAYOUT_KEYS, LAYOUT_SIZE } from "../../web/layout.js";
import { startBridge } from "./bridge.mjs";

const image = () => join(mkdtempSync(join(tmpdir(), "sf-")), "flash.bin");
const withDevice = async (path, fn, opts, devOpts) => {
  const hid = startBridge(path, opts);
  const dev = new P.ConfigDevice(hid, devOpts);
  try { return await fn(dev, hid); } finally { dev.close(); hid.stop(); }
};

test("crc32 check value", () => {
  assert.equal(P.crc32(new TextEncoder().encode("123456789")), 0xcbf43926);
});

test("axis calibration preserves defaults and respects limits", () => {
  const a = {min: 1, center: 128, max: 255, deadzone: 0, saturation: 100};
  for (let raw = 0; raw < 256; raw++) assert.equal(P.calibrateAxis(a, raw), Math.max(-127, raw - 128));
  const adjusted = {min: 40, center: 130, max: 215, deadzone: 10, saturation: 80};
  assert.equal(P.calibrateAxis(adjusted, 121), 0);
  assert.equal(P.calibrateAxis(adjusted, 58), -127);
  assert.equal(P.calibrateAxis(adjusted, 198), 127);
  assert.equal(P.axisValid({...adjusted, saturation: 10}), false);
});

test("name encoding truncates on character boundaries", () => {
  assert.equal(P.encodeName("日本語日本語日本語").length, 21);
  assert.equal(P.clampName("日本語日本語日本語"), "日本語日本語日本語".slice(0, 7));
  assert.equal(P.encodeName("a\nb").length, 2);
  assert.equal(P.clampName("x".repeat(40)).length, 23);
});

test("layout covers 62 physical keys matching the firmware mask", () => {
  assert.equal(LAYOUT_KEYS.length, 62);
  const thumb = (r, c) => LAYOUT_KEYS.find((k) => k.row === r && k.col === c);
  assert.equal(thumb(4, 3).r, -15); assert.equal(thumb(4, 10).r, 15); assert.equal(thumb(1, 7).w, 2);
  assert.ok(LAYOUT_SIZE.w > 17.9 && LAYOUT_SIZE.h > 5.5);
  assert.ok(LAYOUT_KEYS.every((k) => k.x >= 0 && k.y >= 0));
  const header = readFileSync("firmware/layout_mask.h", "utf8");
  const masks = header.match(/\{ ([^}]+) \}/)[1].split(",").map((s) => parseInt(s, 16));
  const calc = [0, 0, 0, 0, 0];
  for (const k of LAYOUT_KEYS) calc[k.row] |= 1 << k.col;
  assert.deepEqual(calc, masks);
});

test("default blob equals firmware defaults; hello/load", async () => {
  await withDevice(null, async (dev) => {
    const { info, config } = await dev.load();
    assert.equal(info.revision, 0);
    assert.equal(info.storage, P.STORAGE.EMPTY);
    assert.equal(config.active, 0);
    assert.equal(config.mode, 1);
    assert.deepEqual(config.axes[0], {min: 43, center: 128, max: 213, deadzone: 10, saturation: 100});
    assert.equal(await dev.stick(), null);
    assert.equal(config.nextKey, null); assert.equal(config.prevKey, null);
    const names = ["Default", "Profile 2", "Profile 3", "Profile 4"];
    config.profiles.forEach((p, i) => {
      assert.equal(p.name, names[i]);
      assert.deepEqual(p.actions, P.defaultProfile("x").actions);
      assert.deepEqual(p.color, P.DEFAULT_COLORS[i]);
    });
  });
});

test("save, reboot persistence, read-back and stale guard", async () => {
  const path = image();
  const edited = await withDevice(path, async (dev) => {
    const { info, config } = await dev.load();
    config.profiles[1].name = "格闘ゲーム";
    config.profiles[1].actions[0] = P.buttonAction(16) | P.buttonAction(1) | P.ACT.UP;
    config.nextKey = 5; config.prevKey = P.INPUT_Z; config.profiles.forEach((pr) => { pr.actions[P.INPUT_Z] = 0; });
    config.profiles[1].actions[1] = P.ACT.NONE;
    config.profiles[1].color = [1, 2, 3];
    config.active = 1;
    config.mode = 1;
    config.axes[0] = {min: 35, center: 128, max: 214, deadzone: 5, saturation: 90};
    const rev = await dev.save(config, info.revision);
    assert.equal(rev, 1);
    // a second tab with the old revision cannot overwrite
    config.profiles[0].name = "stale";
    await assert.rejects(dev.save(config, 0), (e) => e.stale);
    assert.equal((await dev.hello()).revision, 1);
    assert.equal((await dev.setActive(2, 1)), 2);
    await assert.rejects(dev.setActive(3, 1), (e) => e.stale);
    return config;
  });
  await withDevice(path, async (dev) => { // "reboot"
    const { info, config } = await dev.load();
    assert.equal(info.storage, P.STORAGE.LOADED);
    assert.equal(info.revision, 2);
    assert.equal(config.active, 2);
    assert.equal(config.mode, 1);
    assert.deepEqual(config.axes[0], {min: 35, center: 128, max: 214, deadzone: 5, saturation: 90});
    assert.equal(config.profiles[1].name, "格闘ゲーム");
    assert.equal(config.profiles[1].actions[0], P.buttonAction(16) | P.buttonAction(1) | P.ACT.UP);
    assert.equal(config.nextKey, 5); assert.equal(config.prevKey, P.INPUT_Z);
    assert.deepEqual(config.profiles[1].color, [1, 2, 3]);
    assert.equal(config.profiles[1].actions[1], P.ACT.NONE);
    assert.equal(config.profiles[0].name, "Default");
    assert.ok(edited);
  });
});

test("firmware rejects invalid data the client would not send", async () => {
  await withDevice(null, async (dev) => {
    const bad = (await dev.load()).config;
    assert.throws(() => P.encodeConfig({ ...bad, profiles: bad.profiles.slice(1) }));
    const blank = structuredClone(bad); blank.profiles[0].name = "";
    assert.throws(() => P.encodeConfig(blank), RangeError);
    const weird = structuredClone(bad); weird.profiles[0].actions[5] = 1 << 20;
    assert.throws(() => P.encodeConfig(weird), RangeError);
    const invalidMode = structuredClone(bad); invalidMode.mode = 2;
    assert.throws(() => P.encodeConfig(invalidMode), RangeError);
    const sw = structuredClone(bad); sw.nextKey = 4; sw.prevKey = 4;
    assert.throws(() => P.encodeConfig(sw), RangeError);              // same key twice
    sw.prevKey = 22;                                                   // (1,8) carries button 7
    assert.throws(() => P.encodeConfig(sw), RangeError);              // switch key must be unassigned
    sw.nextKey = 72;
    assert.throws(() => P.encodeConfig(sw), RangeError);
    // raw request: out-of-range read and unknown command
    await assert.rejects(dev.request(P.CMD.READ, [0xff, 0xff, 48]), (e) => e.status === P.STATUS.BAD_ARG);
    await assert.rejects(dev.request(99), (e) => e.status === P.STATUS.BAD_CMD);
    // a cell with no physical key (row 4, col 0) is rejected by the device
    const nokey = structuredClone(bad); nokey.profiles[0].actions[4 * 14] = P.ACT.UP | P.buttonAction(2);
    await assert.rejects(dev.save(nokey, 0), (e) => e.status === P.STATUS.INVALID);
    assert.equal((await dev.hello()).revision, 0);
  });
});

test("timeout then recovery; requests are serialized; disconnect rejects", async () => {
  await withDevice(null, async (dev, hid) => {
    hid.drop = 1;
    await assert.rejects(dev.hello(), (e) => e.kind === "timeout");
    assert.equal((await dev.hello()).version, 4);
    const all = await Promise.all([dev.hello(), dev.hello(), dev.hello()]);
    assert.equal(all.length, 3);
  }, {}, { timeoutMs: 200 });
  await withDevice(null, async (dev) => {
    const p = dev.hello();
    dev.close();
    await assert.rejects(p);
    await assert.rejects(dev.hello(), (e) => e.kind === "closed");
  }, { delayMs: 50 });
});
