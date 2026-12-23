# メモリと容量

[English](memory.md)

flash と RAM の大きさは、3 つの面から見ます。

- **石が持つ量:** 実機で測ります。Part Number から引いた値ではありません。
- **ビルドがリンクした量:** 選んだ Part Number（ANY はその系列でいちばん小さい品）と、メニュー Flash / RAM Split で決まります。
  スケッチが使えるのはこの範囲です。
- **使っている量:** スケッチ、グローバル変数、ヒープ、スタックです。

どれも `CH32RV`（`#include <CH32RV.h>`）の関数で取れます。例 [SystemInfo](../../libraries/CH32RV/examples/06.System/SystemInfo/README.ja.md)
が全部を表示します。

## 一覧

| 関数・定数 | 値 | 決まり方 | flash の費用 |
|---|---|---|---|
| `getFlashChipSize()` | 石が持つ code flash | 実機で測る（最初の 1 回、読むだけ、6 ms 未満） | 約 250 B |
| `getSketchSize()` | スケッチが使う flash（コード、定数、`.data` の初期値） | リンク | 小 |
| `getFreeSketchSpace()` | リンクした flash の残り | リンク | 小 |
| `getRamChipSize()` | 石が持つ SRAM | 実機で測る（最初の 1 回、10 µs 未満）。CH32H41x は 896 KiB | 約 210 B（H41x は 8 B） |
| `getRamSize()` | リンクした RAM | リンク | 12 B |
| `getHeapSize()` | ヒープの大きさ（グローバル変数の後ろからスタックの確保の下まで） | リンク | 小 |
| `getFreeHeap()` | 空きヒープの合計 | 実行時 | 約 170〜250 B |
| `getMaxAllocHeap()` | 今 1 回の `malloc()` で取れる最大の塊 | 実行時 | 約 190 B |
| `getStackSize()` | スタックの確保（メニュー Stack Size） | リンク | 小 |
| `getFreeStack()` | 今の位置から下に残るスタック | 実行時 | 20 B |
| `getMinFreeStack()` | 起動してから、いちばん深く使ったときの残り | 実行時（メニュー Stack Check が On のときだけ。Off では 0） | — |
| `CH32RV_FLASH_SIZE` | IDE が上限として調べる flash のバイト数 | ビルドの定義 | 0 |
| `CH32RV_RAM_SIZE` | IDE が上限として調べる RAM のバイト数 | ビルドの定義 | 0 |
| `CH32RV_FLASH_FAR_SIZE` | zero-wait の外の flash（[フラッシュへの保存](flash-store.ja.md)）。無い系列は 0 | ビルドの定義 | 0 |

費用は、その関数を呼んだときだけ増えます。呼ばなければ 0 B です。

## 石が持つ量の測り方

### flash

`getFlashChipSize()` は、スケッチの後ろから消去の単位ごとに上へ読み、石が終わりを示す所で止まります。

石は flash の終わりの先で、次のどれかになります。

- 読むと例外になる（ほとんどの系列）
- flash の先頭がもう一度読める（V103）
- 直前に読んだ値が返る（H417）

写しとこだまは、たまたま同じ値が並んだ flash と取り違えないよう、範囲をそっくり比べてから決めます。

### RAM

`getRamChipSize()` は、リンクした RAM の終わりから 1 KiB ごとに上へ読みます。それから 1 語を書いて読み直し、
すぐ元に戻します（その間は割り込みを止めます）。止まるのは次の所です。

- 読むか書くと例外になる
- 書いたものが消える（V103）
- RAM の先頭の語が変わる（先頭の写し）

書いた語は戻すので、リンクしていない RAM や先頭の写しに当たっても、中身は変わりません。

CH32H41x は測らず、系列で同じ 896 KiB を返します（下の「CH32H41x」）。

### 例外の処理

測る関数（`getFlashChipSize()`・`getRamChipSize()`）を呼ぶスケッチには、範囲の外を読んだときの例外を受ける処理が付きます。
それ以外の例外は、いつもどおりの処理（メニュー Stack Check が On ならそのリセット）に渡します。

このためその場合は、スケッチが自分で `HardFault_Handler` を定義できません。

## リンクした量と Part Number

スケッチが使えるのは、ビルドがリンクした範囲だけです。

- **リンクした量が石より少ない場合:** 小さい Part Number や ANY を選んだときです。スケッチは動き、
  `getFlashChipSize()`・`getRamChipSize()` には石の大きさが出ます。石の全部を使うには、正しい Part Number を選びます。
