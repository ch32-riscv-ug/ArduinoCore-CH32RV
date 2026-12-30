# 困ったとき

[English](troubleshooting.md)

症状から原因と直し方を引くページです。まず表で近いものを探し、リンク先の節か文書へ進んでください。

## 症状から探す

### ビルドが止まる

| 出るもの | 原因と直し方 |
|---|---|
| `will not fit in region 'FLASH'`、`Sketch too big` | フラッシュが足りない。Part Number が実際の型番かを確かめ、[小さくする](small-sketch.ja.md) |
| `will not fit in region 'RAM'` | グローバル変数が多すぎる。大きな配列を減らす。[メモリと容量](memory.ja.md) |
| `no LED_BUILTIN on this board` | Generic のボードは LED の端子を知らない。スケッチの先頭に `#define LED_BUILTIN PC1` のように書く |
| `use of undeclared identifier` に端子や関数の名前 | その系列に無い端子か機能。[系列ごとの対応と制約](../reference/support-status.ja.md) |
| ほかのコアではビルドできたスケッチが通らない | [ほかの環境から移るとき](moving-from-other-cores.ja.md) |

### ポートが出ない、開けない

| 症状 | 原因と直し方 |
|---|---|
| Linux で WCH-Link、OEP プローブ、USB のブートローダーが出ない | [udev のルール](#linux-で-wch-link-や-oep-プローブが一覧に出ない開けない)が無い |
| USB で動いていたボードのポートが消えた | USB を使わないスケッチを書いた。BOOT で入れ直す（[下の節](#usb-で書くときbootdownloadキーで入れたのに書けない)） |
| つないであるポートなのに、`arduino-cli upload` が `Error getting port metadata: port not found` で止まる | arduino-cli がポートを探すのは既定で 1 秒。プローブが多いときや PC が忙しいときは足りない。`--discovery-timeout 10s` を付ける |
| `--discovery-timeout` を付けると、`arduino-cli` の `upload` や `monitor` が、その時間だけ待ってから始まる | ポートが 10 個を超える PC では、arduino-cli が USB の ID を Arduino のサーバーに問い合わせている間にポートを取りこぼすことがある。`arduino-cli config set network.cloud_api.skip_board_detection_calls true` で問い合わせを止める |
| UIAPduino が出ない | 出るのはブートローダーの間だけ。[UIAPduino の書き込み](uiapduino-hid-upload.ja.md) |

### 書き込みが止まる

書き込みの道具（ch32rv）は、失敗の種類を終了コードで知らせます。IDE の出力の最後に出ます。

| 終了コード | 意味 | まず確かめること |
|---|---|---|
| 10、11 | プローブやボードが見つからない、開けない | USB の接続、Linux の権限 |
| 13 | ほかの操作が使っている | シリアルモニターやデバッグを閉じる。別の書き込みが終わるのを待つ |
| 14 | 候補が 2 台以上ある | ポートを選ぶか、1 台だけつなぐ |
| 15 | パスワードが無い、違う | ArduinoOTA のパスワード |
| 20、22 | 石が答えない | 電源、GND、SWDIO / SWCLK（SWIO）の配線。[デバッグの端子を使うスケッチ](#デバッグの端子を手放した後プローブでつながらない)が入っていないか |
| 21 | 読み出し保護が掛かっている | [外して書く](#書き込みが-errortarget-protectedexit-21で止まる) |
| 23 | ボードかポートの選び違い。石が選んだ型番と合わない | [型番と石が違うとき](upload-routes.ja.md#選んだ型番と実物の石が違うとき) |
| 24 | その書き方ではできない | 全消去を選んでいたら Disabled にする。[書き込み経路](upload-routes.ja.md) |
| 30、40 | 途中で通信が崩れた、読み返しが合わない | 線を短くする。もう一度書く |
| 50 | 書けたが、スケッチが動き出さない | [止まる、リセットを繰り返す](#止まるリセットを繰り返す) |

### 動くが、おかしい

| 症状 | 原因と直し方 |
|---|---|
| シリアルモニターに何も出ない、化ける | [うまく出ないとき](debug-output.ja.md#うまく出ないとき) |
| 止まる、勝手にリセットする | [下の節](#止まるリセットを繰り返す) |
| `printf()` の `%.2f` が `%.2f` のまま出る | [printf と浮動小数](printf-float.ja.md) |
| 端子が動かない | デバッグ・リセット・USB・水晶と兼用でないか。[使う前に確かめる端子](pins-and-peripherals.ja.md#使う前に確かめる端子) |
| PWM の周波数が、ほかの端子を変えたら変わった | 同じタイマーを使っている。[タイマーの取り合い](pins-and-peripherals.ja.md#タイマーの取り合い) |
| I2C の相手が見つからない | プルアップ抵抗、電源、SDA と SCL の向き。例 [I2CScanner](../../libraries/Wire/examples/I2CScanner/README.ja.md) でアドレスを調べる |
| `millis()` が遅れる | 割り込みを長く止めている。休止を端子で起こした。[休止と時刻](low-power-and-time.ja.md) |
| コールバックが呼ばれない | `loop()` から戻っていない。[よくある間違い](sketch-guide.ja.md#よくある間違い) |
| USB が認識されない、切れる | [USB の困ったとき](usb.ja.md#困ったとき) |
| ネットワークにつながらない | [ネットワークのうまくいかないとき](networking.ja.md#うまくいかないとき) |

## 書き込みが `error[target-protected]`（exit 21）で止まる

チップに読み出し保護が掛かっています。出荷時に保護された板もあります（PPVision CH32X035）。

- ツール > Remove Read Protection Before Sketch Upload を Enabled（`remove`）にして、もう一度書き込みます。
- 保護を外すと、コードの flash が全部消えます（`Preferences` や `CH32RV_FLASH_STORE` の保存も）。
- 書き終わったら Disabled に戻しておくと、別の保護された板をうっかり消さずに済みます。

詳しくは [書き込み経路](upload-routes.ja.md#読み出し保護を外して書くremove-read-protection-before-sketch-upload) にあります。

## USB で書くとき、BOOT（DOWNLOAD）キーで入れたのに書けない

- **BOOT の間は、スケッチの `ch32rv-app://` の口はありません。** スケッチが止まってブートローダーに変わったので、ブートローダーの口
  （`ch32rv-isp://` や UIAPduino の `ch32rv-hid://`）を選ぶか、いつも一覧にある `ch32rv-bootloader://WAIT_FOR_BOOT` を選びます。
- **石に最初から入っている USB のブートローダーは、約 10 秒でスケッチに戻ります。** 先に BOOT で入れておくと、ビルドの間に戻ってしまうことがあります。
  `WAIT_FOR_BOOT` を選んで書き込みを押し、待ちに入ってから BOOT で入れるのが確実です（60 秒待ちます）。
- **2 回目からは BOOT は要りません。** 書いたスケッチが `SerialUSB` などで USB を動かしていれば、`ch32rv-app://` の口かその
  シリアルポートを選んで書けます。できる系列は [書き込み経路](upload-routes.ja.md#2-回目から) の表にあります。

## Linux で WCH-Link や OEP プローブが一覧に出ない、開けない

udev のルールが入っていません。最初に一度入れます（[はじめかた](getting-started.ja.md#linux-の権限)）。

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<版>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

## 止まる、リセットを繰り返す

順に調べると、原因を絞れます。

1. **リセットの理由を出す。** `setup()` の先頭で `CH32RV.getResetReasonName()` を表示します。

   ```cpp
   #include <CH32RV.h>

   void setup() {
     Serial.begin(115200);
     Serial.print("reset: ");
     Serial.println(CH32RV.getResetReasonName());
   }

   void loop() {}
   ```

   | 理由 | 見る所 |
   |---|---|
   | `panic` | スタックがあふれた（Stack Check を選んでいるとき）。2 へ |
   | `watchdog` | `CH32RV.wdtFeed()` までに時間が掛かりすぎている。[ウォッチドッグ](low-power-and-time.ja.md#ウォッチドッグ) |
   | `poweron`（触っていないのに） | 電源が落ちている。モーターや LED が動く瞬間の電圧、USB の口の電流を確かめる |

2. **スタックを見張る。** ツール > Stack Check を Reset on overflow にして書き直します。あふれるとリセットし、理由が `panic` になります。
   大きな配列をローカル変数から `static` に移すか、Stack Size を上げます（[スタックとヒープの境目](sketch-guide.ja.md#6-スタックとヒープの境目)）。
3. **失敗の理由を出す。** ツール > Core Debug Level を Error 以上にすると、コアとライブラリが失敗した所を `Serial` に出します（[ログ出力](logging.ja.md)）。
4. **止まった場所を見る。** プローブがあれば、[デバッガ](debugger.ja.md)で止めて、どの関数にいるかを見ます。無効な番地を読み書きすると、
   スケッチはそこで止まります。

電源を入れた直後から動かないときは、クロックの設定も確かめます。Clock Source が `crystal` なら、基板に水晶があり、周波数が合っているかを見ます
（[Clock Source](board-menus.ja.md#clock-sourceclocksrc)）。

CH32H415 / H416 / H417 が、書き込みやリセットの後は動くのに電源の入れ直しでは動かないときは、`ch32rv recover` を実行します。
`boot-area-empty` と出たら、石に最初から入っているブートローダーが消えています。この石は電源投入時にそこから始まるので
（H41x には、スケッチから直接始まる石もあります）、プローブでのリセット（`ch32rv reset`）の後だけ動きます。書き戻すには、ブートローダーの残っている別の
CH32H415 / H416 / H417 から読み出し、消えた石に書きます。

```sh
ch32rv read --range 0x1fff0000+0x2c00 -o boot.bin    # 残っている石
ch32rv flash boot.bin --at 0x1fff0000                # 消えた石
```

ここでは、ch32rv は消去済みの領域にだけ書きます。ほかの中身があるときは、何も書かずに断ります。

## デバッグの端子を手放した後、プローブでつながらない

`CH32RV.releaseDebugPins()` を呼んだスケッチは、次のリセットまでデバッグの端子（X035 の PC18 / PC19、V003 の PD1 など）を
普通の端子として使うので、WCH-Link や OEP プローブからつながりません。

- USB で書ける石（X035 など）は、`ch32rv-app://` の口かシリアルポートで書きます。手放すスケッチの中で USB のデバイスを
  動かしておかないと、次は基板の BOOT / DOWNLOAD キーでしか書き直せません。
- USB の書き込みが無い石（V00x など）は、電源を入れ直して、起動待ちの間に書き込みます。危ない試しのスケッチには
  `-DCH32RV_BOOT_HOLD_MS=1000` を付けておくと、リセット直後に捕まえられます（[起動待ち](upload-routes.ja.md#接続できなくなるイメージを試すとき起動待ち)）。
- それでも捕まえられないときは `ch32rv recover` です。引数なしで何が起きているかを診断して直し方を勧め、`--method auto`
  でそれを実行します（WCH-LinkE の電源を切って消す `power-off`、NRST をつないだ OEP プローブの `nrst`）。コードの flash は
  消えます。

詳しくは [CH32RV の README](../../libraries/CH32RV/README.ja.md)「デバッグの端子を使う」。

## UIAPduino Pro Micro CH32V003

- **書き込みのたびに RESET が要る。** 出荷時のブートローダーは、RESET の端子でリセットしたときだけ留まります。入り方と、
  RESET なしで書けるようにする方法は [UIAPduino Pro Micro CH32V003 V1.4 の書き込み](uiapduino-hid-upload.ja.md) にあります。
- **RESET で入った後、リセットするたびにブートローダーに戻る。** RESET の印が石に残るためです。電源を入れ直すと消えます。
- **プローブで書くと、長い書き込みが途中で落ちる。** 板の USB の D- が Low の間に起きます。USB を PC から外して書きます。
