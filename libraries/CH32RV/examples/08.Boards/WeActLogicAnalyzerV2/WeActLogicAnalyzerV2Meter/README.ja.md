# WeActLogicAnalyzerV2Meter

[English](README.md)

WeAct Logic Analyzer V2 の端子 D0〜D15 で、16 本の周波数・デューティ計です。1 秒ごとに、各線が L・H・変化中のどれかと、変化中なら
周波数とデューティを USB-C の口に出します。基板の信号がどう動いているかを、ロジアナのソフトを開かずに見られます。

- 6.25 MS/s で 1 秒、16 本を切れ目なく取り込み、変化の時刻から周波数とデューティを出す（約 3 MHz まで）
- そのあと 200 MS/s で 164 us だけ取り込み、それより速い線（約 2.5 MHz 以上）は、その周波数を出す
- KEY で IO 電圧（3.3 → 2.5 → 1.8 → 1.2 V）を切り替える。入力の H と L の境目も IO 電圧に従う
- RGB LED は IO 電圧の色で暗く光り、報告のたびに一瞬明るくなる（変化中の線があれば白）

端子は入力のままで、つないだ先には何も出しません。

## 必要なものと配線

WeAct Logic Analyzer V2 と USB-C ケーブルです。ボードは WeAct Logic Analyzer V2 を選び、ツール > App Start は既定の Slot 2 のままにします。

測りたい信号を D0〜D15 に、相手の GND を GND につなぎます。信号の H は、選んだ IO 電圧を超えないようにします。

## 書き込み

port の一覧でボードの口を選んで「書き込み」を押します。USB を動かさないスケッチを書いた後は、KEY を押したまま USB をつなぐと
WeAct の IAP に入ります。

## 操作と期待する結果

シリアルモニターでボードの口を開くと、1 秒ごとに次のように出ます。

```
--- IO level 3300 mV, gate 0.995 s (0 halves late) ---
D0  PD10 low
D1  PD11 low
D2  PD12 toggling     1.0000 kHz  duty  50.0 %
...
D9  PC6  toggling   390.6250 kHz  duty  25.0 %
...
D15 PA15 toggling     6.2500 MHz  (200 MS/s look)
```

- `gate` は実際に見た時間です。`halves late` は、取り込みに処理が追いつかずに飛ばした半分の数です。飛ばした所の前後はつなげず、
  見た時間だけで計算します。
- 1 秒の間に 1 回か 2 回しか変わらなかった線は `changed once or twice` と出ます。
- 3 MHz に近い信号は、6.25 MS/s では 1 周期あたり 2 サンプルほどしか取れないので、デューティの誤差が大きくなります。

## 関連資料

- [スケッチ](WeActLogicAnalyzerV2Meter.ino)
- [WeActLogicAnalyzerV2Basic](../WeActLogicAnalyzerV2Basic/README.ja.md)（基板の端子の表）
- [CH32RVLogicCapture](../../../../../CH32RVLogicCapture/README.ja.md)
- [基本サンプルの準備と一覧](../../../README.ja.md)
