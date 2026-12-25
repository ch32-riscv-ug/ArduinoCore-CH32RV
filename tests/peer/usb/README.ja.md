# peer/usb — ESP32-S3 / P4・RP2040・CH32RV との USB 対向試験

[English](README.md)

スケッチは規約どおり tests/sketch_support に置き、run_hardware.py がケースの作業ディレクトリへ
`peer_s3/`・`peer_pico/`・`peer_ch32rv/` として並べます（pytest-embedded-arduino-cli の peer の置き方）。どれを使うかは、
ベンチの記録（records の usb.to）で決まります。`esp32-s3` なら S3、`rp2040` なら Pico（下の「RP2040（Pico）を相手にする」）、
`ch32rv` なら別の CH32RV の基板です（下の「別の CH32RV の基板を相手にする」）。
`esp32-p4` なら P4 が S3 と同じスケッチを、sketch.yaml の p4 の設定（OTG HS の口）で動かし、DUT の USBHS と HS で
つながります（ホストの case では DUT が `CH32RV_USB_HOST_PORT_HIGH_SPEED` で始めます）。

DUT（CH32）の USB ポートを ESP32-S3 の USB OTG ポートにつなぎ、役割ごとに別のケースとして試験します
（[テスト計画](../../TEST_PLAN.ja.md) の「USB peer 計画」）。S3 側は独立した実装（EspUsbHost は ESP-IDF の
USB ホスト、EspUsbDevice は TinyUSB を S3 の OTG で動かすもの）なので、通ることが相互運用の確認になります。

