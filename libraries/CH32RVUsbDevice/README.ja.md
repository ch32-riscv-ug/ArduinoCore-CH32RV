# CH32RVUsbDevice — チップの USB をデバイスとして使う

[English](README.md)

CDC シリアル、HID（キーボード・マウス・ゲームパッド・メディアキー・システム制御・ベンダー・カスタム）、MIDI、
ベンダー（バルク。WebUSB と MS OS 2.0 ディスクリプタ付き）、MSC（RAM ディスク・SD カード）、スマートカードリーダー（CCID）、
USB ネットワーク（CDC-NCM）、オーディオ（UAC1 / UAC2）、カメラ（UVC）、DFU ランタイム（書き込みの入口）を、宣言するだけで組み合わせられる USB デバイスのライブラリです。
API は [EspUsbDevice](https://github.com/tanakamasayuki/EspUsbDevice) と名前・操作をそろえています。
移植時には下記の API 差分と、CH32 の pin・RAM・endpoint・帯域の制約を確認します。
v3（TinyUSB を使わない版）との合わせ方と、残した違いの理由は [EspUsbDevice v3 との API の合わせ方](../../docs/dev/usb-espusbdevice-v3.ja.md) にあります。
土台はこのライブラリ自身のデバイススタックで、TinyUSB は使いません（[ADR-0012](../../docs/adr/0012-usb-stack.ja.md)）。
使い方の全体は [USB の使い方（デバイス・ホスト・PD）](../../docs/guide/usb.ja.md) にあります。

```cpp
#include <CH32RVUsbDevice.h>

CH32RVUsbDevice device;
CH32RVUsbDeviceHidKeyboard keyboard(device);

void setup() {
  keyboard.setLayout(CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP);
  CH32RVUsbDeviceConfig config;
  config.product = "My keyboard";
  if (!device.begin(config)) {
    // device.lastErrorName() が理由
  }
}
void loop() {
  keyboard.write("Hello @\n");
  delay(3000);
}
```

`USBDevice` と `SerialUSB` は `Serial` と同じく定義済みなので、`SerialUSB.begin()` だけでも使えます。

製品名（`config.product`）を付けないときは、ボードメニューで選んだ型番（Part Number が ANY なら系列名、例 `CH32X035F8U6`、
`CH32H417`）になります。IDE のポートの一覧（`CH32X035F8U6 <USB serial> (COM6)`）や Linux の `/dev/serial/by-id/` に、その名前で
出ます。

配線・ビルド・UART と USB CDC の区別・エラー対処は[サンプル共通ガイド](examples/README.ja.md)へ、
最小の動作確認は [SerialUSBEcho](examples/SerialUSBEcho/README.ja.md) へ進んでください。

## EspUsbDevice からの置き換え

| EspUsbDevice | CH32RVUsbDevice |
|---|---|
| `#include "EspUsbDevice.h"` | `#include <CH32RVUsbDevice.h>` |
| `EspUsbDevice`、`EspUsbDeviceHidKeyboard` など | `CH32RVUsbDevice`、`CH32RVUsbDeviceHidKeyboard` など |
| `ESP_USB_HID_KEY_A`、`ESP_USB_DEVICE_MOD_LEFT_SHIFT` など | `CH32RV_USB_HID_KEY_A`、`CH32RV_USB_DEVICE_MOD_LEFT_SHIFT` など |
| `ESP_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP`（列挙値） | `CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP`（表のオブジェクト。書き方は同じ） |
| `EspUsbDeviceConfig::controller` | `CH32RVUsbDeviceConfig::controller`（`CH32RVUsbController`） |
| `lastError()` が `esp_err_t` | `lastError()` が `CH32RVUsbDeviceError`。`lastErrorName()` は同じ |

### 違い
- **コールバックは `CH32RVCallback` です**（EspUsbDevice は `std::function`）。関数ポインタと、取り込みが
  ポインタ 2 つ分まで（`[this]`、ポインタと小さな値）のラムダを渡せます。ヒープは使いません。もっと大きい取り込みは
  コンパイルエラーになります。
- **キーボードレイアウトは、使ったものだけがリンクされます。** 全部（19種）を持つと約 17 KB になるため、
  レイアウトごとに別のオブジェクトにしています。
- **CDC は `Stream` です。** `print()` などの Arduino の関数がそのまま使え、ホストが開いている間は書き込みが
  全部終わるまで待ちます。ただし、進まないまま `setTxTimeoutMs()`（既定 250 ms）が過ぎたら、残りを捨てます
  （EspUsbDevice も同じです。ただし向こうは、ホストが開いていなくても送ります）。1200bps タッチでブートローダーに入れます。
- **スタックは `loop()` と `delay()` から動きます**（RTOS のタスクではありません）。`device.task()` で明示的にも
  動かせます。
- **通知の callback は `deliverEvents()` から呼ばれます**（`onRx()`、`onLineState()`、`onBusEvent()`、`onFrame()`
  など）。スケッチが `loop()` で呼び、`delay()` の中では呼ばれません。それまでデータはクラスの buffer かホスト側で
  待ちます。ホストが答えを待つ provider（MSC の `onRead()` / `onWrite()`、`onApdu()`、`onControlRequest()`、
  `onFillPayload()`）はスタックの中から呼ばれます。
- **同じクラスの数には上限があります**（CDC・MIDI は4、ベンダーとビデオは2、MSC は論理ユニットとして 8、HID はインタフェースが 4、ほかは1）。上限の中なら
  宣言するだけで使えます。CDC とベンダーのバッファは `configure(CH32RVUsbBulkStreamConfig)` で決めます
  （EspUsbDevice v3 と同じ項目名）。既定はクラスの中の配列で、スケッチの配列を渡せばそれを使います。ヒープからは取りません。
  受信の輪は、ホストが選んだ速さの 1 パケット（64 / 512 / 1024 バイト）以上にします。クラスの中の配列はそこまで広げ、
  1 パケットより小さいスケッチの配列は、その速さでは何も受けられません。
  CCID（`CH32RVUsbCcidConfig`）とビデオ（`CH32RVUsbVideoConfig`）も `configure()` で設定します。クラスの総数や記述子の大きさには、ビルド時の上限がありません。
- **ディスクは MSC クラスが読みに行くオブジェクト**です（`setStorage()`。`attach()` がこれを呼びます）。
  EspUsbDevice のように `onRead()` にラムダを結び付ける形ではありません。
- **USB ネットワークの IP 層**（`ipConfig()`、`dhcpServer()`、`dhcpClient()`、`dhcpAdvertiseGateway()`、`dhcpDns()`、
  `defaultRoute()`、`beginNetwork()`、`networkUp()`、`localIP()`）は、Network ライブラリが持っています。使うスケッチは
  `#include <Network.h>` も書きます。Network ライブラリは Ethernet の MAC を持つ系列（V208、V307 / V317、V407 / V467、
  H41x）向けで、X035 では使えません。`beginNetwork()` を呼ばなければ、生の Ethernet フレームを扱うだけです。
  USB controller ごとの対応は [USB の対応表](../../docs/guide/usb.ja.md#対応状況) にあります。
- **ファームウェア更新**: `CH32RVUsbDeviceDfu`（DFU のダウンロード）と `CH32RVUsbDeviceMscFirmwareDisk`（UF2 / `.bin` のドライブ）。
  イメージはスケッチの後ろの flash に置いて確かめ、再起動のときに先頭へコピーします（
  [USB の使い方（デバイス・ホスト・PD）](../../docs/guide/usb.ja.md#ファームウェア更新dfu-のダウンロードuf2-のドライブ)）。
- **CDC とベンダーの直接転送（`writeDirect()`。共通の土台 `CH32RVUsbDeviceBulkStream` のもの）は全系列で使えます。** 呼び出し側のバッファから、そのまま 1 回の転送で
  送ります（`onDirectTxComplete()` で返るまで、バッファは触らず残してください。送り終えても、リセットや `end()` で
  止まっても、必ず 1 回返ります）。ビルド時の設定は要らず、整列の決まりもありません。USBSS は、主 SRAM にある
  4 バイト境界のバッファなら DMA で直接読み、それ以外は小さなバッファに写して送るので半分ほどの速さになります。CH32H41x では、静的な
  バッファに `CH32RV_DMA_MEM` を付けると V5F の DTCM を避けられます。受信も借りられ（`rxMode` を Borrowed にして `readDirect()`）、どちらも取り消せます
（`cancelDirectTx()` / `cancelDirectRx()`）。`onRxData()` は実行時に選べ、受信は `configure()` で渡した受信バッファに入ります。`setInterfaceProtocol()` で subclass / protocol を、
  HID ベンダーの `setUsage()` で usage page / usage を変えられます（どちらもこのライブラリだけのもの）。
- **既定の文字列と ID は実行時に変えます**（`CH32RVUsbDeviceConfig` の VID/PID・メーカー名・製品名、`setName()`
  のインターフェース名、MSC の `vendorID()` など、FAT の `format()` のボリュームラベル）。`build_opt.h` の define では変えません。
- **DFU ランタイムが既定で付きます。** `config.dfuRuntime = false` で外せます。
  移行先と更新方式は系列に依存します。工場 ISP、自己書き換えによる DFU mode、通常 reset の違いは
  [USB の書き込み手順](../../docs/guide/usb.ja.md#書き込み) を参照してください。
- **記述子を取り出す API は同じ名前です**（`deviceDescriptor()`、`configurationDescriptor()`、`stringDescriptor()`、
  `bosDescriptor()`、`microsoftOs20Descriptor()`、`hidReportDescriptor()` など）。このライブラリは記述子を常駐させず、
  呼ばれたときに 1 つの共有のヒープのバッファへ組み立てます。configuration・BOS・MS OS 2.0・HID report 等のポインタは、別の種類も含め、次に記述子を組み立てる API を呼ぶまで有効です。文字列のポインタは次の
  `stringDescriptor()` の呼び出しまで有効です。`onAnyControlRequest()` も同じ動きです（ベンダー要求は SETUP で、すべての制御転送は ACK で知らせる）。
- **このライブラリだけのもの**: `CH32RVUsbDeviceDfuRuntime`（ISP への入口）、`SerialUSB` / `USBDevice` の定義済み
  オブジェクト、`enterBootloader()`、`onBusEvent()`（リセット・構成・構成の解除・サスペンド・レジューム）、
  `configurationDescriptorFor(CH32RVUsbSpeed)`。

## クラス

| クラス | 内容 |
|---|---|
| `CH32RVUsbDevice` | デバイス本体。`begin(config)`、`end()`、`started()` / `ready()`、`remoteWakeupEnabled()` / `remoteWakeup()`（`config.remoteWakeupSupported` で宣言）、`task()`、`sendHidReport()`、`lastErrorName()`、`enterBootloader()`、`requestBootloader()`（USB の callback の中から。答えが出てから入る）、`maxCdcPorts()`、`functionCount()` / `function(i)`、`droppedBusEvents()` / `droppedControlRequests()`（`deliverEvents()` までに入りきらなかった通知の数） |
| `CH32RVUsbDeviceCdcSerial` | 仮想 COM ポート（`Stream`）。`connected()`、`lineCoding()`、`lineState()`、`onLineCoding()`、`onLineState()`、`onRx()`、1200bps タッチ（`setBootTouchEnabled(false)` で切る。`bootTouchEnabled()`）、`setDebugOutput(true)`（ログの出力に。arduino-esp32 と同じ）。`configure()`、`onRxData()`、`onTxComplete()`、`writeDirect()` / `readDirect()` などは Vendor と共通（`CH32RVUsbDeviceBulkStream`） |
| `CH32RVUsbDeviceHidKeyboard` | キーボード。`write()`、`tapKey()`、`tapUsage()`、`pressUsage()`、`releaseAll()`、`setLayout()`、`ledState()`、`enableNkro()` |
| `CH32RVUsbDeviceHidMouse` | マウス。`move()`、`wheel()`、`click()`、`press()` / `release()` |
| `CH32RVUsbDeviceHidGamepad` | ゲームパッド（6 軸、ハット、32 ボタン）。`send()`、`sendReport()` |
| `CH32RVUsbDeviceHidConsumerControl` | メディアキー。`click(CH32RV_USB_DEVICE_CONSUMER_CONTROL_VOLUME_UP)` など |
| `CH32RVUsbDeviceHidSystemControl` | 電源オフ・スタンバイ・ホストの起床 |
| `CH32RVUsbDeviceHidVendor` | ベンダー定義の HID（ドライバ不要のデータ通信）。`sendInput()`、`onOutputReport()`、`onFeatureReport()`、`setFeatureReport()`、`setUsage()`、`droppedReports()`（受け取る前に次が来て捨てた報告の数）。レポートは FS だけの系列で 63 バイト、HS / SS の系列で 511 / 1023 バイトまで |
| `CH32RVUsbDeviceHidCustom` | 自分のレポートディスクリプタの HID |
| `CH32RVUsbDeviceMidi` | USB MIDI（最大 16 ケーブル）。`noteOn(channel, note, velocity, cable)`、`readPacket()`、`configure(CH32RVUsbMidiConfig)`（キューの大きさ、受け方、送り方）、`onPacket()` |
| `CH32RVUsbDeviceVendor` | ベンダー定義のバルク転送（`Print`）。`read()`、`peek()`（このコアの独自）、`write()`、`flush()`、`configure()`、`waitWritable()`、`onRx()`、`onControlRequest()`、`sendControlResponse()`、`writeDirect()`、`onDirectTxComplete()`、`readDirect()`、`onDirectRxComplete()`、`cancelDirectTx()`、`cancelDirectRx()`、`onTxComplete()`、`onRxData()`、`setInterfaceProtocol()` / `interfaceSubclass()` / `interfaceProtocol()`。WebUSB と Windows の WinUSB はこのクラスがあると有効 |
| `CH32RVUsbDeviceMsc` | USB メモリ。`begin(blocks, size)`、`onRead()` / `onWrite()`、`mediaPresent(bool)`（稼働中に挿すとホストに媒体の交換を知らせる。引数なしで今の状態）、`isWritable()`、`vendorID()` など。1 つのオブジェクトが 1 つの論理ユニット（arduino-esp32 の USBMSC と同じ）で、2 つ宣言すると 1 つのインタフェースの LUN 0 と 1 になる（`lun()`。8 まで）。失敗を返す `onRead()` / `onWrite()` の中で `setSense(key, asc, ascq)` を呼ぶと、ホストが読む sense をそれにする（既定は 03/11/00、03/0C/00） |
| `CH32RVUsbDeviceMscRamDisk` / `CH32RVUsbDeviceMscFatRamDisk` | RAM 上のブロック / FAT12 のボリューム。`attach(msc)`、`addTextFile()`、`readFile()`、`onEject()` |
| `CH32RVUsbDeviceMscStorage` | MSC が読みに行くディスクの型。自分のディスクはこれを継いで `read()` / `write()`（と `startStop()`、`deliverEvents()` で通知を出す `deliver()`）を書き、`msc.setStorage(&disk)` で渡す |
| `CH32RVUsbDeviceMscBlockStorage` | FS ライブラリの `fs::BlockDevice`（RAM・SD・eMMC）を MSC の中身にする（`#include <CH32RVUsbDeviceMscBlock.h>`）。`attach(msc)`、`onEject()`。ボリュームは PC とスケッチの片方だけが持つ |
| `CH32RVUsbDeviceCcid` | スマートカードリーダー。`insertCard(atr)`、`removeCard()`、`onApdu()`、`onEscape()`、`onPower()`。メッセージの大きさ（`messageBytes`）の既定 0 は自動で、271 バイトか、選んだ controller の Bulk-OUT のパケット（USBHS 512、USBSS 1024）の大きい方 |
| `CH32RVUsbDeviceMscFirmwareDisk` | ファームウェアを入れるドライブ（EspUsbDeviceMscFirmwareDisk）。`.uf2` は順不同、`.bin` は順に。`begin()`、`attach(msc)`、`uf2FamilyId()`、`addTextFile()`、`onProgress()` / `onComplete()` / `onError()` / `onEject()`、`restartWhenComplete()` |
| `CH32RVUsbDeviceMscSdCard` | SPI の SD カードを MSC の中身にする。`begin(cs, SPI)`、`attach(msc)`（`#include <CH32RVUsbDeviceMscSdCard.h>`） |
| `CH32RVUsbDeviceNet` | USB ネットワーク（CDC-NCM）。`onFrame()`、`sendFrame()`、`macAddress()`、`linkUp()`、`configure()`（NTB の大きさとバッファの数）、`stats()`、受信の流量制御の `receiveGate()` / `resumeReceive()`。IP 層は上記で、`networkInterface()` がその Network の `NetworkUsbNcm`（`beginNetwork()` などの前は nullptr） |
| `CH32RVUsbAudioFunction` | オーディオ（UAC1 / UAC2）。`addPlaybackStream()` / `addCaptureStream()`、`addFormat()`（同じ形でレート違いを 8 つまで）、`read()` / `write()`、ミュート・音量、`pollEvent()`。再生のリングがあふれたときの扱いは `playbackOverflowPolicy`（既定は古い方を捨てる）。録音側の `availableForWrite()` はこのライブラリの追加 |
| `CH32RVUsbDeviceVideo` | カメラ（UVC）。`setFormat()`、`setFrameSize()`、`sendFrame()`、`onCommit()`。`onFillPayload()` / `sendGeneratedFrame()`（フレームを持たずに作る）はこのライブラリの追加 |
| `CH32RVUsbDeviceDfu` | DFU のダウンロード（EspUsbDeviceDfu の Download mode）。動いたまま `dfu-util -a Firmware -D` を受け、確かめて再起動で入れ替える。エンドポイントを使わない。`configure()`、`onProgress()` / `onComplete()` / `onError()`、`restartWhenComplete()`、`downloading()`、`state()` / `status()`（host が読む bState / bStatus） |
| `CH32RVUsbDeviceDfuRuntime` | DFU_DETACH による更新への入口。移行先は系列依存。**既定で付きます**（`config.dfuRuntime = false` で外す）。明示宣言は `onDetach()` で移行を判定するとき等に使用。インターフェース名 "CH32RV" は ch32rv の discovery の目印。`inDfuMode()` は DFU_DETACH の後の DFU mode の間 true |

HID のクラスは、いくつ宣言しても1つの HID インターフェースにまとまります（EspUsbDevice と同じ）。1つだけなら
そのまま（キーボードとマウスは BIOS でも使えるブートデバイス）、2つ以上ならレポート ID で区別します。
そこでの `CH32RVUsbDeviceHidCustom` は、記述子が宣言するレポート ID をそのまま使います（ほかのクラスと同じ ID なら
`begin()` が `ReportIdConflict` で失敗）。ID の無い記述子には空いている ID が付き、`sendReport()` は `reportId` が 0 のときその ID で送ります。
`begin()` の前に `enableOwnInterface()`（EspUsbDevice と同じ名前）を呼んだクラスは、自分だけの HID インターフェースに
なります。レポート記述子はそのまま（レポート ID なし）で、エンドポイントも別です（キーボードやマウスなら、まとめた
インターフェースの横のブートデバイス）。HID のインターフェースは 4 つまでです。自分のインターフェースは、それより前に
宣言した機能の後ろに付きます。`sendHidReport(instance, ...)` と `hidReportDescriptor(instance)` の instance は、
デバイスの中の HID インターフェースの順番です。
HID の割り込みのエンドポイントの間隔は、どの速さでも既定 1 ms です（EspUsbDevice と同じ。FS は bInterval 1、HS と SS は 4）。
HS と SS では、`begin()` の前に `setHighSpeedInterval(b)`（EspUsbDevice と同じ名前）を呼ぶと、2^(b-1) × 125 µs（b は 1〜16、
0 で既定）になります。まとめたインターフェースでは、各クラスの値（指定の無いクラスは既定）の最小を使います。HS の 1 つの
ルートポートに HID の機器をいくつもつなぐとホストの周期の帯域が足りなくなることがあり、間隔を長くすると予約が減ります。

### ヘッダーと関数に出る型

`<CH32RVUsbDevice.h>` がすべてのクラスのヘッダー（`CH32RVUsbDeviceCdcSerial.h`、`CH32RVUsbDeviceHid.h`、
`CH32RVUsbDeviceMidi.h`、`CH32RVUsbDeviceVendor.h`、`CH32RVUsbDeviceBulkStream.h`、`CH32RVUsbDeviceMsc.h`、
`CH32RVUsbDeviceCcid.h`、`CH32RVUsbDeviceNet.h`、`CH32RVUsbDeviceVideo.h`、`CH32RVUsbDeviceAudio.h`、
`CH32RVUsbDeviceDfu.h`、`CH32RVUsbDeviceDfuRuntime.h`）を読み込みます。読み込むのはこれ 1 つです。関数が受け取り、
返す型も公開です。

| 型 | 出る所 |
|---|---|
| `CH32RVUsbBusEvent` | `onBusEvent()`: `Reset`、`Configured`、`Unconfigured`、`Suspended`、`Resumed` |
| `CH32RVUsbDeviceControlRequestInfo` | `onAnyControlRequest()`（EspUsbDeviceControlRequestInfo） |
| `CH32RVUsbDeviceHidClass` | HID のクラスの基底（`enableOwnInterface()`、`setHighSpeedInterval()`） |
| `CH32RVUsbDeviceVendorControlRequest` | Vendor の `onControlRequest()` と `sendControlResponse()`。IN の要求には送るデータを、OUT の要求には受け取る配列（`wLength` 以上）を渡す。OUT のデータは DATA と ACK の段で読める |
| `CH32RVUsbNetConfig`、`CH32RVUsbNetStats` | Net の `configure()` / `configuration()`、`stats()` |
| `CH32RVUsbDfuConfig`、`CH32RVUsbDfuStatus` | Dfu の `configure()` / `configuration()`、`status()` と `onError()`（DFU の bStatus の値） |
| `CH32RVUsbDeviceVideoFormat`、`CH32RVUsbVideoTransport`、`CH32RVUsbDeviceVideoCommit` | Video の `setFormat()` / `format()`（`Mjpeg`、`Yuy2`）、設定の `transport`（`Isochronous`、`Bulk`）、`onCommit()` / `commit()` |
| `CH32RVUsbAudioConfig`、`CH32RVUsbAudioOverflowPolicy` | Audio の `configure()` / `configuration()`、`playbackOverflowPolicy`（`DropOldest`、`DropNewest`） |
| `CH32RVUsbAudioPlaybackStream`、`CH32RVUsbAudioCaptureStream` | `addPlaybackStream()` / `addCaptureStream()` が返すもの |
| `CH32RVUsbAudioFormat`、`CH32RVUsbAudioProtocol`、`CH32RVUsbAudioDirection` | `addFormat()` / `currentFormat()`、`protocol()`（`Uac1`、`Uac2`）、向きごとのエンティティの ID |
| `CH32RVUsbAudioEvent`、`CH32RVUsbAudioEventType`、`CH32RVUsbAudioEventTarget` | `pollEvent()`: サンプルレート・ミュート・音量・ストリームの状態の変化と、どのストリームか |
| `CH32RVUsbAudioStreamStats`、`CH32RVUsbAudioVolumeRange` | ストリームの `stats()`、`getVolumeRange()`（1/256 dB） |

### 1 つの出来事を複数で受ける: `add*Listener()`

スケッチの `on*()` の枠を取らずに出来事を受けたいライブラリ向けに、CH32RVUsbHost と同じリスナーがあります（このライブラリの追加。EspUsbDevice には無い）。

```cpp
CH32RVUsbDeviceListenerId id = SerialUSB.addLineStateListener([this](const CH32RVUsbDeviceCdcLineState &s) { take(s); });
// ...
USBDevice.removeListener(id);
```

| 関数 | 出来事 |
|---|---|
| `CH32RVUsbDevice::addBusEventListener()` / `addControlRequestListener()` | `onBusEvent()` / `onAnyControlRequest()` の出来事 |
| `CH32RVUsbDeviceCdcSerial::addLineStateListener()` / `addLineCodingListener()` | そのポートの `onLineState()` / `onLineCoding()` の出来事 |
| `CH32RVUsbDeviceHidKeyboard::addOutputReportListener()` / `addProtocolListener()` | `onOutputReport()` / `onProtocol()` の出来事 |
| `CH32RVUsbDeviceHidVendor::addOutputReportListener()` / `addFeatureReportListener()` | `onOutputReport()` / `onFeatureReport()` の出来事 |
| `CH32RVUsbDeviceMidi::addPacketListener()` | `onPacket()` の出来事 |
| `CH32RVUsbDevice::removeListener(id)` | どのオブジェクトのものでも 1 つ外す（使っていない id なら false） |

- 各リスナーは、`on*()` のコールバックの後に、足した順で全部の出来事を、`on*()` と同じく `deliverEvents()` から受けます。出来事はその呼び出しの間だけ有効です。1 種類の出来事に、そのクラスの全オブジェクトを合わせて `CH32RV_USB_DEVICE_MAX_LISTENERS_PER_EVENT`（4）まで。満杯か空のコールバックなら 0 を返します。`on*()` はそのまま使え、後から登録し直しても効きます。
- MIDI のリスナーは `CH32RVUsbMidiRxMode::Callback` の `onPacket()` として数え、ベンダー HID のリスナーは `on*()` と同じくレポートを `deliverEvents()` まで持たせます。
- 費用: 足さないスケッチでは 0〜4 バイトです（配る処理には手を入れていない）。ある出来事に最初の 1 つを足すとその表が入り、X035 で flash 約 460 バイト・RAM 約 170 バイト。別の出来事の表と `removeListener()` を足すと、さらに約 480 バイト・160 バイト。

## 自前のクラスを書く

用意したクラスに無いインターフェースは、`CH32RVUsbDeviceFunction` を継いだクラスで足せます（EspUsbDevice v3 は
記述子だけで、転送は内部の API です。ここでは転送と制御要求まで書けます）。用意したクラスも同じ形で書いてあります。

```cpp
#include <CH32RVUsbDevice.h>
#include <string.h>

static bool beacon_descriptor(const CH32RVUsbDeviceFunction &self, CH32RVUsbDescriptorWriter &w, uint8_t itf,
                              uint8_t *ep, uint8_t str, CH32RVUsbSpeed speed);
// descriptor, interfaces, how many of the class a device takes, config field naming it, WinUSB
static const CH32RVUsbFunctionType beacon_type = {beacon_descriptor, 1, 1, nullptr, 0};

class Beacon : public CH32RVUsbDeviceFunction {
public:
    Beacon() : CH32RVUsbDeviceFunction(USBDevice, beacon_type, "Beacon") {}
    uint8_t ep = 0;                       // set by the descriptor writer

    bool send(const char *text)
    {
        const uint8_t in = (uint8_t)(0x80 | ep);
        if (!_open || device().transferBusy(in)) {
            return false;
        }
        const size_t n = strlen(text) < sizeof _buf ? strlen(text) : sizeof _buf;
        memcpy(_buf, text, n);
        return device().transfer(in, _buf, (uint16_t)n);   // _buf stays ours until usbTransferred()
    }

protected:
    void usbReset() override { _open = false; }
    void usbConfigured(CH32RVUsbSpeed) override { _open = true; }

private:
    bool _open = false;
    char _buf[64];
};

static bool beacon_descriptor(const CH32RVUsbDeviceFunction &self, CH32RVUsbDescriptorWriter &w, uint8_t itf,
                              uint8_t *ep, uint8_t str, CH32RVUsbSpeed speed)
{
    Beacon &b = const_cast<Beacon &>(static_cast<const Beacon &>(self));
    b.ep = (*ep)++;
    const uint16_t mps = speed == CH32RVUsbSpeed::Super ? 1024 : speed == CH32RVUsbSpeed::High ? 512 : 64;
    const uint8_t interface[] = {9, 4, itf, 0, 1, 0xFF, 0, 0, str};   // vendor class, one endpoint
    const uint8_t endpoint[] = {7, 5, (uint8_t)(0x80 | b.ep), 0x02, (uint8_t)mps, (uint8_t)(mps >> 8), 0};   // bulk IN
    w.bytes(interface, sizeof interface);
    w.bytes(endpoint, sizeof endpoint);
    return true;
}
```

- **`CH32RVUsbFunctionType`**（定数で 1 つ）: 記述子を書く関数、インターフェースの数、1 つのデバイスに置ける数、
  名前を上書きする `CH32RVUsbDeviceConfig` の項目（無ければ nullptr）、WinUSB（1 は互換 ID だけ、2 はデバイスの DeviceInterfaceGUIDs も、3 は DFU ランタイムの `CH32RV_USB_DFU_RUNTIME_GUID`）。
- **記述子を書く関数**は、記述子が要るたびに同じものを書きます。インターフェース番号は `itf` から、エンドポイントの番号は
  `*ep` から取って進めます。`speed` で形が変わります（バルクは 64 / 512 / 1024）。`CH32RVUsbDescriptorWriter` の `bytes()` /
  `put()`、`u8()` / `u16()` / `u24()` / `u32()` で書き、SuperSpeed の周期のエンドポイントは、その前に `superSpeedBurst()` で
  バーストを指定します。書けない設定なら `self.refuseSettings()` を返します（`begin()` が `InvalidArgument` で失敗）。
- **フック**（protected の virtual。スタックが `loop()` / `delay()` から呼ぶ。割り込みからは呼ばない）: `usbReset()`（リセット・
  `end()`・構成の解除。転送中のバッファは返る）、`usbConfigured(speed)`、`usbControl(stage, setup)`（クラス・ベンダーの要求。
  Setup で `device().controlIn()` / `controlOut()` / `controlStatus()` で答えて true、false でストール。長い答えは
  `controlInGenerated()` で送りながら作る。`controlActualBytes()` はデータの段の数）、`usbSetInterface()`、
  `usbTransferred(address, length)`、`usbHaltCleared()`、`usbPoll()`。スケッチの callback は `deliverWith()` で渡した関数から
  `deliverEvents()` の中で呼びます。
- **転送**: `device().transfer(address, buffer, length)`（bit 7 が IN。バッファは `usbTransferred()` まで触らない。
  停止中の endpoint では、ホストが停止を解除するまで待つ）、`transferBusy()`、`abort()`、`stall()` / `stalled()`、`speed()`。
- `interfaceNumber()`、`interfaceName()`（host に見せる名前）、`winusb()`、`instance()` で自分の位置を読めます。

## 例

| 例 | 内容 |
|---|---|
| Serial、SerialMulti | CDC。SerialMulti は CDC を2つ持つ |
| Keyboard、KeyboardNKRO、Mouse、KeyboardMouse、MediaKeys、Gamepad | HID。**起動すると自動で入力を送ります**（EspUsbDevice の例と同じ） |
| VendorHID、CustomHID | ベンダー HID / 自分のレポートディスクリプタ |
| MIDI、MIDIController、MIDIInterface | MIDI。MIDIInterface は UART の MIDI と USB MIDI の変換 |
| USBVendor | ベンダー（バルク）と WebUSB、ベンダーリクエスト |
| MSC、MSCFatRamDisk | RAM ディスク / FAT の RAM ディスク（X035 の RAM に合わせて 8〜10 KB に縮小） |
| CompositeHidCdcMsc | キーボード + CDC + MSC の複合デバイス |
| SmartCardReader | CCID のカードリーダー |
| MSCSdCard | SD カードを USB メモリにする |
| AudioSpeaker、AudioMicrophone、AudioHeadset | オーディオ（X035 の 64 B/ms に合わせて 16〜32 kHz） |
| VideoCamera | 80x60 のカラーバーを流すカメラ |
| UsbNetworkPing | USB ネットワークで ARP と ping に答える（このライブラリ独自） |
| SerialUSBEcho、CustomDevice、DfuRuntime | このライブラリ独自: `SerialUSB` だけの形、設定と失敗の表示、書き込みの入口だけ |

各例の[個別 README と一覧](examples/README.ja.md)には、必要な機器、操作、期待する出力、変更する定数と制約を記載しています。
EspUsbDevice からの移植例も、CH32 の RAM に合わせた disk、音声の sample rate、frame buffer を持たない映像等の差があります。

## クラスを組み合わせるとき

同じ `device` を各 function の constructor に渡し、設定を済ませてから `device.begin(config)` を呼びます。
追加する順序は interface/endpoint の割当てにも影響します。default DFU は endpoint を使いません。
HID の複数機能は report ID で一つの interface を共有します（`enableOwnInterface()` を呼んだものを除く）。MSC を複数宣言すると、
1 つの MSC の interface の論理ユニットになります。

| 構成 | endpoint 番号の消費例 |
|---|---|
| キーボードのみ | HID に1 |
| CDC のみ | 通知用1、データ IN/OUT用1の計2 |
| CDC二つ | 計4 |
| Keyboard + CDC + MSC | 1 + 2 + 1の計4 |

IN/OUT の endpoint 数、packet memory、ISO 能力は controller ごとに異なります。ESP32 の「IN endpoint が四つ」等の
制約をそのまま使わず、[USB controller の対応表](../../docs/guide/usb.ja.md#コントローラと速度)を確認します。
`OutOfEndpoints` は割当て不足、`TooManyInstances` は class 個数不足で、対処する設定も異なります。

`begin()` が true なのはスタックが始まったこと、`ready()` はホストが構成したこと、CDC の `connected()` は DTR が立っていることです。
自分の長いループの中では `device.task()` を呼んでスタックを進めます。

## 各クラスの確認方法

| 機能 | ホスト側で確認するもの |
|---|---|
| CDC | 端末を DTR 有効で開く。baud は USB バス速度とは別 |
| HID | 入力先アプリまたは raw report viewer。report ID と payload を区別 |
| MIDI | MIDI モニタや音源。channel は0始まり |
| MSC | raw blockなら [MSC](examples/MSC/README.ja.md)、ファイルなら [MSCFatRamDisk](examples/MSCFatRamDisk/README.ja.md)、スケッチもマウントするボリューム（FS ライブラリ）なら [MSCFileSystem](examples/MSCFileSystem/README.ja.md) |
| Vendor bulk | libusb/WinUSB/WebUSB のアプリ。COM端末では開かない |
| CCID | PC/SC の ATR/APDU。callback の応答に SW1/SW2 も含める |
| Audio | 再生/録音アプリ。PCM format の一致と FIFO の読み書き |
| Video | 対応する解像度・YUY2と転送方式を選べる UVC アプリ |
| NCM | NIC と静的IP。IP 処理はスケッチ側（生フレーム）か、Network ライブラリ（`beginNetwork()`） |

callback の受信 buffer は後の処理まで所有し続けるものではありません。
保持が必要ならコピーし、Device callback の長い待ちや再入に頼らないでください。
`loop()` と `delay()` が USB 処理を進め、通知の callback は `deliverEvents()` で届きます。音声や映像で `write()` 等が返した長さを無視するとデータを失う場合があります。

### サンプル固有の制約

- HID の自動入力例は接続後に文字・クリック・音量操作を送ります。テスト用の入力先を用意します。
- [MIDIController](examples/MIDIController/README.ja.md) の変換式は12-bit入力、このコアの既定 ADC は10-bitです。全 CC 範囲を使う設定方法を個別 README に記載しています。
- AudioSpeaker は受信数の表示のみ、AudioMicrophone は合成音、AudioHeadset は USB loopbackです。実 codec の駆動例ではありません。
- VideoCamera は80×60のテストパターンを payload ごとに生成します。X035でISOを選ぶ場合は frame rateも調整します。
- UsbNetworkPing は小さな通常の ARP/ICMP の実験用で、DHCP/Web/汎用 IP parser はありません。

## 対応

controller の実装・型番ごとの例外・端子・クロックは
[USB の対応表](../../docs/guide/usb.ja.md#対応状況) にあります。

## 書き込み

CDC の1200 bps touch、または DFU_DETACH を更新への入口に使います。
移行先と書き込み方法は系列によって異なるため、[USB の書き込み手順](../../docs/guide/usb.ja.md#書き込み) を確認してください。
`onDetach()` は移行の可否をその場で返す処理で、通知用の `deliverEvents()` を待ちません。false を返すと DFU_DETACH を STALL で断り、ホストには失敗として見えます。受け付けたあとは、`end()`、バスのリセット、SET_CONFIGURATION 0 のどれが来ても取り消さずに移行します（`end()` はそのまま戻りません）。要求の wValue と記述子の wDetachTimeOut（1000 ms）は使わず、機器が自分でバスを離れます（WILL_DETACH）。EspUsbDevice v3 と同じ約束です。
