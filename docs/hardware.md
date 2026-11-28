# SparrowS v3.0.2 での Wii ヌンチャク試験

## 回路図で確認した接続

| コネクター | 電源 | 信号 |
| --- | --- | --- |
| 左 CH10 | U1 の出力 `VBUS`（AMS1117-3.3 実装時は公称 3.3 V） | GP0 の I²C0 SDA、GP1 の I²C0 SCL |
| 右 CH3 | 左右間で供給される同じ `VBUS` | 左 CH10 と同じ I²C バス |
| 左 CH9（TopPlateLED） | LED 用 | LED データ線 |

左基板では USB の `+5V` が U1 の入力に入り、U1 の出力が `VBUS` として CH10 と左右間接続へ分岐する。`VBUS` はさらに U3（CH213K）を経由して基板内の `+3V3` へつながる。R1/R2 は SDA/SCL をそれぞれ 1 kΩ で `+3V3` にプルアップしている。既存 QMK の右手 CH32V003 は 7 ビットアドレス `0x20`、追加4キーパッドは `0x21`。ヌンチャクの `0x52` とアドレスは重複しない。右手通信との同時読み取りは別途確認する。[左基板回路図](https://github.com/74th/sparrow62-buildguide/blob/master/datasheets/SparrowSV3-left-3.0.2-semantics.pdf) · [右基板回路図](https://github.com/74th/sparrow62-buildguide/blob/master/datasheets/SparrowSV3-right-3.0.2-semantics.pdf) · [既存 QMK ソース](https://github.com/74th/qmk_firmware_sparrow_keyboard/tree/sparrow/keyboards/sparrow62/rev3)

## CH10 での接続試験

Adafruit #4836 のホスト側 SDA/SCL は VIN へプルアップされる。U1 に AMS1117-3.3 を実装した左基板では、CH10 の電源は公称 3.3 V なので、GND・電源・SDA・SCL の4線で接続できる。SparrowS v3 左基板を最初の試験対象にし、右基板への TRRS は外した状態で始める。[Adafruit 回路図](https://learn.adafruit.com/adafruit-wii-nunchuck-breakout-adapter/downloads)

1. #4836 を外した状態で左基板を USB で給電し、CH10 の電源と GND の間が約 3.3 V であることを確認する。
2. USB を抜き、左基板の CH10 と #4836 を4線の Qwiic ケーブルで接続する。
3. 左基板の BOOT を押しながら USB で接続する。BOOTSEL で既存のフラッシュをバックアップし、100 kHz・5 ms の検証用ファームウェアを書き込む。試験中の USB は CDC として動作する。試験後はバックアップから元のキーボードファームウェアを復元できる。[SparrowS v3 ビルドガイド](https://github.com/74th/sparrow62-buildguide/blob/master/SparrowS_v3.md)
4. USB CDC で `0x52` の初期化と X/Y・C/Z を確認する。接続が不安定なら、SDA/SCL のアイドル時の電圧を GND に対して確認する。波形を見られる場合は LOW 電圧も確認する。左基板の 1 kΩ と #4836 の 10 kΩ がホスト側で並列になるため、追加のプルアップは入れずに試す。

## 実機結果

2026-11-28 に SparrowS v3 左基板へ検証用 UF2（100 kHz、要求間隔 5 ms）を書き込み、`0x52` の検出、初期化、USB CDC での入力フレーム受信を確認した。静止時のログは `X=126 Y=131 C=0 Z=0`。初回取得前に通信エラーが29件あり、最初の有効なフレーム取得後の観測では成功数が126件から926件へ増え、エラーは増えなかった。タイムアウトは0件。

CH10 直結でスティックを操作し、X と Y の両軸が変化することを USB CDC で確認した。C/Z は解放、C のみ、Z のみ、同時押しの4状態すべてを取得した。

先行するブレッドボード試験は [Pico 単体試験の記録](nunchuk-pico-bench.md) を参照。
