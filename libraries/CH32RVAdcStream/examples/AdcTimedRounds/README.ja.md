# AdcTimedRounds

[English](README.md)

2 本の端子を、タイマーの刻みで 1 秒に 1000 回、続けて変換します。その間もスケッチは 3 本目の端子で `analogRead()` を呼び続けますが、変換はタイマーの刻みのまま届きます。ADC の注入グループという機能で、普通の変換より先に行われます。モーターの電流や制御ループの入力のように、決まった瞬間に測りたいものに使います。

## 操作

そのまま（`SELF_TEST 1`）では、端子のプルアップ（`A0`）とプルダウン（`A1`）で電圧を作るので、配線は要りません（2 本の端子には何もつながないでください）。1 秒に 1 行、その 1 秒の変換の回数、2 本の平均、その間にスケッチが `analogRead()` を呼んだ回数を表示します。値の上限は、12 ビットの系列で 4095、V003 で 1023 です。

```
1000 rounds, averages 4088 9, analogRead() 129978 times meanwhile
1000 rounds, averages 4089 9, analogRead() 129978 times meanwhile
```

外からの電圧を測るときは、`SELF_TEST 0` にして、`PINS` の端子に 0 V〜電源の電圧を入れ、GND をつなぎます。

## API と変更

- `begin(pins, count)` には 4 本まで渡せます。渡した順に変換します。
- `startTimer(rate)` は、この石で注入グループを起動できるタイマーのうち、空いているものを使います。空きが無ければ false です。実際の速さは `rate()` で分かります。
- `onRound()` に渡した関数は、1 回分が終わるたびに ADC の割り込みの中で呼ばれます。短く終えてください。足した値は、この例の `loop()` のように割り込みを止めて受け取ります。
- スケッチが決めた瞬間に 1 回だけ変換するなら、`startTimer()` の代わりに `convert(values)` を呼びます。
- 途切れずに取り込んで、保存を DMA に任せるなら [AdcStreamStats](../AdcStreamStats/README.ja.md)。API の全体は [ライブラリの README](../../README.ja.md#注入変換ch32rvadcinjected) にあります。

## 実行する前に

出力はハードウェアの `Serial`（115200 bps、8N1）です。変換器の RX をボードの TX に、変換器の TX をボードの RX につなぎ、GND も共通にします。生成済みの `sketch.yaml` にビルドのプロファイルがあります。[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込みの経路](../../../../docs/guide/upload-routes.ja.md)も見てください。
