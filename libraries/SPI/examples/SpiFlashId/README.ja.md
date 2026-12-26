# SpiFlashId

[English](README.md)

通常の single-lane SPI モードで command `0x9F` を扱える外部 Flash から、3 バイトの JEDEC ID を読みます。消去・program・write enable の command は発行しません。

## 配線と操作

ファームウェア実行中の Flash ではなく、別の対応する外部 Flash を使います。電源・I/O 電圧・pinout・command・追加制御端子の非アクティブ状態を、その部品の仕様書で確認します。SCK・MOSI・MISO・`CS_PIN`（`SS` があればその端子、なければ例として `PA4`）・電源・共通 GND を接続します。必要な HOLD/RESET や WP 入力を浮かせないでください。QSPI 端子を持つことと、通常 SPI モードで動いていることは別です。

基板で使える SCK/MISO/MOSI の経路と、CS 用 GPIO を選び、UART との競合を避けます。起動時に ID を読み、`i` で再読出しします。メーカー・種別・容量のバイトは、この説明に固定した ID ではなく、その部品の資料と照合します。ゼロ埋めせず表示するので、`1` はバイト値 `01` です。

## API と改造時の注意

`SPI.begin(SCK, MISO, MOSI)` で経路を開始できるかを確認します。`SPISettings(1000000, MSBFIRST, SPI_MODE0)` はこの例で使う低めの要求周波数・ビット順・mode です。部品に合うか確認してください。`beginTransaction()` はバスを設定しますが、CS は操作しません。スケッチは `0x9F` と 3 回の dummy 転送の間 CS を Low に保ち、`endTransaction()` より前に非選択へ戻します。

転送では送信と受信を同時に行います。dummy の送信によって返信を受け取るクロックを作ります。SPI にはアドレス ACK がありません。`000000` や `FFFFFF` は不自然な値ですが、それ以外の値や開始成功だけで機器が正常だとは判断できません。値がおかしい場合は電源・MISO・CS・配線長・通信手順を確認します。

バスを共有する場合は、ほかの全機器の CS を非選択にし、機器ごとに設定を指定して transaction を組みます。`beginTransaction()` をスケジューラの排他 lock として扱わず、ISR からバス操作をしないでください。[SPI](../../README.ja.md)と[SPILoopback](../SPILoopback/README.ja.md)も参照してください。

## 実行前の準備

ボードと正確な Part Number を選び、スケッチの端子を回路図と照合します。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。I/O 電圧を合わせてください。基板の USB 端子だけでこの UART が見えるとは限りません。

生成された `sketch.yaml` にビルド profile があります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
