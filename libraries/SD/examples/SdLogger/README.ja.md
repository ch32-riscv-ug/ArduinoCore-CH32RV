# SdLogger

[English](README.md)

SD カードの `/log.csv` に、1 秒ごとに 1 行書き足します。中身は、行の番号、起動からの時間（ミリ秒）、電源の電圧（ミリボルト）です。起動したときには、前からあるログの終わりを表示します。

## 必要なものと配線

FAT のボリュームがあるカードを、ボードの SPI の端子（SCK・MISO・MOSI）と 3.3 V、GND につなぎます。カードのチップセレクトは `CS_PIN` です（スケッチでは `PA4`。空いているどの端子でも構いません）。SPI がどの端子を使うかは[端子とペリフェラル](../../../../docs/guide/pins-and-peripherals.ja.md)にあります。

## 操作と期待する結果

```
The log has 1290 bytes. Its end:
83,83001,3301
84,84001,3301
85,85001,3301
line 1
line 2
```

- カードが無い、FAT のボリュームが無い、配線が違うときは、カードが見つかるまで 1 秒ごとに `No card, no FAT volume, or wiring` と出ます。
- 動いている間にカードを抜くと `Write failed` と出ます。カードを戻すと続きから書きます。

## 使う API と変更

- `FILE_APPEND` は終わりに書き足し、ファイルが無ければ作ります。`FILE_WRITE` は中身を空にしてから書きます。
- 1 行ごとに開いて閉じるので、行と行の間では全部がカードに書かれています。電源が切れても、失うのは書いている途中の行だけです。1 秒に何行も書くなら、開いたままにして、ときどき `f.flush()` を呼びます。
- 電池で動かすなら、行と行の間は眠らせます。[SleepLogger](../../../CH32RV/examples/06.System/SleepLogger/README.ja.md) を見てください。日時を付けるなら [RtcAlarm](../../../CH32RV/examples/06.System/RtcAlarm/README.ja.md) です。
- SDIO の口のカードには、`SD` の代わりに `SD_MMC` を使います。[SD_MMC](../../../SD_MMC/README.ja.md) を見てください。

## 実行する前に

出力はハードウェアの `Serial`（115200 bps、8N1）です。変換器の RX をボードの TX に、変換器の TX をボードの RX につなぎ、GND も共通にします。生成済みの `sketch.yaml` にビルドのプロファイルがあります。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込みの経路](../../../../docs/guide/upload-routes.ja.md)も見てください。
