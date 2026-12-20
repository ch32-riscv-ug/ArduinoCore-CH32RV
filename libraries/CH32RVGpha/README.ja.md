# CH32RVGpha

[English](README.md)

CH32H415 / H416 / H417 の画像用の DMA（GPHA、CH32H417RM の 44 章）を使います。画素の四角い範囲を、ハードが塗りつぶし、
画素の形式を変えながら写し、2 枚を合成します。

```cpp
#include <CH32RVGpha.h>
CH32RVGpha gpha;
CH32RVGpha::Surface screen{frame, CH32RVGphaFormat::Rgb565, 320};   // 画素、形式、1 行の画素数
gpha.fill(screen, 10, 20, 100, 50, 0xFF2040C0);               // x, y, 幅, 高さ, ARGB
gpha.copy(icon, 0, 0, screen, 40, 40, 32, 32);                // icon の (0, 0) から screen の (40, 40) へ 32 x 32
gpha.blend(sprite, 0, 0, screen, 40, 40, screen, 40, 40, 32, 32, 200);   // sprite を screen に重ねる（全体の α 200/255）
```

## API

| 関数 | 内容 |
|---|---|
| `fill(to, x, y, w, h, argb)` | `to` の四角を色 `0xAARRGGBB` で塗る |
| `copy(from, fx, fy, to, tx, ty, w, h)` | `from` の四角を `to` に写す。画素は `to` の形式に変換する |
| `blend(fg, fx, fy, bg, bx, by, to, tx, ty, w, h, alpha)` | `fg` を `bg` に重ねて `to` に書く。`fg` の α に `alpha / 255` を掛けた重み |
| `setPalette(argb, count, background)` | 索引の形式（L8 など）が引く色の表。`count` 色（1〜256）の `0xAARRGGBB`。前景（`copy()` の元、`blend()` の fg）か、`background` なら `blend()` の bg |
| `setLayerColor(rgb, background)` | A8・A4 の元が使う色（`0xRRGGBB`）。前景か、`background` なら `blend()` の bg |
| `bitsOf(format)` | 1 画素のビット数 |

### 待たずに動かす

```cpp
gpha.onDone(frameDrawn);                                       // 終わったら GPHA の割り込みの中で frameDrawn()
gpha.fillAsync(screen, 0, 0, 320, 240, 0xFF000000);            // すぐ戻る。その間 CPU は自由
while (gpha.busy()) { /* ほかの仕事 */ }                       // または gpha.wait()
```

| 関数 | 内容 |
|---|---|
| `fillAsync(...)` / `copyAsync(...)` / `blendAsync(...)` | 同じ 3 つを始めて、走らせたまま戻る。GPHA が受け取れば true |
| `busy()` / `wait()` | 動いているか（止めている間も）、終わるまで待つ（割り込みを止めた中からでも進める）。`wait()` は GPHA が断ったとき（CEIF）と、止めている間（すぐ戻る）は false |
| `onDone(cb)` | Async の呼び出しで始めた仕事が終わったら、GPHA の割り込みの中で `cb()`。関数か、小さくキャプチャするラムダ（CH32RVCallback）。`nullptr` で無し |
| `pause()` / `resume()` | 仕事をその場で止める・続ける（CTLR.SUSP）。仕事が無いか、すでにそうなら false |
| `abort()` | 仕事をやめる（書いた分はそのまま）。`onDone()` は呼ばない |

- 仕事の途中は、ほかの呼び出し（待つ形も）は false で断ります。終わるまで、バッファと `CH32RVGpha` のオブジェクトは
  そのままにしてください（オブジェクトのデストラクタは走っている仕事を止めます）。
- CPU が忙しくてもハードの速さは変わりません。240 x 160 の RGB565 の塗りつぶしはどちらも 386 µs で、その間の CPU の
  メモリの写しは約 12 % 遅くなります。

形式は ARGB8888・RGB888・RGB565・ARGB1555・ARGB4444（入出力）と、L8・AL44・AL88・L4・A8・A4（入力だけ）。L8・AL44・AL88・L4 の
索引の形式は、`setPalette()` で入れた色の表（CLUT）を引きます。A8・A4 は `setLayerColor()` の色に、画素の値を α として付けます。設定が正しくないとハードが断り（CEIF）、false を返します。GPHA の無い系列では、どれも false です。

## ハードの性質（CH32H417）

- 塗りつぶしの色のレジスタ（OCOLR）は、出力の形式に関係なく ARGB8888 で書きます（STM32 の DMA2D は出力の形式）。
- RGB565 への変換は上位のビットを残し、RGB565 からの展開は上位のビットを下に写します（RM の表のとおり）。
- 色の表は、GPHA 自身の読み込み（CMAR・CS・START）では入らず、CPU が 1 色ずつ書くと入りました（`setPalette()` はそうしています）。
- 合成は、正確な `(a * f + (255 - a) * b) / 255` より、チャネルごとに最大 3 小さくなります（不透明の白を黒に重ねて 0xFD）。

試験: selfapi の `test_gpha`（各モードを CPU の計算と比べる。Async の形を待つ形と比べ、160 x 120 の `fillAsync()` と `onDone()`、
`pause()` / `resume()`、`abort()`）。CPU Core が V5F と V3F の両方で。

## 例

- [GphaSpeed](examples/GphaSpeed/README.ja.md): 160 x 120 の画面の塗りつぶしと絵の写しを、GPHA と CPU で比べます。
