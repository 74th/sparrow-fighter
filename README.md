# Sparrow Fighter

<img src="docs/sparrowsv3-gaming-style.jpg" alt="SparrowS v3 のゲーム用キー配置" width="400">

Sparrow Fighter は、分割キーボード **SparrowS v3** を PC 向けの **USB HID または XInput ゲームパッド**として使うファームウェアです。左基板のスイッチを十字キー、右基板のスイッチをボタンとして使います。

**Wii ヌンチャクは任意の拡張です。** 接続すると左アナログスティックと C/Z ボタンが加わります。ヌンチャクがなくても、同じファームウェアで十字キーとボタンを使えます。

## SparrowS v3 とは

SparrowS v3 は、右手のそばにマウスやトラックパッドを置きやすいように設計された、左右分割型の自作キーボードです。ガスケットマウントのケースを採用し、追加の I²C デバイスを接続するための Qwiic ポートも備えています。

BOOTH でキットを購入できます。

- [SparrowS v3 自作キーボードキット](https://74th.booth.pm/items/6655442)
- [半組立済・SparrowS v3 自作キーボードキット](https://74th.booth.pm/items/6726537)

## ダウンロードして使う

通常は [最新の GitHub Release](https://github.com/74th/sparrow-fighter/releases/latest) から `sparrows_v3_gamepad.uf2` をダウンロードしてください。自分でビルドする場合は、後半の「ゲームパッド用 UF2 をビルドする」を参照してください。

## 書き込んで使う

1. USB を抜いた状態で、SparrowS v3 の左右基板を接続します。右基板には既存の CH32V003 ファームウェアを使います。
2. 左基板の BOOT を押しながら USB で PC に接続し、`RPI-RP2` ドライブにゲームパッド用 UF2 をコピーします。
3. 再起動後、PC のゲームコントローラーテスト画面で `SparrowS v3 Gamepad` を選び、スイッチの反応を確認します。Windows では `joy.cpl` を使えます。

カスタムファームウェアや設定を復元する必要がある場合は、書き込み前に左基板のフラッシュを保存できます。

## 初期割り当て（既定プロファイル）

ブラウザ設定ツールで変更しない限り、次の割り当てで動作します。変更方法は下の「ブラウザでキー割り当てを設定する」を参照してください。

![初期キー割り当て](docs/keymap.png)

行・列は QMK rev3 のレイアウトと同じ 0 始まりです。上から行 0–4、左端から列 0–13 です。右側は列 7–13。該当位置にスイッチを実装してください。[QMK rev3 のレイアウト](https://github.com/74th/qmk_firmware_sparrow_keyboard/blob/sparrow/keyboards/sparrow62/rev3/keyboard.json)

| 入力 | 位置 / 出力 |
| --- | --- |
| 次のプロファイル | `(0, 0)`（全プロファイル共通） |
| 十字キー上・左・下・右 | `(1, 3)`・`(2, 2)`・`(2, 3)`・`(2, 4)` |
| A・B・X・Y | `(2, 9)`・`(2, 10)`・`(1, 9)`・`(1, 10)` |
| LB・RB・LT・RT | `(1, 11)`・`(1, 12)`・`(2, 11)`・`(2, 12)` |
| Guide・Back・Start | `(0, 11)`・`(0, 12)`・`(0, 13)` |
| LS・RS | `(3, 12)`・`(3, 13)` |
| 親指キー | `(4, 5)` LB・`(4, 6)` LT・`(4, 8)` A・`(4, 9)` B |
| ヌンチャク C・Z | LB・LT |
| 左スティック X・Y | ヌンチャク X・Y。Y は HID の上が負になるよう反転 |

反対方向の同時押しは各軸をニュートラルにします。スイッチは 5 ms 安定後に確定します。未割り当てスイッチと右拡張4キーは出力されません。右基板の通信失敗時は右側ボタンが解放されます。

## ヌンチャクを追加する（任意）

USB を抜いてから、Wii ヌンチャクを Adafruit Wii Nunchuck Breakout Adapter（#4836）に挿し、アダプターを左基板の CH10 に Qwiic ケーブルで接続します。CH10 が公称 3.3 V の構成を使います。同じゲームパッド用 UF2 で、左アナログスティックと C/Z ボタンが使えます。スティックの既定中心値は 128 で、個体差によるドリフトは校正できます。[SparrowS v3 の配線と実機試験](docs/hardware.md)

ヌンチャクを外した状態からでも起動できます。未接続・通信失敗時には左スティックが中心、C/Z が解放の状態になり、基板のキー入力は引き続き使えます。

### スティックの校正

設定ページの「スティックの校正」では、X・Y 軸それぞれの負側・正側の入力到達値、中心、デッドゾーン、サチュレーションを設定できます。未補正の表示値を見ながらスティックを各方向にいっぱいまで倒し、表示された値をそれぞれの到達値に入力してください。入力は XInput 相当の値（約 258 刻み）で、中心はヌンチャクの生値（0〜255）です。

デッドゾーンは中心付近で入力をゼロにする割合、サチュレーションは可動域の何 % で最大出力に達するかを表します。中心は両端の間、デッドゾーンはサチュレーションより小さくしてください。ブラウザのプレビューは未保存の値を使いますが、実際のゲーム出力には「デバイスに保存」後に反映されます。既存の設定は校正値を既定値にして引き継ぎます。

校正の初期値は各軸とも到達値 `-21930 / 21930`、中心生値 `128`、デッドゾーン `10%`、サチュレーション `100%` です。保存済みの校正値はファームウェアの更新後も維持されます。

## ブラウザでキー割り当てを設定する

Chrome または Edge で [Sparrow Fighter 設定ページ](https://74th.github.io/sparrow-fighter/) を開き、「デバイスに接続」から `SparrowS v3 Gamepad` を選びます。ローカルの `web/index.html` を使う場合は、`python3 -m http.server -d web 8000` を実行して `http://localhost:8000/` を開きます（HTTPS または localhost が必要です）。

- ゲームパッドモードは新規・初期設定時は XInput です。HID を使うには HID を選んで保存し、USB を抜き差ししてください。モードが変わるとブラウザのデバイス選択を再度求められる場合があります。保存済みのモードはファームウェアの更新後も維持され、旧版の設定は HID として読み込まれます。
- XInput のボタン 1〜13 は順に A、B、X、Y、LB、RB、Back、Start、LS、RS、LT、RT、Guide です。LT/RT は押すと最大値、14〜16 は XInput では出力されません。ヌンチャクは左スティックです。
- 設定ページにつながらない場合は、BOOT を押しながら接続して以前の UF2 を書き戻せます。XInput モードの保存後に旧版を書き戻すと、新形式の設定が旧版に認識されない場合があります。

- プロファイルは 4 つ。名前（UTF-8 で 23 バイトまで）、LED の色、62 個の物理スイッチとヌンチャク C/Z の割り当てを持ちます。スティックは左スティックに割り当てられます。キー配置は SparrowS v3 の実物（キーの幅、列ごとのずれ、傾いた親指キー）に合わせて表示します。
- **1 つのキーに複数の出力**を割り当てられます（十字キーの 4 方向、ボタン 1–16 の任意の組み合わせ。1 回の押下で同時に出力）。上と下、左と右の同時出力は従来どおりニュートラルになります。
- **本体のキーでプロファイルを切り替える**には、「プロファイル切替キー」（次へ／前へ）を指定します。切替キーは全プロファイル共通の固定キーで、どのプロファイルでも同じキーのまま、ゲームパッドの出力には使われません（ヌンチャク C/Z も指定可。指定するとそのキーの割り当ては全プロファイルで解除されます）。切り替えはフラッシュに書かず、電源を入れ直すと「起動時」のプロファイルに戻ります。設定ページは 1 秒ごとに使用中のプロファイルを確認して表示します。
- **LED** はプロファイルの色で光ります（WS2812、GP10、QMK rev3 と同じ。明るさは QMK の上限 185/255 に合わせています）。LED の個数は CMake の `-DSPARROW_LED_COUNT=n`（既定 1）で変更できます。
- 「このプロファイルを使う」で、使用中かつ起動時のプロファイルを切り替えます（即時に保存）。「デバイスに保存」で名前・割り当てを保存し、読み戻して一致を確認します。状態は 未接続／接続済み・保存済み／未保存の変更あり／切断されました で表示されます。
- 割り当てはデバイスのフラッシュ末尾 8 KiB（2 セクター、1 KiB のレコード）に保存されます。以前の版（プロトコル 1）で保存した設定は、そのまま読み込まれ、次回の保存で新形式になります。この版のファームウェアと設定ページは同じ版を使ってください。保存は追記式のログで、電源断や書き込み中のリセットが起きても、直前の完全な設定か新しい完全な設定のどちらかで起動します。保存データが壊れていれば初期設定で起動します（スイッチ操作は常に使えます）。
- 別のタブ／PC で保存された後の古い画面からの保存は、リビジョン不一致で拒否されます。「デバイスから再読み込み」で最新を読み込んでください。
- 保存時、フラッシュ消去（約 50 ms、8 回に 1 回）と書き込み（約 1–2 ms）の間はファームウェアが停止し、その間の入力が遅れます。ゲーム中には保存しないでください。
- ゲームパッド用 UF2 を書き込んでも、フラッシュ末尾の設定は消えません（UF2 は先頭からイメージ分のみ書き込みます）。末尾を含めて消すには `picotool erase` などを使います。リンカースクリプトはフラッシュ容量から末尾 8 KiB を除いてあり、イメージが重なるとビルドに失敗します。

プロトコル（USB HID の独立したベンダー定義インターフェース、使用ページ `0xFF5F`、64 バイトのリクエスト／レスポンス、バージョン 4）は `firmware/config_proto.h` にあります。古い設定ページとは互換性がないため、ファームウェアとページを同じ版にしてください。

### Linux で権限エラーになる場合

まず何も設定せずに試してください。接続時に `Failed to open the device` と出る場合だけ、`/dev/hidraw*` の権限が原因です。この機器だけに権限を与える udev ルールを追加します（全 hidraw を開放する `chmod 666` は避けてください）。

```sh
sudo tee /etc/udev/rules.d/70-sparrow-fighter.rules <<'EOF'
KERNEL=="hidraw*", SUBSYSTEM=="hidraw", ATTRS{idVendor}=="cafe", ATTRS{idProduct}=="4011", TAG+="uaccess"
EOF
sudo udevadm control --reload
sudo udevadm trigger --subsystem-match=hidraw
```

その後 USB を抜き差ししてください。`uaccess` はログイン中のユーザーにだけアクセスを与えます。

## ゲームパッド用 UF2 をビルドする

Pico SDK（動作確認に使用した版は 2.1.1）、TinyUSB を含む SDK のサブモジュール、Arm GNU Toolchain（`arm-none-eabi-gcc` と `arm-none-eabi-g++`）、CMake、Ninja、Python 3 を用意します。Pico SDK 2.x で UF2 を生成するには picotool も必要です。SDK が picotool を取得できない環境では、インストール済みの `picotoolConfig.cmake` があるディレクトリを CMake の `-Dpicotool_DIR=パス` で指定できます。LED 用の PIO プログラムのために `pioasm` も使います。ホストの GCC が新しくて SDK 同梱の `pioasm` をビルドできない場合は、インストール済みの `pioasmConfig.cmake` があるディレクトリを `-Dpioasm_DIR=パス`（例: `~/.pico-sdk/tools/2.1.1/pioasm`）で指定します。[Pico SDK](https://github.com/raspberrypi/pico-sdk)

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S . -B build/gamepad -G Ninja -DPICO_BOARD=pico
cmake --build build/gamepad --target sparrows_v3_gamepad
```

出力は `build/gamepad/sparrows_v3_gamepad.uf2` です。

## テスト

```sh
mkdir -p build
FW="-std=c11 -Wall -Wextra -Werror -pedantic -Ifirmware"
cc $FW firmware/config.c firmware/gamepad_logic.c tests/gamepad_test.c -o build/gamepad_test && build/gamepad_test
cc $FW firmware/xinput_report.c tests/xinput_report_test.c -o build/xinput_report_test && build/xinput_report_test
cc $FW -fsanitize=address,undefined firmware/config.c firmware/config_store.c firmware/config_proto.c \
    firmware/gamepad_logic.c tests/config_test.c -o build/config_test && build/config_test   # 保存・電源断・プロトコル
cc -std=gnu11 -Wall -Wextra -Ifirmware -I"$PICO_SDK_PATH/lib/tinyusb/src" -DCFG_TUSB_MCU=OPT_MCU_RP2040 \
    firmware/usb_descriptors.c firmware/config.c firmware/gamepad_logic.c tests/usb_report_test.c \
    -o build/usb_report_test && build/usb_report_test
cc $FW firmware/config.c firmware/config_store.c firmware/config_proto.c tests/proto_bridge.c -o build/proto_bridge
npm run test:web          # 実ファームウェアのプロトコル処理を使う JS クライアントの試験
node tests/web/browser_smoke.mjs [スクリーンショット保存先]   # Firefox ヘッドレス＋モック WebHID（geckodriver がなければスキップ）
```

`web/layout.js` と `firmware/layout_mask.h` は `python3 tools/gen_layout.py <QMK の keyboards/sparrow62/rev3/keyboard.json> <同 keymaps/via/via.json>` で生成しています（行列は keyboard.json、キーの幅・位置・回転は via.json の定義）。実機の WebHID 接続（Chrome/Edge）と電源断の実機試験は未実施です。

## 周期と実機確認

USB エンドポイントの間隔は 1 ms ですが、実際の入力遅延は 1 ms とは限りません。左マトリックスは QMK と同じ列ごと 100 µs の安定待ちを行い、全7列だけでも最低 700 µs です。待機中は USB を処理します。右基板は読み取り完了から 1 ms 以上間隔をあけ、100 kHz の5バイト転送時間や他の I²C 処理が加わります。失敗時は 10 ms 間隔で再試行します。ヌンチャク要求の開始間隔は最低 5 ms です。I²C は共有され、各転送は最大 2 ms のタイムアウト付きですが同期実行されます。したがって 250 µs スキャンや 1 ms 台の入力遅延は保証されず、実機計測は未実施です。

1. PC のゲームコントローラーテスト画面で `SparrowS v3 Gamepad` が認識されることを確認します。
2. 割り当て表の各スイッチ、複数同時押し、上下・左右の同時押しと斜めを確認します。
3. ヌンチャクを追加した場合は両軸と C/Z の全状態を確認します。ヌンチャクを外して起動し、基板のスイッチが使えることと、スティックが中心・C/Z が解放であることを確認します。配線変更は USB を抜いて行います。
4. 必要ならロジックアナライザーや USB キャプチャーでスキャン間隔・応答時間を測定します。

ホスト側テストは下の「テスト」を参照してください。

## 開発用のヌンチャク診断（USB CDC）

診断用の `nunchuk_pico` ターゲットは、初代 Raspberry Pi Pico（RP2040）で Wii ヌンチャクを読み取り、USB CDC のシリアル端末にスティックの X/Y と C/Z ボタンの状態を表示します。基準設定は I²C **100 kHz**、要求の開始間隔 **5 ms** です。

### 用意するもの

- 2.54 mm ピンヘッダー付きの初代 Raspberry Pi Pico、ブレッドボード、ジャンパー線
- Wii ヌンチャクと Adafruit Wii Nunchuck Breakout Adapter（#4836）
- #4836 用の 2.54 mm オスヘッダー、または STEMMA QT / Qwiic（JST-SH 4 ピン）からブレッドボード用のオスピンに変換するケーブル
- データ通信対応の Micro USB ケーブルと PC

### 3.3 V で配線する

1. USB を抜いた Pico をブレッドボードの中央溝にまたがせます。
2. 次の 4 本を配線します。Pico を部品面から見て USB 端子を上にすると、左上から物理ピン 1、2 の順です。QT ケーブルを使う場合は、信号名をケーブルのピン配列と照合します。
3. ヌンチャクの切り欠きを #4836 の `Notch Up!` 側に合わせて差し込みます。

| 信号 | Pico | 物理ピン | Adafruit #4836 |
| --- | --- | ---: | --- |
| SDA | GP0 / I²C0 SDA | 1 | SDA |
| SCL | GP1 / I²C0 SCL | 2 | SCL |
| 3.3 V | 3V3(OUT) | 36 | VIN（QT 側は電源線） |
| GND | GND | 38 | GND |

#4836 の `3V` 端子はレギュレーター出力なので開放します。Pico の VBUS と VSYS も開放します。初回は短い配線で、#4836 の SDA/SCL に実装されている各 10 kΩ のプルアップを使います。配線の確認にはメーカー資料を参照してください。[Raspberry Pi Pico 公式ピン配置](https://pip-assets.raspberrypi.com/categories/610-raspberry-pi-pico/documents/RP-008309-DS-1-Pico-R3-A4-Pinout.pdf?disposition=inline)・[Adafruit #4836 の端子と挿し込み方向](https://learn.adafruit.com/adafruit-wii-nunchuck-breakout-adapter/pinouts)

### UF2 をビルドする

リポジトリのルートで、`PICO_SDK_PATH` を手元の SDK のパスに設定して実行します。

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
for khz in 100 400; do
    cmake -S . -B "build/nunchuk-${khz}khz" -G Ninja \
        -DPICO_BOARD=pico -DNUNCHUK_I2C_HZ="${khz}000" -DNUNCHUK_POLL_MS=5 &&
    cmake --build "build/nunchuk-${khz}khz" --target nunchuk_pico || break
done
```

| 設定 | UF2 |
| --- | --- |
| 100 kHz / 5 ms | `build/nunchuk-100khz/nunchuk_pico.uf2` |
| 400 kHz / 5 ms | `build/nunchuk-400khz/nunchuk_pico.uf2` |

`NUNCHUK_I2C_HZ` の既定値は `100000` で、比較用に `400000` を指定できます。`NUNCHUK_POLL_MS` は要求の開始間隔の下限で、既定値は `5` です。転送と 2 ms の準備待ちにそれ以上かかる場合、実際の間隔は長くなります。

### Pico に書き込んで入力を見る

1. Pico の BOOTSEL ボタンを押したまま USB で PC につなぎ、`RPI-RP2` ドライブが現れたらボタンを放します。
2. 100 kHz の `nunchuk_pico.uf2` をドライブにコピーします。Pico が再起動すると USB CDC のシリアルポートが現れます。[Raspberry Pi の BOOTSEL 手順](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html#bootsel-mode)
3. シリアル端末で Pico のポートを開きます。Linux では `/dev/ttyACM0`、macOS では `/dev/cu.usbmodem*`、Windows ではデバイス マネージャーで確認した `COM` ポートが目安です。Linux で画面表示とログ保存を同時に行う例です。

   ```sh
   picocom -b 115200 /dev/ttyACM0 | tee nunchuk-100khz.log
   ```

4. スティックを左右・上下に動かし、中央に戻したときの `X`/`Y` を見ます。各位置とボタン状態は 0.1 秒以上保つと読み取りやすくなります。C のみ、Z のみ、両方、両方を離した順に、`C`/`Z` が `1/0`、`0/1`、`1/1`、`0/0` になることを確認します。

```text
input  X=128  Y=126  C=0  Z=0
input  X=243  Y=127  C=1  Z=0
```

表示値は例です。X/Y は 0〜255 の生値で、入力行は最大 20 回/秒です。検出、初期化、最初の読み取りはそれぞれ `detected`、`initialized`、`first_frame` と表示されます。起動後に端末を開いたときは毎秒の `stats` 行にある `detected`、`initialized`、`first_frames` の累計で確認できます。

| `stats` の項目 | 意味 |
| --- | --- |
| `state` / `input` | 接続・初期化・読み取りの状態と入力の有効性 |
| `i2c_hz` / `sdk_hz` | 指定速度と Pico SDK が返す設定速度 |
| `poll_ms` / `ready_us` | 要求の開始間隔の下限と書き込み完了後の準備待ち |
| `success` / `errors` / `timeouts` | 起動後の取得成功数、転送失敗数、そのうちタイムアウトした件数 |
| `i2c_us` | 直近の成功サンプルでの I²C 書き込みと読み取りの API 呼び出し時間の合計 |
| `request_to_read_us` | 直近の要求開始から読み取り完了までの時間。準備待ちを含む |
| `sample_interval_us` | 連続する成功サンプルの読み取り完了間隔。初回と復旧直後は `0` |

転送失敗時は `error stage=… result=… input=invalid` を出し、250 ms 後に再検出します。入力が無効な間は集計行の計測値を `0` とし、X/Y と C/Z の表示を止めます。

実機試験では 100 kHz で 60 秒以上のログを保存します。その後、USB を抜いてヌンチャクを外し、アダプターだけで起動して `state=disconnected input=invalid` と `errors` の増加を確認します。100 kHz で動作を確認できたら、同じ個体・配線・要求間隔で 400 kHz の UF2 を試し、動作可否と計測結果を記録します。

今回の測定値と未確認項目は [Pico 単体試験の記録](docs/nunchuk-pico-bench.md) にまとめています。

### PC 上でプロトコルをテストする

C コンパイラーで、既知のフレームの X/Y と C/Z の全 4 状態、要求と読み取りの計時、NACK・タイムアウト・短い読み取りの注入を検証します。タイムアウト後は同じ状態機械のまま再検出・初期化・取得を確認します。

```sh
mkdir -p build
cc -std=c11 -Wall -Wextra -Werror -pedantic -Ifirmware \
    firmware/nunchuk.c tests/nunchuk_test.c -o build/nunchuk_test
build/nunchuk_test
```
