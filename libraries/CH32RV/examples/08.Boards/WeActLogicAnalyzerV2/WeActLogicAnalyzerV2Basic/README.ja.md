# WeActLogicAnalyzerV2Basic

[English](README.md)

WeAct Logic Analyzer V2 を 1 枚のボードとして使う出発点です。WeAct のファーム（スロット 0 のロジアナ、スロット 1 の USB シリアルと
DAP）を残したまま、スロット 2 で動きます。WeAct の例（Slot2_Example）と同じことをします。

- KEY の短押しで、端子の IO 電圧を 3.3 → 2.5 → 1.8 → 1.2 V と切り替える。最後の変更から 3 秒たつと flash に残し、次の起動で戻す
- KEY を 2 秒押して離すと、次のスロットを起動する（スロット 2 → 0 → 1 → 2）
- RGB LED が、IO 電圧の色（黄・橙・赤紫・赤）で 2 秒ごとに明滅する。2 秒押し続けると白
- D0 を 500 ms ごとに反転する
- USB-C の口に、状態を 2 秒ごとに出す

## 必要なものと配線

WeAct Logic Analyzer V2 と USB-C ケーブルです。ボードは WeAct Logic Analyzer V2 を選び、ツール > App Start は既定の Slot 2 のままにします。

D0 は出力になります。D0 に何かつないでいるときは外してください。

## 書き込み

- port の一覧で、ボードの口を選んで「書き込み」を押します。動いているスケッチ（またはスロット 0 のロジアナ）を WeAct の IAP に
  入れ、スロット 2 に書いて起動します。ほかのスロットと IAP には書きません。
- **USB を動かさないスケッチを書いた後:** KEY を押したまま USB をつなぐと IAP に入ります。

## 操作と期待する結果

シリアルモニターでボードの口を開くと、2 秒ごとに次のように出ます（何か送るとすぐにも出ます）。

```
==== WeAct Logic Analyzer V2, slot 2 ====
CPU      : 400 MHz, up 7 s
IO level : 3300 mV (VIO18, PA5's DAC)
boot slot: 2 (WeAct's settings)
KEY      : short = next IO level, 2 s = next slot
D0       : toggles every 500 ms
```

KEY を短く押すと `IO level 2500 mV` と出て、LED の色が変わります。D0 の High は IO 電圧になります。

IO 電圧は、このスケッチが残したものを優先します。まだ無ければ、WeAct の USB シリアルのアプリ（スロット 1）が残した電圧を使い、
それも無ければ 3.3 V です。WeAct の設定の領域は読むだけで、書きません。

## 基板の端子

| 機能 | 端子 | 注意 |
|---|---|---|
| D0〜D5 | PD10〜PD15 | UHSIF の DATA0〜DATA5 |
| D6〜D8 | PF0〜PF2 | DATA6〜DATA8 |
| D9〜D12 | PC6〜PC9 | DATA9〜DATA12 |
| D13〜D15 | PA13〜PA15 | DATA13〜DATA15 |
| KEY | PE1 | 押すと High（内部のプルダウンで読む） |
| RGB LED | PC2 | WS2812 1 個。反転する段の先（端子が L のとき LED のデータ線が H）。`rgbLedWrite(PIN_RGB_LED, r, g, b)` で光らせる（反転はバリアントが宣言し、core が合わせる） |
| IO 電圧 | PA5 | DAC2。VIO18（D0〜D15 などの電源）のレギュレーターを決める。ツール > VIO18 Supply と `CH32RV.setVio18Millivolts()` が使う |
| USB | USB-C | SuperSpeed。PB8 / PB9（SWD と兼用）は USB 2.0 の線 |

## 関連資料

- [スケッチ](WeActLogicAnalyzerV2Basic.ino)
- [WeActLogicAnalyzerV2Meter](../WeActLogicAnalyzerV2Meter/README.ja.md)
- [WeActLogicAnalyzerV2SerialBridge](../WeActLogicAnalyzerV2SerialBridge/README.ja.md)
- [フラッシュとメモリ（App Start）](../../../../../../docs/guide/memory.ja.md)
- [基本サンプルの準備と一覧](../../../README.ja.md)