| ケース | DUT の役割 | DUT スケッチ（sketch_support/） | S3（sketch_support/usb_peer/） | 確かめること |
|---|---|---|---|---|
| usb-peer | デバイス | usb_contracts | device/peer_s3（EspUsbHost） | 列挙、CDC（往復・2000 バイト・ボーレート）、キーボード、ベンダー HID、LED、MIDI、再接続、DFU_DETACH → 工場 ISP → 復帰 |
| usb-peer-classes | デバイス | usb_classes | device/peer_s3 | ベンダーバルクと要求（FIFO の経路と、`onRxData()` + `writeDirect()` の経路、`setInterfaceProtocol()` の subclass）、端点の停止と解除、線の上で失われた ACK（Pico だけ。応答の最後のパケット、OUT の要求のデータとステータス、バルク OUT）、MSC（INQUIRY・容量・ブロックの読み書き・FAT 上のファイルの読み書き）、CCID（ATR・APDU） |
| usb-peer-media | デバイス | usb_media（カメラはアイソクロナス） | device/peer_s3、device/peer_ch32rv（`PEER_MEDIA` のビルド） | スピーカー（合計値の一致）、カメラ（パターン）、マイク（連番） |
| usb-peer-net | デバイス | usb_net | device/peer_s3、device/peer_ch32rv | NCM のフレームの往復 |
| usb-peer-fs | デバイス | usb_fs（FS ライブラリ、128 ブロックの疎な RAM ディスク） | device/peer_s3 | FatFS がフォーマットして書いたボリュームを S3（ESP-IDF の FAT）が読み、S3 が書いたファイルを DUT が読む。長い名前のディレクトリとファイル、その場の書き換え。2 往復 |
| usb-peer-host | ホスト | usb_peer_host | host_hid/peer_s3（EspUsbDevice: HID・CDC・MSC） | 列挙と文字列、CDC、キーボード・マウス・コンシューマ、LED、ベンダー HID、MSC |
| usb-peer-host-classes | ホスト | usb_peer_host | host_classes/peer_s3（EspUsbDevice: MIDI・ベンダー・CCID） | MIDI、ベンダーバルクと要求、時間切れで打ち切った書き込みの続き、端点の停止と解除、CCID |
| usb-peer-input | デバイス | usb_input（NKRO キーボード・マウス・ゲームパッド・コンシューマ・システム・カスタム HID、CDC 2 ポート） | device/peer_pico、device/peer_s3、device/peer_ch32rv | HID の各レポートのバイト列と解放、2 ポートの識別、ポートごとの行の設定・DTR/RTS のイベント、DTR を落とした間は送らないこと |
| usb-peer-power | デバイス | usb_contracts | device/peer_ch32rv（suspend のあるホストは CH32RV だけ） | ホストの suspend で DUT が眠り、その前にリモートウェイクアップが有効にされたか、resume のあとの CDC、DUT のリモートウェイクアップでポートが戻ること（動いているバスでは断られること） |
| usb-peer-host-input | ホスト | usb_peer_host | host_input/peer_pico、host_input/peer_s3（P4 だけ）、host_input/peer_ch32rv（HID 2 つ・CDC 2 ポート） | ゲームパッド、システムコントロール、レポート記述子、HID の生の入力、GET/SET_REPORT と Feature、SET_PROTOCOL、ロック状態とレイアウト、CDC の 2 ポートと行の設定・制御線、相手の抜き差し |
| usb-peer-host-storage | ホスト | usb_peer_host | host_storage/peer_pico、host_storage/peer_ch32rv（MSC 2 LUN・MIDI・ベンダー・CCID。S3 版は無い） | MSC の LUN と準備できない媒体（02/3A/00）、MIDI の CC・PC・ピッチベンド・SysEx の往復、ベンダーの要求 OUT、CCID の状態・Escape・電源オフ・カードの抜き差しの通知 |
| usb-peer-host-net | ホスト | usb_peer_host（`USB_HOST_NET`） | host_net/peer_s3（S3 / P4）、host_net/peer_ch32rv（Pico は NCM のデバイスが無いので飛ばす） | `networkOpen()`（NTB の大きさ、`SET_INTERFACE`、機器の文字列の MAC）、NETWORK_CONNECTION、生のフレームの往復（1 と 20 の連続） |
| usb-peer-host-media | ホスト | usb_peer_host（`USB_HOST_AUDIO`） | host_media/peer_s3（S3 / P4）、host_media/peer_ch32rv（Pico は飛ばす） | `getAudioStreams()`、録音（相手の数え上げ）と再生（DUT の数え上げを相手が確かめる）を 1 秒ずつ、Feature Unit のミュートと音量、UVC のカメラ（YUY2・160×120・15 fps）の 2 秒 |
| usb-peer-host-power | ホスト | usb_peer_host | host_hid/peer_pico、host_hid/peer_s3（P4）、host_hid/peer_ch32rv | ルートポートの suspend（相手が眠り、その前にリモートウェイクアップが有効にされたか）、resume のあとの CDC、相手のリモートウェイクアップでポートが戻り `onRemoteWakeup()` が来ること |

対向の分担。Pico は、アイソクロナス以外の全部を両方の役で受け持ちます。S3 は、別のスタックでの確かめと、
アイソクロナス（usb-peer-media）を受け持ちます。S3 の組の DUT は、ホストを持つ X035C8T6（x035c8t6-s3）です。host-input は
IN エンドポイントが 6 本要ります。ESP32-P4 の HS のコントローラーは 7 本、S3 は 4 本なので、ESP 版（host_input/peer_s3）は
P4 だけで流します。その HID インターフェースには割り込み OUT が無く、output のレポートは SET_REPORT で送ります。
host-storage の ESP 版はありません（EspUsbDevice の MSC は LUN が 1 つ）。

S3 側の制約に合わせて試験の形を変えたところがあります。詳しくは下の「ESP32-S3 側の挙動」と、各試験の docstring を
見てください。

ホスト側（usb-peer-host*）は、ホスト機能を持つ DUT が必要です。CH32X035 では R8T6 / C8T6 / G8U6 / G8R6 だけが
ホストを持ち、ベンチの WeAct 板の F8U6 は持ちません（`begin()` が `Unsupported`）。V20x / V30x の USBFS でも動きます。
X035 の工場 ISP の VID は個体によって 4348 か 1a86 で、試験はどちらも受け付けます。

