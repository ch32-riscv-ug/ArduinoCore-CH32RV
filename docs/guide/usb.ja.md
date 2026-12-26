# USB の使い方（デバイス・ホスト・PD）

[English](usb.md)

石の USB で、ボードを PC の周辺機器にする、ボードに USB の機器をつなぐ、USB-C の充電器から電圧をもらう、の 3 つができます。
それぞれ別のライブラリです。

| したいこと | ライブラリ | 最初の例 | 例の一覧と準備 |
|---|---|---|---|
| ボードを PC の USB 機器にする（シリアル、キーボード、マウス、MIDI、USB メモリ、ネットワーク、オーディオ、カメラなど） | [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.ja.md) | [SerialUSBEcho](../../libraries/CH32RVUsbDevice/examples/SerialUSBEcho/README.ja.md) | [デバイスの例](../../libraries/CH32RVUsbDevice/examples/README.ja.md) |
| ボードに USB の機器をつなぐ（キーボード、USB シリアル、USB メモリ、MIDI、カードリーダーなど） | [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.ja.md) | [DeviceInfo](../../libraries/CH32RVUsbHost/examples/DeviceInfo/README.ja.md) | [ホストの例](../../libraries/CH32RVUsbHost/examples/README.ja.md) |
| USB-C の充電器に電圧を頼む、電圧を出す | [CH32RVUsbPd](../../libraries/CH32RVUsbPd/README.ja.md) | [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.ja.md) | [PD の例](../../libraries/CH32RVUsbPd/examples/README.ja.md) |

`Serial` は UART の端子のシリアルで、USB ではありません。USB のシリアルは `SerialUSB` です。

USB を持たない V00x / M007 では、GPIO だけで低速の USB 機器（シリアルと HID）になれます。[CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.ja.md) を使います（実験的なライブラリです）。

## 最初のスケッチ

PC につなぐと、USB のシリアルポートが 1 つ現れ、送った文字をそのまま返します。

```cpp
#include <CH32RVUsbDevice.h>

void setup() {
  SerialUSB.begin();
}

void loop() {
  while (SerialUSB.available()) {
    SerialUSB.write(SerialUSB.read());
  }
}
```

