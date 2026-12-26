# SerialPacketReceiver

[English](README.md)

状態機械と固定長配列で、小さなバイナリパケットを受信します。UART の受信単位とパケットの区切りが一致する必要はありません。

## 形式と操作

形式は `A5 length payload... checksum` です。長さは 1～16 バイト。checksum は長さと payload 全バイトの XOR で、開始の `A5` は含めません。例えば `A5 03 10 20 30 03` が正常です。payload 自体に `A5` やゼロも含められます。ここでの数値は 16 進バイトであり、ASCII の文字列ではありません。

pyserial を導入した Python 環境で、ポート名を変更して実行します。

```python
import serial
with serial.Serial('/dev/ttyUSB0', 115200, timeout=2) as port:
    port.write(bytes.fromhex('A5 03 10 20 30 03'))
    port.flush()
    print(port.read(256).decode(errors='replace'))
```

ポートを開くと基板がリセットされる構成では、起動を待ってから送ります。正常なら `Packet bytes: 10 20 30` を表示します。末尾だけ変えて `Checksum mismatch`、`A5 00` や `A5 11` で `Invalid length`、`A5 03 10` を送って 1 秒より長く空けてタイムアウトを試します。正常な 2 パケットをつなげて送った場合は返信も 2 つになります。

## API と改造時の注意

`available()`・`read()` で 1 バイトずつ取り出し、開始・長さ・payload・checksum の状態へ渡します。長さが不正なら配列へ書く前に拒否します。1 回の loop()では最大 16 バイトを処理します。未完成パケットの無通信時間を `millis()` の差で測り、桁あふれをまたいで判定します。

エラー後は後続の `A5` を探しますが、壊れた長さによって次のパケットの一部を取り込むと、すぐには再同期できません。不正な途中パケットの後はタイムアウトより長く送信を空けてから再試行します。XOR は一部の誤りを見つけるだけで、強い CRC や認証の代わりにはなりません。実用途では escape、連番、確認応答も検討します。ログ出力は待つ場合があり、連続高速入力は UART バッファをあふれさせます。これはフレーミングの例であり、速度測定用ではありません。

## 実行前の準備

ボードと正確な Part Number を選び、スケッチの端子を回路図と照合します。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。I/O 電圧を合わせてください。基板の USB 端子だけでこの UART が見えるとは限りません。

生成された `sketch.yaml` にビルド profile があります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)も参照してください。
