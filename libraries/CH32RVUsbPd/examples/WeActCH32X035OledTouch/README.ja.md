# WeActCH32X035OledTouch

[English](README.md)

WeAct CH32X035 Core Board の USB-C につないだ PD 充電器が出せる電圧（プロファイル）の一覧を、SH1106 の OLED に出します。
3 つのタッチの端子でカーソルを動かし、選んだ電圧を充電器に頼みます。PPS（電圧を細かく決められるプロファイル）は、
タッチで電圧を 0.1 V ずつ決めてから頼みます。OLED のつなぎ方は [WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.ja.md)
と同じです。画面は文字だけで、TinyGFX の `TinyGFXText` と `TinyGFXText16` でフレームバッファを使わずに描きます（TinyGFX の例
OledText・OledText16）。

## 必要なものと配線

- WeAct CH32X035 Core Board（CH32X035F8U6）
- USB PD の充電器（PPS を試すなら PPS 対応のもの）と USB-C のケーブル
- SH1106 の OLED（128×64、I2C）
- タッチの端子にする線か銅箔を 3 本（指で触れる所）

| つなぐもの | WeAct CH32X035 |
|---|---|
| OLED の VCC / GND | 3.3 V / GND |
| OLED の SDA / SCL | DIO（PC18）/ DCK（PC19） |
| タッチ「上」 | A1（PA1） |
| タッチ「下」 | A4（PA4） |
| タッチ「決定」 | A7（PA7） |

タッチの端子は、アナログの端子ならどれでも使えます（スケッチの `TOUCH_UP`・`TOUCH_DOWN`・`TOUCH_OK`）。ただし、ピンヘッダーで
隣り合う 2 本は使いません。指を置くと隣の端子の値も動き、両方が触れたことになります。A1・A4・A7 は間に 2 本ずつ空いています。
線の先をむき出しにせず、テープや薄い板の上から触れても反応します。

**電圧に注意:** 頼んだ電圧は USB-C の VBUS にそのまま出ます（PD は 20 V まで）。基板そのものは、VBUS からダイオードを通した
VCC を 3.3 V に下げる回路で、回路図（WeActStudio.CH32X035CoreBoard の `WeAct-CH32X035_CoreBoard_V10`）の VCC の範囲は 3.3〜20 V
です。ピンヘッダーの VBUS・VCC にほかの部品をつなぐときは、その部品が頼んだ電圧に耐えるものにします。

TinyGFX はライブラリマネージャで入れます（この例の版は 0.4.0。sketch.yaml のプロファイルでビルドすると自動で入ります）。

## 書き込み

PC につないで書き込みます。手順は [WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.ja.md) と同じです（最初の
1 回は DOWNLOAD キー、2 回目からは基板の USB で）。デバッグの端子を OLED に使うので、このスケッチの動いている間はプローブ
からは書けません。書き終わったら、USB-C を PC から PD の充電器につなぎ替えます。

## 操作と期待する結果

1. 起動すると、最初の一瞬 `DON'T TOUCH` と出ます。この間は端子に触れません（触れていないときの値を覚えます）。
2. 充電器をつなぐと、上に今の契約が大きな字で出て（`5.00V 3.0A` など。PPS の契約なら横に `PPS`）、その下に充電器の
   プロファイルが 5 行ずつ並びます。行は「番号、種類（`FIX` は固定、`PPS` は可変）、電圧、電流」で、今の契約の行の右に
   チェックの印が付きます。
3. 「上」「下」でカーソル（反転した行）を動かし、「決定」で選びます。
   - `FIX` の行: その電圧を頼みます。下の行に `REQUESTING...`、続いて `ACCEPTED`（受け入れた）か `REFUSED`（断られた）が出ます。
     断られたときは、前の契約のままです。
   - `PPS` の行: 下の行が反転して `SET 5.00V` になります。「上」「下」で 0.1 V ずつ（触れたままにすると続けて）変え、「決定」で頼みます。
4. PD を話さない USB-C の電源では `NO PD (TYPE-C ONLY)`、何もつながないと `CONNECT A PD CHARGER` と出ます。

## API と処理の流れ

| API | この例での使い方 |
|---|---|
| `USBPD.begin()` | PD のドライバを裏で動かし始めます。接続の検出、仕様のタイマー、PPS の維持は `delay()` と `loop()` の戻りで進むので、`maintain()` は呼びません。 |
| `USBPD.ready()` / `connected()` | 契約ができたか、PD を話さない電源か、何もないかを分けます。 |
| `USBPD.profileCount()` / `profile(i)` | 充電器が広告したプロファイル。`kind`、`min_mv` / `max_mv`、`max_ma` を表示します。 |
| `USBPD.requestProfile(i, mv)` | 選んだプロファイルを頼みます（PPS は電圧も渡す）。答えを待つので、最大約 1.5 秒戻りません。 |
| `USBPD.voltage()` / `current()` / `contractProfile()` / `pps()` | 今の契約。測った値ではなく、充電器との約束です。 |
| `TinyGFXText` / `TinyGFXText16` | プロファイルと下の行は 5x8 の字（25 文字×8 行）、契約は 7x14 の字（2 行分の高さ）。行ごとに全部を書いてから `clearToEndOfLine()` で残りを消すので、先に消さず、ちらつきません。カーソルの行は `setInverted(true)` で右端まで光らせます。 |
| `touchRead(pin)` | タッチの数値。触れていないときの値の 1/8 を超えて上がったら触れたとします。 |

画面は、何か変わったときと 1 秒ごとに描き直します（契約は充電器の側からも変わるため）。

## 改造するときの注意

- 軽く触れて反応しないときは `THRESHOLD_DIVISOR` を上げ、触れていないのに動くときは下げます。端子の線を長くすると、
  起動時の値も変わります（起動のたびに覚え直します）。
- PPS の 1 歩は `PPS_STEP_MV` です（充電器の刻みは 20 mV）。
- 電流は指定していません（`requestProfile()` の 3 つ目を 0 にすると、プロファイルの最大）。負荷に合わせて小さく頼むときは
  3 つ目に mA を渡します。
- `SerialUSB.begin()` を消さないでください。USB のデバイスを動かさずにデバッグの端子を手放すと、次の書き込みは DOWNLOAD
  キーでしかできません。

## 関連資料

- [スケッチ](WeActCH32X035OledTouch.ino)
- [CH32RVUsbPd](../../README.ja.md)：PD のライブラリと、ほかの PD の例（ListProfiles・CycleVoltages・PpsVoltageControl）
- [WeActCH32X035OledSH1106TinyGFX](../../../CH32RV/examples/08.Boards/WeActCH32X035/WeActCH32X035OledSH1106TinyGFX/README.ja.md)：OLED と書き込みの手順
- [TouchRead](../../../CH32RV/examples/02.GPIO/TouchRead/README.ja.md)：タッチの値の読み方
