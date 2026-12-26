# I2CRegisterRead

[English](README.md)

レジスタ番号を送ってから一定長を読み、書き込み結果と受信長の両方を確認します。[I2CSlaveRegister](../I2CSlaveRegister/README.ja.md)を動かす 2 台目の CH32 と組にすれば、特定のセンサモジュールなしで試せます。

## 配線と操作

2 台の SDA 同士、SCL 同士、GND を接続します。SDA と SCL には互換性のある I/O 電源への外部 pull-up を用意し、基板に実装済みのものも考慮します。独立に給電した 2 台の電源出力同士は接続しません。I2C の経路が診断 UART と同じ端子を使わないよう確認し、必要なら別の有効な経路へ変更します。

片方にスレーブ例、もう片方にこのマスター例を書き込みます。毎秒、アドレス `0x42` のレジスタ 0 から 3 バイトを読みます。16 進数で `32`、変化する受信書き込み回数、書き換え可能レジスタの値（初期値 0）が並びます。回数は 255 の次に 0 へ戻り、レジスタ選択も含めて STOP で受け取った書き込みを数えます。

## API と改造時の注意

`begin(SDA, SCL)` は不正・使用中のピン経路で失敗します。`beginTransmission()`・`write()` でレジスタ選択を準備し、`endTransmission()` で送信して結果を得ます。`requestFrom()` の戻り値は実際の受信長です。短い応答を完全なレジスタとして解釈せず、この例では残りを読み捨てて次の周期に再試行します。

対のスレーブでは `STOP_AFTER_REGISTER = true` を使います。このコアの `onReceive()` は STOP で通知されるためです。外部機器が repeated START を要求する場合は `false` にします。`endTransmission(false)` でバスを保持し、続く `requestFrom()` で次の START を発行して、読み取りの終わりに STOP を出します。アドレス・レジスタ番号の幅・バイト順・長さは、その機器の仕様に合わせてください。この 3 バイトの配置はサンプル独自のもので、センサ共通の形式ではありません。

NACK なら相手不在、アドレス違い、相手の電源を確認します。タイムアウトなら pull-up と信号レベルを確認し、[I2CTimeoutRecovery](../I2CTimeoutRecovery/README.ja.md)と[Wire API](../../README.ja.md)を参照します。アドレスは 7 ビット表記であり、read/write ビットを付けてシフトした値ではありません。

## 実行前の準備

ボードと正確な Part Number を選び、スケッチの端子を回路図と照合します。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。I/O 電圧を合わせてください。基板の USB 端子だけでこの UART が見えるとは限りません。

生成された `sketch.yaml` にビルド profile があります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
