# AdcWatchdog

[English](README.md)

電圧が決めた範囲から出ていないかを、ADC 自身に見張らせます。変換のたびにハードウェアが上下の限界と比べて旗を立てるので、スケッチは値を読み続けなくても、短い間だけ範囲を出た電圧を見逃しません。

## 操作

出荷のまま（`SELF_TEST 1`）だと、端子のプルアップとプルダウンで電圧を作ります。配線は要りません（`INPUT_PIN` には何もつながないでください）。1 秒ごとに、次のように出ます。数は最後の頃の ADC の値で、上の端は 12 ビットの系列で 4095、V003 で 1023 です。

```
OUTSIDE the range, now 4093
inside the range, now 2
OUTSIDE the range, now 4093
```

外の電圧を見張るときは `SELF_TEST 0` にし、`INPUT_PIN`（既定 `A0`）に 0 V から電源電圧までの電圧を入れて、GND を共通にします。`LOW_PERCENT` と `HIGH_PERCENT` が範囲で、電源電圧に対する百分率です。

## API と改造時の注意

- `setWatchdog(low, high)` の値は、変換器のままの数です（`analogReadResolution()` はかからない。`CH32RV_ADC_BITS` ビット）。低い側だけ、高い側だけを見るには、もう片方を 0 か最大の値にします。
- 何本かの端子を一緒に取り込むときは、3 つ目の引数で見張る端子を選べます。省くと全部を見張ります。
- `watchdogTripped()` は旗を読んで下ろします。割り込みは使いません。`loop()` がほかの仕事で遅れても、旗は残っています。見張りをやめるのは `clearWatchdog()` です。
- `RATE` を上げるほど、短い電圧の変化を捕まえます。出せる速さは系列で違い、実際の速さは `sampleRate()` で分かります。
- 取り込んだ値を全部使う形は [AdcStreamStats](../AdcStreamStats/README.ja.md)、端子の電圧どうしをもっと速く比べる形は [CH32RVComparator](../../../CH32RVComparator/README.ja.md) にあります。

## 実行前の準備

出力はハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。生成された `sketch.yaml` にビルド profile があります。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