## RP2040（Pico）を相手にする

DUT と同じ OEP プローブに Pico をつなぎ、記録に `usb: {to: rp2040, port: <Pico の口の名前>}` と書きます
（`bench_record.py set <DUT の口> --usb rp2040,port=pico`）。

- **書き込みとコンソール:** Pico への書き込みは SWD で、コンソールは SEGGER RTT（ライブラリ RTT Stream）です。
  どちらも oep-client-python の pytest プラグイン（`oep_client.pytest_plugin`）が扱います。書き込みは
  pytest-embedded-arduino-cli の書き込みの hook で、fqbn が `rp2040:` でポートが `oep://` のとき、ビルドの ELF を SWD で書きます。
  run_hardware は `TEST_SERIAL_PORT_PEER_PICO` に Pico の口を渡します。
- **ケースと行の頭:** Pico のスケッチは S3 と同じコマンドを持ち、試験は同じものを使います。答えの行の頭だけ違い、
  host 役は `P `、device 役は `PD ` です（S3 は `S3 ` / `S3D `）。試験は `device_peer.Peer` / `host_peer.Peer` で見分けます。
  - device 役の名前は、S3 と同じ形で別の名前にしています（`Pico peer hid` / `Pico peer classes`、製造元 `ch32rv-tests`）。
  - VID は Adafruit TinyUSB の既定の 239a です。
- **流せないケース:** usb-peer-media は流しません。RP2040 のホストのドライバにアイソクロナス転送がありません。
- **TinyUSB:** Pico 側は、arduino-pico（6.5.0）に同梱の Adafruit TinyUSB 3.8.0 のままでは動きません。
  run_hardware は、3.8.0 の固定のアーカイブに `sketch_support/usb_peer/pico/adafruit-tinyusb-3.8.0.patch` を当てた写しを
  キャッシュに作ります。それを peer の sketch.yaml の `- TINYUSB` の行（`- dir:` に置き換える）で差します。パッチの中身:
  - ホストの列挙のバッファを 1024 にする（usb_contracts の構成記述子は 302 バイト）。`tuh_edpt_xfer()` を有効にし、ホストの
    CDC のインターフェースを 2 つにする。
  - MSC ホストが転送の失敗で止まらないようにする。失敗した段は失敗の CSW で終え、列挙中は TEST UNIT READY に戻る。
  - `hcd_edpt_clear_stall()` を、panic でなくデータトグルを DATA0 に戻す処理にする。
  - Adafruit TinyUSB の版は、arduino-pico が同梱する版に合わせます（libpico.a の中のデバイス側の TinyUSB と同じ中身）。
    ほかの版ではリンクが「multiple definition」で落ちます。arduino-pico が同梱の版を上げたら、パッチを見直します。

### TinyUSB（Pico）側の挙動

DUT の不具合と見分けるために残します。Adafruit TinyUSB を上げたときは、直っているかを確かめて、回避を外せるか見直します。

- **MSC ホストは転送の結果を見ない。** データ段が STALL でも CSW を読みに行きます。受け取れなかったときは、前のコマンドの
  CSW（成功）のまま完了を返します。CBW のタグも毎回同じです。Pico のスケッチは、読み終えた CSW の署名を消しておき、
  次に CSW が届かなければ失敗とします。
- **MSC ホストは、媒体が準備できるまで TEST UNIT READY を繰り返し、`tuh_mount_cb` を出さない。** Pico のスケッチは、
  ふだんは `tuh_mount_cb` で CONNECTED を出し、構成済み（`tuh_mounted()`）のまま 1 秒たっても来なければ自分で出します。
  構成のすぐ後は、各ドライバが自分の control 要求（GET_MAX_LUN、SET_LINE_CODING）を出しています。その間にスケッチの要求を
  割り込ませると、ドライバの要求が「使用中」で断られて黙って止まりました（MSC が mount されないまま。8 回に 1 回）。
