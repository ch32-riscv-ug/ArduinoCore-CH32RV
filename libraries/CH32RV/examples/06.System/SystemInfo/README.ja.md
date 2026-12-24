# SystemInfo

[English](README.md)

ビルド対象の系列、CPU周波数、クロック源、リセット理由と、メモリを3つの面（石が実際に持つ量、ビルドがリンクした量、使っている量）で表示します。UART接続だけで試せます。

## 操作とAPI

端末を開いた状態でリセットすると情報を表示します。`i`を送るとヒープとスタックをもう一度表示します。メモリ不足を起こすための確保は行いません。

- `getChipModel()`はバイナリをビルドした系列を返します。製品ボードやパッケージの自動判別ではありません。
- `getClockSource()`がHSEを返すのは、Clock Sourceメニューで水晶を選び（`clocksrc=crystal`。V208は既定）、起動時に水晶が立ったときだけです。立たなければ同じCPU ClockをHSIで作るので、水晶の無い板ではどちらを選んでもHSIと表示します。
- `getFlashChipSize()`・`getRamChipSize()`は、最初に呼んだときに実機で測ります。Part Numberから引いた値ではありません。ビルドがリンクした量より多く持つ石（小さいPart NumberやANYを選んだとき）は、ここに石の大きさが出ます。
- `getSketchSize()`・`getFreeSketchSpace()`はリンクしたプログラムと選択したFlash領域の情報、`getRamSize()`はビルドがリンクしたRAMです。空き領域が設定保存用に確保されるわけではありません。
- `getFreeHeap()`は空きヒープの合計、`getMaxAllocHeap()`は今1回の`malloc()`で取れる最大の塊です。空きが分かれていると合計より小さくなります。`getMinFreeHeap()`は起動してからの最小の空きヒープです（少なめに出ます）。`getFreeStack()`は今動いている所から下に残るスタックです。
- `CH32RV_HAS_UNIQUE_ID`がある場合（今はすべての系列）は`getUniqueId()`を上位・下位の順で、ゼロ埋めなしの16進数として表示します。MACアドレスや秘密情報としては扱いません。

値はそのビルド・チップの情報なので、別の基板の仕様値として扱わないでください。それぞれの値の意味は[メモリと容量](../../../../../docs/guide/memory.ja.md)にあります。

## 実行前の準備

ボードと正確なPart Numberを選び、スケッチの端子を回路図と照合します。ログはハードウェア`Serial`の115200 baud・8N1です。アダプタRXをボードTX、アダプタTXをボードRXへ接続し、GNDを共通にします。I/O電圧を合わせてください。基板のUSB端子だけでこのUARTが見えるとは限りません。

生成された`sketch.yaml`にビルドprofileがあります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)も参照してください。
