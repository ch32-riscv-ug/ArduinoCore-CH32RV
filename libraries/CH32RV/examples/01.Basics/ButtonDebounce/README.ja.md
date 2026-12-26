# ButtonDebounce

[English](README.md)

機械式スイッチの接点が短時間揺れても、押下と解放を一度ずつ扱います。USB ボタン例へ進むための、ポーリングによる基本例です。

## 配線と操作

通常は開いている押しボタンスイッチを、`BUTTON_PIN`（初期値 `PA1`）と GND の間につなぎます。`INPUT_PULLUP` により離すと High、押すと Low です。別系統の電源へスイッチをつながないでください。PA1 をほかの用途で使う基板では、空いている入力へ変更します。

UART 端末を開き、押す・押したままにする・離すを試します。安定した新しい押下で `Pressed, count: ...` を一度表示し、押し続けても回数は増えません。離すと `Released` を表示します。起動時から押されていた場合は初期状態として扱い、新しい押下には数えません。一度離してから押すと数え始めます。

## API と処理

`digitalRead()` で電気的な状態を読み、最新の生値を `candidateLevel`、その変化時刻を `changedAtMs` へ保存します。25 ms の間変わらなかった場合だけ `stableLevel` へ反映します。別の `reportedLevel` と比較して変化を取り出すため、押したままの状態を何度も押したと解釈しません。

`millis()` の差で時間を測り、カウンタの桁あふれもまたげます。チャタリング待ちの `delay()` はなく、毎回ほかの短い処理へ戻れます。人が押すスイッチ向けのソフトウェア処理であり、パルスカウンタではありません。短い入力や読み取りの間の変化は見逃す場合があります。loop()を短く保ち、待ち時間は実際のスイッチに合わせます。`pressCount` は RAM 上の値なのでリセットで 0 に戻ります。

[ButtonKeyboard](../../../../CH32RVUsbDevice/examples/ButtonKeyboard/README.ja.md)・[ButtonMouse](../../../../CH32RVUsbDevice/examples/ButtonMouse/README.ja.md)では、この状態をホストの入力へ変換します。

## ボードと UART の準備

ボードと正確な Part Number を選び、各端子を回路図と照合します。Generic の別名は variant の定義であり、基板コネクタの表示と同じとは限りません。UART・書き込み／debug・ほかの周辺回路との端子競合を避けます。生成された `sketch.yaml` の profile はビルド条件であり、配線の確認結果ではありません。

ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX←ボード TX、アダプタ TX→ボード RX、共通 GND で接続し、I/O 電圧を合わせます。この UART は USB HID とは別で、基板の USB 端子から自動的に見えるわけではありません。

[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)・[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)・[サンプル一覧](../../../../../docs/guide/examples.ja.md)も参照してください。