- **リンクした量が石より多い場合:** スケッチは、範囲の外に置かれたものに触れた所で止まります。書き込みの道具（ch32rv）は、
  石の flash や RAM より大きくリンクした像を、書く前に断ります。

### Flash / RAM Split（V303・V307・V317・V203RB・V208・V407・V467）

この系列は、flash と RAM の分け方をメニュー Flash / RAM Split で選びます。石の分け方は option bytes が決めます。

スケッチは起動時に option bytes を調べます。メニューと違えば書き換えて、リセットし直します。このため、メニューを変えて書いた
スケッチは、石の分け方もそのメニューに合わせます。`getRamChipSize()` は、そのときの石の分け方での大きさを返します。
石がその分け方を持たないとき（新しいロットだけの 128 KB + 192 KB など）や、読み出し保護がかかっているときは、スケッチを
始めずに止まります。

## CH32H41x

CH32H415・H416・H417 は、同じ 896 KiB の SRAM を 3 つに分けて持ちます。

| 領域 | 番地 | 大きさ |
|---|---|---|
| ITCM | 0x200A0000 | 128 KiB |
| DTCM | 0x200C0000 | 256 KiB |
| 共有の SRAM | 0x20100000 | 512 KiB |

ITCM の下は例外になります。共有の SRAM の上は、共有の SRAM の写しです。キャッシュがあるので 1 語の書いて読むでは写しと
分からないので、測らずに 896 KiB を返します。

リンクの仕方は、メニュー CPU Core で変わります。

- **V5F（既定）:** コードを ITCM（入らない分は共有の SRAM）、データとスタックを DTCM、ヒープを共有の SRAM に置きます。`getRamSize()` は 3 つの合計
  （896 KiB）です。
- **V3F:** すべてを共有の SRAM に置きます。`getRamSize()` は 512 KiB です。

`CH32RV_FLASH_SIZE`・`CH32RV_RAM_SIZE` はどちらも 512 KiB です。H41x はコードを flash から RAM に写して動かします。
ビルドの後に IDE が示す上限は、リンカが決めた値です。プログラムは像を置く flash の範囲（V3F では共有の SRAM の 512 KiB まで）、
グローバル変数は V5F で DTCM の 256 KiB、V3F で共有の SRAM の 512 KiB です。

### App Start（WeAct Logic Analyzer V2）

WeAct Logic Analyzer V2 のボードは、flash の先頭に WeAct の IAP を残し、IAP が 3 つのスロットのどれかへ飛びます。
このボードのメニュー App Start で、像をリンクするスロットを選びます。汎用の CH32H415 / H416 / H417 のボードにこのメニューは無く、
像は 0x08000000 から始まり、flash の全部を使います。

| 項目 | 番地 | 像に使える大きさ |
|---|---|---|
| Slot 0 | 0x08006000 | 304 KB |
| Slot 1 | 0x08052000 | 304 KB |
| Slot 2（既定） | 0x0809E000 | 304 KB |

- 304 KB を超える像はリンクで止まります。IDE が示す上限も 304 KB になります。
- `CH32RV_FLASH_STORE` はその範囲の終わりに置かれます。`Update`・USB の DFU・UF2 も、その範囲の中に一時置きして入れ替えます。前にある IAP には触りません。
- 各スロットに入っているもの: [サポート状況](../reference/support-status.ja.md)。

## ヒープとスタック

```
RAM の下 [ グローバル変数 ][ ヒープ → … 空き … ][ スタックの確保（Stack Size）]  RAM の上
```

確保を超えたスタックがどうなるか、Stack Check で見張る方法は、[スケッチの組み立て方](sketch-guide.ja.md) の 6 にあります。

- **`getFreeHeap()` と `getMaxAllocHeap()`:** `free()` で返した塊は、間に使っている塊があると 1 つにまとまりません。
  そのため 1 回で取れる量（`getMaxAllocHeap()`）は、合計（`getFreeHeap()`）より小さくなることがあります。
- **`getMaxAllocHeap()` の値:** C ライブラリ（picolibc）の `malloc()` と同じ規則で、確保せずに求めます。
  この値の `malloc()` は通り、1 バイト多いと失敗します。
  - 例外: TLS の接続を始める間（NetworkClientSecure）は、ヒープをスタックから離して確保します。
    その間の値は、`malloc()` の中のスタックの深さの分だけ（数十バイト）多めに出ます。
- **`getFreeStack()`:** 呼んだ所から下に残るスタックです。深い関数の中で呼ぶと小さく出ます。起動してからいちばん深く
  使ったときの残りは `getMinFreeStack()` です（メニュー Stack Check が On のとき）。