- **`tuh_umount_cb` は `tuh_mount_cb` が来たデバイスにだけ来る。** MSC に媒体の無いデバイスはどちらも来ないので、去っても
  知らせが無く、同じ口の次のデバイスも出せませんでした。Pico のスケッチは、出したデバイスが `tuh_connected()` でなくなった
  ときにも DISCONNECTED を出します。
- **`*_sync` の記述子の取得には時間切れが無い。** 途中で装置が去ると、待ち続けることがありました。Pico のスケッチの要求は、
  全部時間切れ付きにしています。
- **STALL した端点をホストのクラスは戻さない（上流も同じ）。** `hcd_edpt_clear_stall()` は panic し、`hcd_edpt_close()` は
  何もしないので、開き直してもデータトグルは戻りません。ベンダーの端点は、Pico のスケッチが CLEAR_FEATURE を送ってから
  パッチを当てた `hcd_edpt_clear_stall()` を呼びます（`vhalt`）。MSC は、DUT の再起動でつなぎ直す順にしています
  （usb-peer-classes の pull の後）。
- **デバイスのベンダークラスは、停止された OUT の受信を出し直さない。** 停止で受信待ちの転送が捨てられ、解除しても次の
  `tud_vendor_read()` まで受け取りません。host_classes のスケッチは、データが無くても `tud_vendor_read()` を呼びます。
- **失われた ACK は、コントローラーのレジスターで作る（`vlost`・`vtwice`・`vbtwice`）。** TinyUSB には、そのための呼び出しが
  ありません。Pico のスケッチはスタックの割り込みを止めて、パケットを自分で流します。アイソクロナスの型の IN は、データを
  受けて ACK を返しません。同じデータ PID で 2 回送る OUT は、デバイスの ACK が見えなかったホストが送るものと同じです。
- **SdFat 2.3.1（arduino-pico に同梱）は FAT12 を切ってある（`FAT12_SUPPORT 0`）。** DUT の RAM ディスクは FAT12 です。
  そのため Pico のスケッチは、ルートの 8.3 名だけを読み書きする小さな FAT12 / FAT16 を自前で持ちます（`peer_fat.h`）。
- **arduino-pico の device は、`setup()` の前に CDC だけで列挙される。** Pico のスケッチは、インタフェースを足してから
  切って、つなぎ直します。host_classes では、CDC を外して（`clearConfiguration()`）S3 と同じ構成にします。
- **RTTStream の `printf` は 16 進を大文字で書く。** 行は `vsnprintf` で作ります。
- **arduino-pico の Adafruit TinyUSB は、USB の処理（`tud_task()`）を割り込みで回す。** 回すのは `__usb_mutex` が取れたときだけで、
  クラスの API（`tud_midi_*`、`tud_vendor_*`、`Serial`、HID の送信）自身はこれを取りません。`loop()` が FIFO の中にいる間に
  割り込みが来ると、FIFO の lock を 1 秒待ちます（バスリセットのたびに起きる）。この間ホストに答えられず、DUT のホストは
  列挙をあきらめていました。デバイス役のスケッチは、TinyUSB を呼ぶ所を `UsbLock` で囲み、`loop()` の終わりで
  `TinyUSB_Device_Task()` を呼びます。

## 別の CH32RV の基板を相手にする

DUT の USB の口を別の CH32RV の基板の口につなぎ、記録に `usb: {to: ch32rv, port: <相手のアドレス>, controller: <相手の口>}`
と書きます（[プローブのメモ欄に置く記録](../../RECORDS.ja.md) §4.3）。自作どうしの組で、両側から全部の機能を動かすための
ものです（TEST_PLAN の「相手の役割」）。CH32RV どうしの組はベンチに配線していないので、確かめているのはビルドと単体試験
（tests/unit/test_usb_peer_ch32rv.py）までです。

