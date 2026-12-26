# SystemInfo

[English](README.md)

ビルド対象の系列、CPU 周波数、クロック源、リセット理由と、メモリを 3 つの面（石が実際に持つ量、ビルドがリンクした量、使っている量）で表示します。UART 接続だけで試せます。

## 操作と API

端末を開いた状態でリセットすると情報を表示します。`i` を送るとヒープとスタックをもう一度表示します。メモリ不足を起こすための確保は行いません。

- `getChipModel()` はバイナリをビルドした系列を返します。製品ボードやパッケージの自動判別ではありません。
- `getClockSource()` が HSE を返すのは、Clock Source メニューで水晶を選び（`clocksrc=crystal`。V208 は既定）、起動時に水晶が立ったときだけです。立たなければ同じ CPU Clock を HSI で作るので、水晶の無い板ではどちらを選んでも HSI と表示します。
- `getFlashChipSize()`・`getRamChipSize()` は、最初に呼んだときに実機で測ります。Part Number から引いた値ではありません。ビルドがリンクした量より多く持つ石（小さい Part Number や ANY を選んだとき）は、ここに石の大きさが出ます。
- `getSketchSize()`・`getFreeSketchSpace()` はリンクしたプログラムと選択した Flash 領域の情報、`getRamSize()` はビルドがリンクした RAM です。空き領域が設定保存用に確保されるわけではありません。
- `getFreeHeap()` は空きヒープの合計、`getMaxAllocHeap()` は今 1 回の `malloc()` で取れる最大の塊です。空きが分かれていると合計より小さくなります。`getMinFreeHeap()` は起動してからの最小の空きヒープです（少なめに出ます）。`getFreeStack()` は今動いている所から下に残るスタックです。
- `CH32RV_HAS_UNIQUE_ID` がある場合（今はすべての系列）は `getUniqueId()` を上位・下位の順で、ゼロ埋めなしの 16 進数として表示します。MAC アドレスや秘密情報としては扱いません。

値はそのビルド・チップの情報なので、別の基板の仕様値として扱わないでください。それぞれの値の意味は[メモリと容量](../../../../../docs/guide/memory.ja.md)にあります。

## 実行前の準備

ボードと正確な Part Number を選び、スケッチの端子を回路図と照合します。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。I/O 電圧を合わせてください。基板の USB 端子だけでこの UART が見えるとは限りません。

生成された `sketch.yaml` にビルド profile があります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)も参照してください。
