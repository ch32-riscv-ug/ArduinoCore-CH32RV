# ClockOutput

[English](README.md)

`CH32RV.setClockOutput()` で、チップのクロックを端子に出します。発振器のずれを測ったり、ほかの石にクロックを渡したりするときに使います。5 秒出して、1 秒止めます。

## 配線

端子は `CH32RV_MCO_PIN` で、石が決めています。V00x / M007 は `PC4`、V103・V20x・V30x・V317・V407 / V467・L103・M030 は `PA8`、X035 は `PB9`、X305 / X315 は `PA15`、H41x は `PB0` です。X033 と M103 にはありません。パッケージによっては端子が出ていません。周波数カウンター・オシロスコープ・ロジックアナライザーのどれかをつなぎ、GND も共通にします。

## 操作

UART のモニターに `clock on` と `clock off` が交互に出ます。出ている間、端子には内蔵の発振器（HSI）のクロックが出ます。公称の周波数は、V00x / M007 が 24 MHz、X035 が 48 MHz、H41x が 25 MHz、V407 / V467 と X305 / X315 が 20 MHz、ほかは 8 MHz です。

## API と変更

- `SOURCE` には、variant の `CH32RV_MCO_...` の名前を入れられます。`CH32RV_MCO_HSI` と `CH32RV_MCO_SYSCLK` は、この出力のある系列ならどれにもあります。`CH32RV_MCO_HSE` や `CH32RV_MCO_PLL` などは系列によります。全部は `CH32RV_MCO_SOURCES` に並んでいます。
- 選んだ発振器が動いている必要があります。`CH32RV_MCO_HSE` は、CPU Clock メニューで水晶を使う項目を選んだときだけ出ます。
- 分周はできません。多くの系列では、約 50 MHz を超える SYSCLK に端子が追いつかないので、見るときは CPU Clock を遅くしてください。
- `setClockOutput(0)` で止まり、端子は入力に戻ります。
- 好きな周波数を出すなら `analogWriteFrequency()` と `analogWrite()`、周波数を測るなら [PulseMeasure](../../../../CH32RVTimerInput/examples/PulseMeasure/README.ja.md) を使います。

## 実行する前に

出力はハードウェアの `Serial`（115200 bps、8N1）です。変換器の RX をボードの TX に、変換器の TX をボードの RX につなぎ、GND も共通にします。生成済みの `sketch.yaml` にビルドのプロファイルがあります。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込みの経路](../../../../../docs/guide/upload-routes.ja.md)も見てください。
