# Flash 使用量の調べ方

[English](flash-size.md)

スケッチが大きくなった原因を、ビルドの結果から見つける手順です。設定や書き方ごとの効き目は [スケッチを小さくする](small-sketch.ja.md) にあります。先にそちらの設定を試し、それでも足りないときに使います。

## 大きくなりやすいもの

- **小数を double で計算する。** 計算の部品が最大約 3.7 KB 入ります（[printf と浮動小数](printf-float.ja.md)）。
- **`printf()` と `Serial.print()` の両方を使う。** 書式化の処理が 2 つ入ります。どちらかにそろえます。
- **C++ の `<iostream>`、`<sstream>`。** 使うと約 80 KB 増えます（H41x の V5F では約 110 KB）。flash が 64 KB 以下の石には入りません。
- **使っていない通信の機能。** ライブラリのオブジェクトを宣言して `begin()` を呼ぶと、その機能の全部が入ります。

`String` は flash より先に、RAM が足りなくなることが多いものです。

`F()` と `PROGMEM` は書いてもかまいませんが、大きさは変わりません。CH32 では、文字列は初めから flash に置かれ、RAM を使いません。

## 1. ビルドの結果を残す

```sh
arduino-cli compile \
  --fqbn ch32-riscv-ug:ch32rv:CH32V003:part=ANY \
  --build-path /tmp/ch32rv-build \
  <sketch>
```

`/tmp/ch32rv-build` に、`<sketch>.ino.elf` と `<sketch>.ino.map` ができます。

次の `llvm-size` と `llvm-nm` は、ボードマネージャが入れたツールチェーンの中にあります（Linux では `~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv-toolchain/<版>/bin/`）。

## 2. 何が大きいかを見る

全体の内訳です。

```sh
llvm-size -A /tmp/ch32rv-build/<sketch>.ino.elf
```

`.text` が関数、`.rodata` が文字列と表、`.data` と `.bss` が変数（RAM）です。

大きい関数と変数から順に並べます。

```sh
llvm-nm --size-sort -S -r --radix=d /tmp/ch32rv-build/<sketch>.ino.elf | head -30
```

知らない名前は、たいてい次のどれかです。

| 名前 | 正体 |
|---|---|
| `__adddf3`、`__muldf3`、`__divdf3` | double の足し算、掛け算、割り算 |
| `__addsf3`、`__mulsf3`、`__divsf3` | float の足し算、掛け算、割り算（FPU の無い石） |
| `__udivdi3`、`__divdi3` | 64 ビットの割り算 |
| `ch32rv_vformat` など `ch32rv_` で始まるもの | コアの処理（この例は `printf()` の書式化） |
| `malloc`、`free` | `String`、`new`、ライブラリの動的な確保 |

## 3. なぜ入ったかを見る

どこから呼ばれてその部品が入ったかを、リンカーに書き出させます。

```sh
arduino-cli compile --fqbn … --build-path /tmp/ch32rv-build \
  --build-property "compiler.c.elf.extra_flags=-Wl,--why-extract=/tmp/why.txt" <sketch>
```

```text
reference                       extracted                                         symbol
.../<sketch>.ino.elf.lto.o      .../libclang_rt.builtins.a(adddf3.c.obj)          __adddf3
```

この行は、スケッチ（`.lto.o`）が double の足し算を使ったことを示します。小数の計算に、`double` と書いた変数か、`L` の付いた定数が混ざっていないかを探します。

map のファイルは、置かれた番地、大きさ（16 進）、どこから来たかの表です。使われずに消えたものは出ません。map に無い処理をスケッチから消しても、小さくはなりません。

## 4. 減らす

1. 小数の計算を float にそろえる。表示だけなら、整数で持って小数点を付けて出す。
2. `printf()` か `Serial.print()` のどちらかにそろえる。
3. 使っていないライブラリの宣言を消す。
4. [スケッチを小さくする](small-sketch.ja.md) の、メニューの設定を試す。

`-Os` や `--gc-sections` などの指定を足す必要はありません。既定で、それより小さくなる設定です。
