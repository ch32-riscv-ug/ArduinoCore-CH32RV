# BasicOTA

[English](README.md)

イーサネットのボードが、ネットワーク越しに新しいスケッチを受け取ります（[ArduinoOTA](../../README.ja.md)）。Arduino IDE のポートの一覧にネットワークのポートとして現れ、「書き込み」で入れ替わります。

## 必要なものと配線

- Ethernet の MAC を持つボード（V208、V307 / V317、V407 / V467、H415〜H417）。RJ45 を DHCP のある LAN に。同じ LAN に PC。
- シリアルモニタは `Serial`、115200 baud。

## 操作と期待する結果

1. このスケッチを、プローブか USB で書き込みます。シリアルモニタに `ready at <アドレス>` が出ます。
2. Arduino IDE のツール → ポートで、ネットワークのポートに出た `ch32rv-ota` を選びます。
3. 「書き込み」を押し、パスワードに `secret` を入れます。

```text
ready at 192.168.1.81
upload starts
1024 / 48384
...
48384 / 48384
upload done
ready at 192.168.1.81
```

arduino-cli では `arduino-cli upload -p ch32rv-ota://192.168.1.81 --protocol ch32rv-ota -b <FQBN> --upload-field password=secret` です。パスワードが違うと `upload failed (0)` が出て、このスケッチのまま動き続けます。

書き込むスケッチにも ArduinoOTA を入れてください。入っていないスケッチに入れ替えると、次からはネットワークで書けません。

## API と処理の流れ

| API | この例での使い方 |
|---|---|
| `ArduinoOTA.setHostname()` / `setPassword()` | ポートの一覧に出る名前と、書き込みに要るパスワード。 |
| `ArduinoOTA.begin()` | ネットワークが始まった後に呼ぶ。 |
| `ArduinoOTA.handle()` | `loop()` から呼ぶ。書き込みは 1 回の呼び出しで 1 個ずつ進む。 |
| `onStart()` / `onProgress()` / `onEnd()` / `onError()` | 進み具合を表示。`onEnd()` の後に、新しいスケッチで再起動する。 |

パスワードを設定しないと、同じ LAN の誰でも書き込めます。イメージは暗号化しません。