- **書き込みとコンソール:** 相手も DUT と同じ扱いです。run_hardware が `peer_ch32rv/` に、相手の基板の fqbn と石の
  sketch.yaml（port_config の source は dmseq）と、相手の口を決める build_opt.h（`PEER_USB_HOST_PORT` か
  `PEER_USB_CONTROLLER`）を置き、`TEST_SERIAL_PORT_PEER_CH32RV` に相手のアドレスを渡します。pytest-embedded-arduino-cli は
  相手のポートもプラットフォームのモニター（ch32rv）に通し、書き込みは arduino-cli upload です。oep-client のプラグインに
  足すものはありません。DUT と相手が同じ OEP プローブの別の口のときは、2 つのモニターが 1 つのプローブを使います。
- **行の頭:** host 役（デバイスの case）は `C `、device 役（ホストの case）は `CD `。コマンドは Pico と同じで、試験は
  同じものを使います（`device_peer.Peer` / `host_peer.IDENTITY` の `ch32rv`）。device 役の VID は CH32RVUsbDevice の既定の
  1209、名前は `CH32RV peer hid` などです。
- **スケッチ:** device/peer_ch32rv（CH32RVUsbHost）、host_hid・host_classes・host_input・host_storage・host_net・host_media の
  peer_ch32rv（CH32RVUsbDevice）。device/peer_ch32rv の FAT は Pico の `peer_fat.h` を run_hardware が横に置きます（FAT を RAM に
  持つのは 4 セクタまで: `PEER_FAT_SECTORS`）。
- **速さ:** 記録の両側の口が決まっていれば、試験は遅い方の速さ（`usb_link_speed`。SS どうしは 3、bcdUSB 3.20）を期待します。

相手の石の大きさで回避しているもの:

| 何が | どこで | 扱い |
|---|---|---|
| RAM（X035 は 20 KB） | 相手の石 | MSC の RAM ディスクは書いたブロックだけを持つ（2 つの LUN で 4 ブロックまで） |
| flash（usb-peer-media の相手は約 63 KB） | 相手の石 | `PEER_MEDIA` のビルドは、その case でだけ run_hardware が頼む。64 KB の石には入らない |

## 間のハブ

記録の相手の形に `hub`（`fs` / `hs-stt` / `hs-mtt`、[プローブのメモ欄に置く記録](../../RECORDS.ja.md) §4.3）があると、ホストの case は列挙のあと DUT に
`where <アドレス>` を送り、相手がその速さのハブの先にいるかを確かめます（`host_peer.check_path`）。HS のハブの先の FS の
相手（Pico）は split トランザクションで届きます（第 2 世代 USBHS のホスト）。`hub` が無いときは、ルートの口に直結であることを
確かめます。

## 配線と設定

- DUT の USB（D+ / D- / GND）を S3 の USB OTG ポートへ。VBUS は使いません（DUT と S3 はそれぞれ給電）。
- S3 の制御は UART0（ボードの USB シリアル）。記録の `usb` の `serial` か `mac` で見つけます（RECORDS §4.3）。
- S3 のコアとライブラリは sketch.yaml で版を固定します（esp32 4.0.0、EspUsbHost 2.11.1、EspUsbDevice 3.4.0）。
  run_hardware.py は Arduino の data / downloads を `~/.cache/ch32rv-core-bench/arduino` に置き、実行のたびに
  ESP32 のツールチェーンを取り直さないようにしています（~/.arduino15 には触れません）。

## ESP32-S3 側の挙動

対向試験で見つけた、S3 側の変わった動きです。DUT の不具合と見分けるために残しています。EspUsbHost と EspUsbDevice の
項目は、前の版（EspUsbHost 2.10.0、EspUsbDevice 2.6.0）で見つけたもので、今の版で変わったかは項目ごとには確かめていません。
版を上げたときは、直っているかを確かめて、回避を外せるか見直します。

### ESP32-S3 本体

- **書き込みや起動の直後、OTG ポートに内蔵の USB シリアル / JTAG が出る。** S3 は同じ USB PHY を内蔵の
  USB Serial/JTAG（303a:1001、製品名 "USB JTAG/serial debug unit"）と OTG で共有していて、起動時は JTAG 側が
  つながり、スケッチの USB が始まると OTG に切り替わります。DUT がホストのときは、まず 303a:1001 がつながり、
  すぐ切れてから S3 のデバイスがつながるように見えます。試験は目的の VID / PID が出るまで待ちます。
