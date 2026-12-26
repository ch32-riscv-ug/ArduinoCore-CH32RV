# ComparatorEdges

[English](README.md)

2 つの電圧のどちらが高いかを内蔵のコンパレータで比べ、入れ替わった回数を割り込みで数えます。ADC で読み続けなくても、入れ替わった瞬間が分かります。CH32V007 / M007・V205・L103 / M103・X033 / X035・H415 / H416 / H417 用です。

## 操作

出荷のまま（`SELF_TEST 1`）だと、2 つの入力をスケッチが自分で High と Low に動かします。配線は要りません。0.5 秒ごとに、次のように出ます。

```
+ is higher, crossings 1
- is higher, crossings 2
+ is higher, crossings 3
```

外の電圧を比べるときは `SELF_TEST 0` にし、比べる電圧を `PLUS_PIN` に、基準の電圧（抵抗 2 本で電源を分けたものなど）を `MINUS_PIN` に入れて、GND を共通にします。どちらも 0 V から電源電圧までにしてください。出力の端子（`OUT_PIN`）には、結果がそのまま High / Low で出ます。LED やほかの回路につなげます。

| 系列 | `PLUS_PIN` | `MINUS_PIN` | `OUT_PIN` |
|---|---|---|---|
| X033 / X035 | PA0 | PC3 | PA1 |
| V205 | PA2 | PB1 | PB12 |
| L103 / M103 | PA2 | PB1 | PB0 |
| V007 / M007 | PC5 | PC2 | PC0 |
| H415 / H416 / H417 | PB0 | PB1 | PB12 |

## API と改造時の注意

- 使える端子はコンパレータごとに決まっています。ほかの組み合わせは [ライブラリの README](../../README.ja.md) の表にあります。`begin()` が false なら、その端子がこの型番に無いか、別のコンパレータのものです。
- `setHysteresis(25)` は、2 つの電圧が近いときに出力がばたつくのを抑えます。石が持つ段階のうち近い値になります。それでも数が増えすぎるときは、入力にコンデンサーを付けます。
- 割り込みの中では、数えるか旗を立てるだけにします。
- 眠っている石を入れ替わりで起こす使い方（`setWakeupEdge()`）と、結果をタイマーに送る使い方（`setOutputTarget()`）も、ライブラリの README にあります。

## 実行前の準備

出力はハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。生成された `sketch.yaml` にビルド profile があります。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