- 最初の 1 回は、プローブか石のブートローダーで書き込みます。書き込んだ後は、USB のポートを選んで「書き込み」を押せる系列があります（[書き込み](#書き込み)）。
- ポートが現れないときは、[begin() が失敗したとき](#begin-が失敗したとき)と、つないだコネクターが選んだ口のものかを確かめます。充電だけのケーブルでは現れません。

キーボードなどほかの機能は、使うクラスを宣言するだけで足せます。

```cpp
#include <CH32RVUsbDevice.h>

CH32RVUsbDeviceHidKeyboard keyboard(USBDevice);

void setup() {
  SerialUSB.begin();          // シリアルとキーボードの複合デバイスになる
}

void loop() {
  if (SerialUSB.available()) {
    SerialUSB.read();
    keyboard.write("Hello\n");
  }
}
```

## 対応状況

### 系列ごとの口

「値」は `config.controller` に書くものです。太字が、何も書かないとき（`Auto`）の口です。

| 系列 | 口（値） | D+ / D− | 速さ | ホスト |
|---|---|---|---|---|
| V103 | **`FullSpeed`** | PA12 / PA11 | Full | ○ |
| V203、V208 | **`FullSpeed`** | PB7 / PB6 | Full | ○ |
| 〃 | `Usbd` | PA12 / PA11 | Full | − |
| V203F6P6、G6U6、F8U6 | **`Usbd`** | PA12 / PA11 | Full | − |
| V303 | **`FullSpeed`** | PA12 / PA11 | Full | ○ |
| V305、V307、V317 | **`FullSpeed`** | PA12 / PA11 | Full | ○ |
| 〃 | `HighSpeed` | PB7 / PB6 | High | ○ |
| V205 | **`FullSpeed`** | PA12 / PA11 | Full | ○ |
| 〃 | `HighSpeed` | PB6 / PB7 | High | ○ |
| V407、V467 | **`HighSpeed`** | PA12 / PA11 | High | ○ |
| 〃 | `HighSpeed2` | PB7 / PB6 | High | ○ |
| X033、X035 | **`FullSpeed`** | PC17 / PC16 | Full | X035 の R8T6、C8T6、G8U6、G8R6 だけ ○ |
| X305、X315 | **`HighSpeed`** | PD7 / PD6 | High | ○ |
| X315 | `SuperSpeed` | 専用の端子 | Super | − |
| L103、M103 | **`FullSpeed`** | PA12 / PA11 | Full | ○ |
| M030 | **`FullSpeed`** | PB0 / PB1 | Full | ○ |
| H415 | **`FullSpeed`** | PA12 / PA11 | Full | ○ |
| H416、H417 | **`SuperSpeed`** | 専用の端子 | Super | ○ |
| 〃 | `FullSpeed` | PA12 / PA11 | Full | ○ |
| H415、H416、H417 | `HighSpeed` | PB8 / PB9 | High | ○ |

- Full は 12 Mbps、High は 480 Mbps、Super は 5 Gbps です。High の口は、Full の相手ともつながります。Super の口は、USB 3 の相手だけです。
- **`Auto` は系列ごとに決まった口で、つないだコネクターを見て選ぶものではありません。** 基板のコネクターがほかの口につながっているときは、`config.controller` に書きます。
- V203F8P6 には `Usbd` の口がありません。
- 小さい型番では、端子が出ていない口があります。その型番の端子は [PinCapabilities](../../libraries/CH32RV/examples/02.GPIO/PinCapabilities/README.ja.md) かデータシートで確かめます。
- V002〜V007 と M007 には USB がありません。

```cpp
CH32RVUsbDeviceConfig config;
config.controller = CH32RVUsbController::HighSpeed;
config.product = "My device";
if (!USBDevice.begin(config)) {
  Serial.println(USBDevice.lastErrorName());
}
SerialUSB.begin();
```

### 水晶とクロック

| 口 | 要るもの |
|---|---|
| Full（H41x 以外）、`Usbd` | 水晶は無くても動きます。X035 / X033 以外で通信が不安定なら、[Clock Source](board-menus.ja.md#clock-sourceclocksrc) を `crystal` にします |
| `HighSpeed`（X305 / X315 のデバイス） | 水晶は無くても動きます |
| `HighSpeed`（ほかの系列と、X305 / X315 のホスト） | 水晶が要ります。V305 / V307 / V317 で 8 MHz 以外の水晶のときは、`config.hseHz` に周波数を書きます |
| `SuperSpeed` | 水晶が要ります（H416 / H417 は 25 MHz、X315 は 20 MHz） |
| H41x の全部の口 | 25 MHz の水晶が要ります |

CPU Clock のメニューの項目名に「no USB」とある周波数では、USB は動きません。V208 と V203RB では、USB と Ethernet を同時に使える周波数がありません（[CPU Clock](board-menus.ja.md#cpu-clockclock)）。

### ほかの機能との兼用

- **H41x の `HighSpeed` は、デバッグの端子（PB8 / PB9）と同じです。** `begin()` の後は、次のリセットまでプローブがつながりません。
- **V203 / V208 の `Usbd` は、CAN とメモリを分け合います。** どちらか一方だけを使います。
- 同じ口を、デバイスとホストの両方には使えません。後から始めた方の `begin()` が false で終わります。

### PD のある系列

| 系列 | CC1 / CC2 |
|---|---|
| X035 | PC14 / PC15 |
| L103、M103 | PB6 / PB7 |
| V205 | PA0 / PA1（ロット番号の 5 桁目が 0 の石には PD がありません） |
| X305、X315 | PD4 / PD5 |
| M030 | PA0 / PA1 |
| H415、H416、H417 | PB3 / PB4 |

X033 には CC の端子が無いので、PD は使えません。

### コントローラと速度

1 回に送れる量は、口と速さで決まります。

| 口 | バルク | 等時（オーディオ、カメラ） | エンドポイントの番号 |
|---|---|---|---|
| Full | 64 バイト | 64 バイト / 1 ms | 1〜7 |
| `Usbd` | 64 バイト | 64 バイト / 1 ms（全部で 512 バイトのメモリを分ける） | 1〜7 |
| `HighSpeed` | 512 バイト | 1024 バイト / 125 µs | 1〜7（V305 / V307 / V317 は 1〜15） |
| `SuperSpeed` | 1024 バイト | 48 KB / 125 µs まで | 1〜7 |

- Full のオーディオは、16 ビットで 32 kHz モノラルか 16 kHz ステレオまでです。48 kHz ステレオには `HighSpeed` の口を使います。
- 今の口の大きさは `USBDevice.maxPacketSize()` で読めます。

### begin() が失敗したとき

`begin()` が false なら、`USBDevice.lastErrorName()` が理由を返します。

| 値 | 意味と対処 |
|---|---|
| `Unsupported` | この系列には USB のデバイスが無い |
| `PortUnavailable` | 指定した口がこの型番に無い、または必要な水晶が動いていない |
| `TooManyInstances` | 同じクラスの宣言が上限より多い（[クラスを組み合わせる](#クラスを組み合わせる)） |
| `OutOfEndpoints` | エンドポイントが足りない。クラスを減らす |
| `ReportIdConflict` | HID のクラスの間でレポート ID が重なっている |
| `DescriptorTooLarge` | クラスの記述子が組めない（HID のレポート記述子が正しくない、など） |
| `InvalidArgument` | 設定の値が正しくない（`deviceInterfaceGuid` の形など） |
| `NotStarted`、`NotReady` | `begin()` の前か、PC が認識を終える前に、送ろうとした |

`begin()` が true でも、PC が認識を終えたとは限りません。それは `USBDevice.ready()`、シリアルのポートを PC のソフトが開いたことは `SerialUSB.connected()` で分かります。

## クラスを組み合わせる

使うクラスを `begin()` の前に宣言すると、1 本のケーブルで全部が見えます。例: [CompositeHidCdcMsc](../../libraries/CH32RVUsbDevice/examples/CompositeHidCdcMsc/README.ja.md)、[SerialMulti](../../libraries/CH32RVUsbDevice/examples/SerialMulti/README.ja.md)。

- 同じクラスは、CDC（シリアル）と MIDI が 4 つ、ベンダーとビデオが 2 つ、MSC（ディスク）が 8 つ、ほかは 1 つまでです。ビルド時の設定は要りません。
- キーボードやマウスなどの HID は、いくつ宣言しても 1 つのエンドポイントを分け合います。
- 宣言しなかったクラスは、flash も RAM も使いません。
- バッファの大きさは、各クラスの `configure()` で変えられます。

エンドポイントの使い方は、CDC が 2 つ、HID が全部で 1 つ、MIDI・ベンダー・MSC が 1 つずつです。

## スタックの動かし方

USB の処理は、`loop()` が戻った後、`delay()` の中、`SerialUSB` などの関数の中で進みます。割り込みやタスクの設定は要りません。

- **`loop()` を長く止めないでください。** `delay()` を使わずに待ち続けると、PC への応答も止まります。長い計算の途中では `USBDevice.task()` を呼びます。
- **通知のコールバック（`onRx()`、`onLineState()`、`onOutputReport()` など）は、`deliverEvents()` を呼んだ所で動きます。** `loop()` の中で呼びます。

```cpp
void loop() {
  deliverEvents();
}
```

- PC が答えを待つコールバック（MSC の `onRead()` / `onWrite()`、カードリーダーの `onApdu()` など）だけは、USB の処理の中から呼ばれます。中で長く待つと、その間 USB が止まります。

書き方の全体は [スケッチの組み立て方](sketch-guide.ja.md)、例は [SerialEvents](../../libraries/CH32RVUsbDevice/examples/SerialEvents/README.ja.md) です。

## 書き込み

USB のスケッチが動いていれば、次からは USB のケーブルだけで書ける系列があります。Arduino IDE では、USB のポートを選んで「書き込み」を押すだけです。

| 系列 | USB だけの書き込み |
|---|---|
| X033、X035、X305、X315 | できます。スケッチが石のブートローダーに入り、書き込みます |
| H41x | できます。スケッチが自分の flash を書き換えます |
| ほかの系列 | ボタン（BOOT0）を使って石のブートローダーに入れるか、プローブで書きます |

- この入口（DFU ランタイム）は、USB のデバイスを始めたスケッチに自動で付きます。CDC のポートを 1200 baud で開いて閉じる方法でも入れます。
- **USB を使わないスケッチを書いた後は、USB からは入れません。** ボタンかプローブで書き直します。
- 入口を付けたくないときは `config.dfuRuntime = false`、1200 baud の方は `SerialUSB.setBootTouchEnabled(false)` です。コードも外すには、スケッチの `build_opt.h` に `-DCH32RV_USB_NO_DEFAULT_DFU` と書きます。
- DFU ランタイムの名前（`CH32RV`）は、書き込みツールがこのコアのスケッチを見つける目印です。変えると、IDE の一覧に出なくなります。

手順は [書き込み経路](upload-routes.ja.md#usb-だけで書く) にあります。

## ファームウェア更新（DFU のダウンロード・UF2 のドライブ）

自分の製品のスケッチに、USB で新しい版を受け取って入れ替わる機能を付けられます。受け取る間も今のスケッチは動き続け、
届いたものを確かめてから、再起動のときに入れ替わります。

| 方法 | PC での操作 | 例 |
|---|---|---|
| `CH32RVUsbDeviceDfu` | `dfu-util -a Firmware -D sketch.ino.bin` | [FirmwareDFU](../../libraries/CH32RVUsbDevice/examples/FirmwareDFU/README.ja.md) |
| `CH32RVUsbDeviceMscFirmwareDisk` | 現れたドライブに `.uf2` か `.bin` をコピーする | [FirmwareMSC](../../libraries/CH32RVUsbDevice/examples/FirmwareMSC/README.ja.md) |
| [Update](../../libraries/Update/README.ja.md) ライブラリ | スケッチが好きな方法（シリアル、ネットワークなど）で運ぶ | [SerialUpdate](../../libraries/Update/examples/SerialUpdate/README.ja.md) |

- **スケッチの大きさは flash の半分までにします。** 新しい版は、今のスケッチの後ろの空きに置くためです。受け取れる大きさは `Update.capacity()` で分かります。`CH32RV_FLASH_STORE` で取った [保存の領域](storage.ja.md) は、更新で消えません。
- **確かめること:** 途中で欠けていないこと、このコアのスケッチの形をしていること。UF2 では系列も確かめます。
- **確かめないこと:** 型番が合っているか、誰が作ったか（署名はありません）。別の石向けのファイルを入れると、起動しなくなります。配るファイルの名前に型番を入れてください。
- **入れ替えの間（64 KB で約 1 秒）に電源が切れると、スケッチは壊れます。** そのときは、プローブか石のブートローダーで書き直します。V20x、V30x、V4x7、H41x では、[Remote Update](board-menus.ja.md#remote-updateupdate) を On にすると、途中で切れても続きから入れ替わり、前のスケッチに戻すこともできます。
- 進み具合や失敗は `onProgress()`、`onComplete()`、`onError()` で分かります。再起動の時機を自分で決めるには `restartWhenComplete(false)` です。

### DFU の使い方

```sh
dfu-util -d 1209:0001 -a Firmware -D sketch.ino.bin
```

`-a Firmware` は、書き込みの入口（DFU ランタイム）と区別するためのものです。`config.dfuRuntime = false` のスケッチでは要りません。

### UF2 のドライブの使い方

```sh
python3 uf2conv.py -c -b 0x08000000 -f 0x699B62EC sketch.ino.bin -o sketch.uf2
```

`uf2conv.py` は [microsoft/uf2](https://github.com/microsoft/uf2) のものです。`-f` には、下の表の系列の値を書きます（スケッチの `uf2FamilyId()` でも読めます）。

- `.bin` もそのままコピーできます。ほかのファイルは無視します。
- `storage` に渡す RAM は 8 KB が目安で、最小は 4 KB です。flash の大きい系列で小さくすると、受け取れるファイルも小さくなります。

| 系列 | UF2 の family ID |
|---|---|
| V203、V208、V205、V303、V305、V307、V317 | `0x699B62EC` |
| V407、V467 | `0x7B8C32A7` |
| V103 | `0x5C1A4E6B` |
| L103、M103 | `0x2E97D0C3` |
| X033、X035 | `0x8F3B26A1` |
| X305、X315 | `0x46D8E15F` |
| M030 | `0xB2709C34` |
| H415、H416、H417 | `0xD5E3A87A` |

V203 から V317 までは同じ値なので、その中での取り違えは防げません。

## WebUSB と Windows

ベンダー（バルク）のクラスを使うデバイスは、Windows でドライバーを入れずに WinUSB で開けます。自分のアプリから見つけるための設定です。

| 設定 | 中身 |
|---|---|
| `config.deviceInterfaceGuid` | Windows のアプリがデバイスを探す GUID。製品ごとに自分の値（`{8-4-4-4-12}` の形）にする |
| `config.webusbEnabled`、`config.webusbUrl` | Chrome などのブラウザーから開けるようにする。つないだときに案内するページの URL |
| `config.vid`、`config.pid` | 配る製品では、自分の USB の ID にする |

例: [USBVendor](../../libraries/CH32RVUsbDevice/examples/USBVendor/README.ja.md)

## サスペンドと PC を起こすこと

PC がスリープすると、`onBusEvent()` に `Suspended` が来ます。戻ると `Resumed` です。今の状態は `USBDevice.suspended()` です。

デバイスから PC を起こすには:

1. `config.remoteWakeupSupported = true` にして `begin()` する。
2. PC が許可していれば（`remoteWakeupEnabled()`）、サスペンド中に `USBDevice.remoteWakeup()` を呼ぶ。

## ホスト（CH32RVUsbHost）

ボードに USB の機器をつなぎます。

```cpp
#include <CH32RVUsbHost.h>

CH32RVUsbHost usb;
CH32RVUsbHostCdcSerial port(usb);       // USB シリアルを Stream として使う

void setup() {
  Serial.begin(115200);
  usb.onKeyboard([](const CH32RVUsbHostKeyboardEvent &e) {
    if (e.pressed && e.ascii) Serial.print((char)e.ascii);
  });
  port.begin(115200);
  if (!usb.begin()) {
    Serial.println(usb.lastErrorName());
  }
}

void loop() {
  deliverEvents();                      // onKeyboard() はここで動く
  while (port.available()) Serial.write(port.read());
}
```

- **機器の電源（VBUS の 5 V）は、基板から出します。** 石に入り切りの機能はありません。USB-C のコネクターでは、ホスト側の抵抗（CC の Rp）も要ります。
- 使える口は [系列ごとの口](#系列ごとの口) の表で「ホスト」が ○ のものです。既定でない口は `CH32RVUsbHostConfig` の `port` で選びます。
- ハブは 1 段まで使えます。V305 / V307 / V317 の `HighSpeed` では、High のハブの先の遅い機器（キーボードなど）は使えません。
- X035 の F8U6、F7P6、D8U6 と X033、V203 の F6P6、G6U6、F8U6 にはホストの機能が無く、`begin()` が `Unsupported` になります。

使える機器の一覧と制約は [CH32RVUsbHost の README](../../libraries/CH32RVUsbHost/README.ja.md) にあります。

## PD（CH32RVUsbPd）

USB-C の PD 充電器から、固定の電圧や PPS の電圧をもらいます（シンク、`USBPD`）。ボードを PD の電源にすることもできます（ソース、`USBPDSource`）。

```cpp
#include <CH32RVUsbPd.h>

void setup() {
  if (!USBPD.begin()) {
    return;
  }
  const uint32_t start = millis();
  while (!USBPD.ready()) {
    if (millis() - start >= 5000) {
      return;                       // 充電器がつながっていない、または PD に対応していない
    }
  }
  USBPD.request(9000);               // 9 V を頼む。実際のスケッチでは戻り値も確かめる
}

void loop() { }                     // 契約はコアが保つ
```

**この要求で、VBUS そのものの電圧が上がります。** 5 V までの基板では、部品が壊れます。使う前に、VBUS と 5V の端子につながる部品が耐えるかを回路図で確かめてください。Seeed Studio XIAO CH32X035 は耐えない基板で、そのボードを選ぶとビルドのエラーになります。

- PD と USB のデバイスは、同じ USB-C のコネクターで同時に使えます。
- ソースにするボードでは、CC の Rd（5.1 kΩ）を外します。シンクとソースは同時には動きません。
- 例: [ListProfiles](../../libraries/CH32RVUsbPd/examples/ListProfiles/README.ja.md)（充電器が出せる電圧の一覧）、[CycleVoltages](../../libraries/CH32RVUsbPd/examples/CycleVoltages/README.ja.md)（ボタンで切り替える）、[PowerSource](../../libraries/CH32RVUsbPd/examples/PowerSource/README.ja.md)（電源になる）

## 大きさの目安

X035 で、空のスケッチに足される量です。書き込みの入口（DFU ランタイム）を含みます。

| 使うもの | flash | RAM |
|---|---|---|
| `SerialUSB` | 13.5 KB | 2.6 KB |
| キーボード 1 つ | 16.9 KB | 2.2 KB |
| ベンダー（バルク） | 12.8 KB | 2.6 KB |
| MSC と 8 KB の RAM ディスク | 14.3 KB | 10.6 KB（ディスクを含む） |
| カードリーダー（CCID） | 13.1 KB | 2.6 KB |
| ネットワーク（NCM、生のフレーム） | 14.0 KB | 6.2 KB |
| オーディオ（16 kHz モノラルのマイク） | 18.9 KB | 3.1 KB |
| カメラ（生成した絵） | 14.4 KB | 2.1 KB |

- 2 つ目からのクラスは、共通の部分（約 10 KB）を分け合うので、ずっと小さく済みます。
- 型番を選ばない V203（flash 32 KB）では残りが少なくなります。[Part Number](board-menus.ja.md#part-numberpart) で型番を選ぶと、その石の大きさまで使えます。

## 速く送る

`write()` は 1 バイトずつバッファに入れるので、High と Super では速さが出ません。

- **`writeDirect()`** は、スケッチのバッファをそのまま送ります。`onDirectTxComplete()` が来るまで、バッファの中身を変えないでください。バッファを 2 つ用意して交互に出すと、途切れません。
- **Super では、まとめて長く送るほど速くなります。** H417 のバルク IN は、1 回 16 KB で約 160 MB/s、192 KB 以上で約 400 MB/s です。
- **H416 / H417 では、速く送るバッファに `CH32RV_DMA_MEM` を付けるか、`malloc()` で取ります。** ほかの場所のバッファは、いったん別の場所に写してから送ります。
- **等時の転送（オーディオ、カメラ）は、線の上で壊れても送り直しません。** 欠けると困るデータはバルクで送ります。

## 困ったとき

| 症状 | 見る所 |
|---|---|
| PC が何も認識しない | `begin()` の戻り値、つないだコネクターの口、CPU Clock の項目、充電だけのケーブルでないか |
| 認識したり消えたりする、エラーになる | Clock Source を `crystal` にする。水晶の無い基板では CPU Clock を既定に戻す |
| Linux でポートやデバイスが開けない | [Linux の権限](getting-started.ja.md#linux-の権限) |
| `loop()` の途中で PC から切れる | 長い処理の中で `delay()` か `USBDevice.task()` を呼ぶ |
| USB から書けなくなった | USB を使わないスケッチを書いた後や、読み出し保護をかけた石では、USB から入れない。[書き込み経路](upload-routes.ja.md) |

ほかの問題は [困ったとき](troubleshooting.ja.md) にあります。
