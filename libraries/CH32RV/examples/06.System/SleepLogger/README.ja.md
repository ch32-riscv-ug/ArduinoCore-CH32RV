# SleepLogger

[English](README.md)

電池で動くセンサーの基本の形です。10 秒ごとに電源電圧を測って `Serial` に出し、間は `CH32RV.lightSleep()` で眠ります。必要なのは UART の接続だけで、全系列で動きます。

## 操作

リセットすると、3 秒待ってから、10 秒ごとに 1 行ずつ出ます。

```
Awake for 3 s (upload now if you want to), then measuring
3 s: supply 3298 mV
13 s: supply 3301 mV
23 s: supply 3301 mV
```

電流計があれば、基板の電源に入れて、行の間で電流が下がることを確かめられます。CH32M030 は電源電圧を測れないので 0 mV と出ます。

## API と改造時の注意

- `enableTimerWakeup(µs)` で起きる時間を決め、`lightSleep()` で眠ります。起きると `lightSleep()` の次の行から続きます。変数も端子の状態も残ります。
- `enablePinWakeup(pin, LOW)` を足すと、ボタンでも起きます。どちらで起きたかは `getWakeupCause()` で分かります。
- 電圧の代わりに `analogRead()` や I2C のセンサーを読めば、そのまま記録計になります。センサーの電源を端子で入り切りすると、さらに電気が減ります。
- 起きる間隔は、内蔵の低速クロックの誤差だけずれます。
- **起動のときの `delay(3000)` は残してください。** 眠っている時間が長いスケッチは、次に書き込もうとしてもプローブがつながらないことがあります。リセットの直後の 3 秒で書き込めます。

## 実行前の準備

ボードと正確な Part Number を選びます。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。I/O 電圧を合わせてください。休止の種類の選び方は[休止と時刻](../../../../../docs/guide/low-power-and-time.ja.md)にあります。

生成された `sketch.yaml` にビルド profile があります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)も参照してください。