- **UART0（ボードの USB シリアル）を開くと S3 がリセットすることがある。** 自動書き込み用の DTR / RTS が EN と
  BOOT につながっているためで、ポートを開くときの線の状態によっては再起動し、DUT には切断と再接続に見えます。
  手で S3 にコマンドを送るときは、DTR と RTS を落としてから開きます。

### EspUsbHost（S3 がホスト: usb-peer / -classes / -media / -net）

- **ホストのチャネルが 8 本しかない。** usb_contracts の CDC・HID・MIDI を開くと、NCM の分が残りません。
  NCM は usb_net として別のケースにしています。
- **バルクの UVC を読みに来ない。** `videoStart()` は true を返しますが、IN を一度も取りに来ません（payloads=0）。
  アイソクロナスなら届くので、usb-peer-media のカメラはアイソクロナスでビルドします（build_opt.h）。バルクは
  PC ホストの試験で確かめます。
- **アイソクロナスを 2 本同時に流すとパケットを落とす**（マイク入力 + スピーカー出力、マイク + カメラ）。しかも
  `audioInputStop()` が無く、一度始めたマイクを止められません。usb-peer-media はスピーカー → カメラ → マイクの順に
  1 本ずつ流します。
- **マイク入力を毎フレーム取りに来ない。** 32 kHz 16 bit モノラル（1 ms あたり 64 バイト）が約 46 KB/s になります。
  DUT 側は書き込みを拒まれていない（ホストが取りに来た分だけ送っている）ので、試験は連番が途切れないことだけを
  判定し、レートは記録に残します。
- **`audioSend()`（押し込み型）は送れない分を捨てる。** 待たずに受け取り、間に合わない分が欠けます。
  `onAudioOutputRequest()`（引き出し型、足りない分は無音で埋める）なら欠けないので、試験はこちらを使い、合計値の
  一致と送った量以上が届いたことを見ます。
- **`sendHIDVendorOutput()` はデータの先頭バイトをレポート ID として扱う。** CH32RVUsbHost は ID を別の引数で
  付けるので、データの並びが 1 バイトずれて見えます。

### EspUsbDevice（S3 がデバイス: usb-peer-host / -classes）


- **IN エンドポイントが 4 本まで。** HID・CDC・MSC・MIDI・ベンダー・CCID を一度に出せないので、S3 のデバイス
  構成を host_hid と host_classes の 2 つに分けています。
- **`sendHidReport()`（マウスの `move()` など）は timeoutMs を使わない。** 前のレポートがまだホストに取られて
  いないと、待たずに即 false を返します。「押す → 離す」を続けて送ると 2 つ目が必ず失敗するので、S3 のスケッチでは
  キーボード・マウス・コンシューマのどのレポートも、取られるまで再試行します（最大 500 ms）。キーボードの `write()` は
  キーの間に 5 ms 待つだけなので、ホストが取りに来るのが遅いと途中で失敗します（実機で起きた）。
- **RAM ディスクの `attach()` はメディアを「あり」にしない。** `EspUsbDeviceMscRamDisk` /
  `EspUsbDeviceMscFatRamDisk` の `attach()` は読み書きのコールバックを入れるだけで、`mediaPresent(true)` を呼びません
  （`EspUsbDeviceMscFirmwareDisk` は呼びます）。このままだと TEST UNIT READY が失敗し続け、TinyUSB の MSC ホストが
  上限なく再試行するため、同じデバイスの HID や CDC まで含めてマウントされません。S3 のスケッチで
  `msc.mediaPresent(true)` と `msc.isWritable(true)` を呼んでいます。
- **`keyboard.ledState()` は構造体を返す。** LED のビットは `.leds` です。`%u` でそのまま出すと、Num Lock などの
  フラグも混ざった値（3 のとき 65795）になります。

