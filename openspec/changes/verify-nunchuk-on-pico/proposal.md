# Proposal

## Why

SparrowS v3 の Qwiic に組み込む前に、購入済みの Wii ヌンチャクと Adafruit #4836 を使い、RP2040 が I²C でスティックとボタンを読み取れるか実機で確認する。Pico 単体のブレッドボード試験なら、左右基板や既存 I²C 通信の影響を切り分けられる。

## What Changes

- 初代 Raspberry Pi Pico（RP2040）向けに、Adafruit #4836 を使う 3.3 V の配線と試験手順を定義する。
- Pico SDK で UF2 を生成できる読み取り用 PoC を用意し、7 ビットアドレス `0x52` で初期化して、X/Y と C/Z を USB CDC で確認できるようにする。
- 100 kHz を基準に通信時間、サンプル間隔、通信エラーと復旧を確認する。400 kHz は同じ個体と配線での追加試験とする。

## Capabilities

### New Capabilities

- `nunchuk-input` — Wii ヌンチャクの入力取得、通信状態の観測、通信エラー後の再初期化。

### Modified Capabilities

なし。

## Impact

計画書の Phase 1 を Pico 単体で先行する。実装時の成果物は Pico SDK/CMake の PoC、UF2 のビルド・書き込み・配線手順、実機試験記録。SparrowS v3 の Qwiic 接続先や共有バスの確認、Joypad OS 評価、USB ゲームパッド化は後続の作業とする。
