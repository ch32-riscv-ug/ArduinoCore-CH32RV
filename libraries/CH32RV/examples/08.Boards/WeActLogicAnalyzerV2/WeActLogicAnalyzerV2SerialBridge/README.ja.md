# WeActLogicAnalyzerV2SerialBridge

[English](README.md)

WeAct Logic Analyzer V2 で USB シリアル変換器です。D13 が TX、D14 が RX で、KEY で選んだ IO 電圧（3.3・2.5・1.8・1.2 V）で動くので、
1.8 V や 1.2 V の相手にもレベル変換なしでつなげます。ボーレート・データビット・パリティ・ストップビットは端末の設定に従います。

## 必要なものと配線

WeAct Logic Analyzer V2 と USB-C ケーブルです。ボードは WeAct Logic Analyzer V2 を選び、ツール > App Start は既定の Slot 2 のままにします。

| WeAct Logic Analyzer V2 | 相手 |
|---|---|
| D13（PA13、TX） | RX |
| D14（PA14、RX） | TX |
| GND | GND |

つなぐ前に、KEY で相手の電圧に合わせます（起動時は 3.3 V）。

## 書き込み

port の一覧でボードの口を選んで「書き込み」を押します。USB を動かさないスケッチを書いた後は、KEY を押したまま USB をつなぐと
WeAct の IAP に入ります。

## 操作と期待する結果

端末でボードの口を、相手と同じ設定で開きます。打った文字は D13 から出て、D14 に届いた文字は端末に出ます。

- KEY を押すごとに、IO 電圧が 3.3 → 2.5 → 1.8 → 1.2 → 3.3 V と変わり、端子にすぐ効きます。
- RGB LED は、休みは IO 電圧の色（黄・橙・赤紫・赤）で暗く光り、D13 から送ると緑、D14 に届くと青に光ります。
- 端末で設定を変えると、USART もその設定で開き直します。データは 5〜8 ビット、パリティはなし・奇数・偶数・マーク、ストップは
  1 か 2 ビットです（1.5 ビットは 2、スペースのパリティはなしとして扱う）。
- 1200 bps は書き込みの合図（WeAct の IAP に入る）なので、相手との速さには使えません。

## 関連資料

- [スケッチ](WeActLogicAnalyzerV2SerialBridge.ino)
- [WeActLogicAnalyzerV2Basic](../WeActLogicAnalyzerV2Basic/README.ja.md)（基板の端子の表）
- [CH32RVUsbDevice](../../../../../CH32RVUsbDevice/README.ja.md)
- [基本サンプルの準備と一覧](../../../README.ja.md)
