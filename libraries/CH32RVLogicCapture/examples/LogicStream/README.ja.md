# LogicStream

[English](README.md)

GPIO ポートを連続取得し、完成した半バッファを USB Vendor の bulk IN へ送ります。

## 必要なものと配線

対象ボードの USB データ接続と UART モニタを用意します。例は PE3 に観察用 PWM を出します。外部信号は各 GPIO の許容電圧を確認して接続します。

## 操作と期待する結果

ホストで vendor interface の bulk IN を読み、16 ビット little-endian の bitmap として解釈します。ビット 3 の周期と、UART の sent/lost を確認します。

## API と処理の流れ

`logic.startContinuous(buf, samples)` は一つの配列を二分して循環使用します。`readBuffer()` が返すのは完成した半分です。`writeDirect()` へ渡す長さは、半分のサンプル数 × `sizeof(uint16_t)` です。

## 改造するときの注意

取り込み DMA と USB が同じ領域へ同時に触らないようにします。送信受付後もバッファは転送完了まで保持し、DMA がそこへ戻るまでに USB が読み終わる必要があります。処理猶予は「半分のサンプル数 ÷ 実サンプルレート」です。保証が必要なら完了管理と、遅れたときの停止・破棄を実装します。

### ホストの受信とストリーム形式

取得 rate に十分な帯域の USB 経路を使います。既定の `1209:0001` から class `0xff` の interface を選び、bulk IN を記述子から取得します。転送完了の間も受信を続けるため、libusb の非同期 read を複数投入します。

内容はアプリ用ヘッダーを持たない 16 ビット little-endian のポート snapshot 列で、ビット n が PEn です。必要な payload 帯域は `logic.sampleRate() × sizeof(uint16_t)` bytes/s です。sent/lost は個々の sample 数ではなく半バッファ数の累計で、ストリームのどこが欠落したかを示しません。

## 関連資料

- [スケッチ](LogicStream.ino)
- [ライブラリの API](../../README.ja.md)
- [サンプル案内](../../../../docs/guide/examples.ja.md)
