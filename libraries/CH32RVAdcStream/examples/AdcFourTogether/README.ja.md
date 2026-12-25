# AdcFourTogether

[English](README.md)

CH32X305 / X315 の 4 つの ADC で、4 本の端子を同じ瞬間に変換します。`DELAY` を 4 にすると、1 つの信号を 4 つの ADC が 1/4 変換ずつずれて取り込み、1 つの ADC の 4 倍の速さになります。

## 必要なものと配線

- `DELAY = 0`: 測りたい 4 つの電圧（0 V〜電源の電圧）を PA2（ADC1）・PB6（ADC2）・PA8（ADC3）・PA0（ADC4）へ。
- `DELAY = 4`: 1 つの信号を 4 本すべてへ。速い段なので、出力インピーダンスの低い信号にします。

115200 bps・8N1 の UART モニタを `RX` / `TX` に。

## 操作と期待する結果

1. 起動すると `ADC_FOUR begin=1 rate=... each`（ADC 1 つの 1 秒あたりの変換の数。CPU Clock が 240 MHz なら約 3,730,000）。
2. 1 秒ごとに `ADC_FOUR 0: a b c d` から 8 行。1 行が 4 つの ADC の同じ番号のサンプルで、`DELAY = 0` なら同じ瞬間、`DELAY = 4` なら左から右へ、次の行へと時刻の順です。

## 設定と制約

- 端子は `PINS` で変えます。ADC ごとに 1 本です。どの端子がどの ADC かはデータシートの ADCn_INx の列、または `CH32RV_PIN_TO_ADC_INSTANCE(pin)` で分かります。
- `DELAY` は ADC のクロックの数です。一番速い段の変換は 16 クロックなので、4 で等間隔になります。
- ADC2 は USART4、ADC3 と ADC4 は SPI3（I2S）と DMA のチャネルを共用します。先に使っているものがあれば `begin()` は false です。

## 関連資料

- [CH32RVAdcStream の API](../../README.ja.md)

[AdcFourTogether.ino](AdcFourTogether.ino)
