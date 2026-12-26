# スケッチを小さくする

[English](small-sketch.md)

CH32V003 のような 16 KB の石で、スケッチを収めるための選び方です。ツールメニューの設定、出力の経路、
コードの書き方の順に、効き目を数字で並べます。大きくなった原因を調べる手順は
[Flash 使用量の調べ方](flash-size.ja.md) にあります。

数字は、IDE がビルドの最後に出す flash / RAM のバイト数です（ch32rv-toolchain 23.1.8-3、Part Number は ANY）。
系列やほかのコードとの組み合わせで変わるので、目安として使ってください。

## 何もしないときの大きさ

| スケッチ | V003 | X035 |
|---|---|---|
| 空の `setup()` / `loop()` | 816 / 16 | 848 / 16 |
| Blink（`pinMode()`、`digitalWrite()`、`delay()`） | 928 / 16 | 1024 / 20 |
| `Serial.print()` で数を出す | 2120 / 196 | 2712 / 216 |

## ツールメニュー

### Optimize

既定の「Small (-Oz) with LTO」がほとんどの場合でいちばん小さくなります。

| 例 | 既定（-Oz, LTO） | -msave-restore | -Os | LTO なし |
|---|---|---|---|---|
| SerialPacketReceiver（V003） | 3000 | 3016（+0.5 %） | 3288（+10 %） | 6960（2.3 倍） |
| I2CScanner（V003） | 5480 | 5424（−1.0 %） | 5968（+9 %） | 8672（1.6 倍） |
| ButtonKeyboard（X035） | 19840 | 19392（−2.3 %） | 22656（+14 %） | 27280（1.4 倍） |
| ButtonKeyboard（V203） | 20224 | 19760（−2.3 %） | 22720（+12 %） | 28488（1.4 倍） |

- **-msave-restore**（「Smallest for large sketches」）: 関数の出入りでのレジスタの退避を共通の手続きに
  まとめます。5 KB くらいから 1〜2.5 % 小さくなりますが、関数の呼び出しが遅くなり、3 KB に満たないスケッチでは
  かえって少し大きくなります。あと少しで収まらないときに試すものです。
- **-Os / -O2 / -O3**: 速さのために大きくなります。
- **LTO なし**: 使わない部分を落とせないので、大きく増えます。小さくしたいときに選ぶものではありません。
  LTO の選択肢では、どこからも呼ばれない仮想関数も落とします（`-fvirtual-function-elimination`）。
  `Serial` を使っても、呼ばない `end()` や `peek()` は入りません。どの選択肢でも、同じ中身の関数は 1 つに
  まとめます（リンクの `--icf=safe`）。

### Floating Point と parseFloat

既定は「Float (32-bit) + printf %f」です。`Serial.print(float)` は、このメニューの Float と Double で
大きさが大きく変わります。

| スケッチ | Float, %f なし | Float + %f（既定） | Double + %f |
|---|---|---|---|
| `Serial.println(v, 2)`（V003） | 3688 | 3688 | 6296 |
| `Serial.printf("%.2f\n", v)`（V003） | 4552（%f は出ない） | 5576 | 9384 |

- `Serial.print(float)` は、%f の有無で変わりません（コアの固定小数点の処理を使う）。Double にすると
  double の計算を全部取り込むので、約 2.6 KB 増えます。
- printf の `%f` を使わないなら、「Float (32-bit)」（%f なし）で printf の分が約 1 KB 減ります。
- `Stream::parseFloat()` を使うなら、parseFloat のメニューの「Float」がいちばん小さくなります
  （8 回に 1 回、最後の桁が 1 つずれる）。

### 端子の割り当て（USART・I2C・SPI）

同じ種類の周辺を 1 つも使わなければ、Auto のままでも費用は 0 です。1 つでも使うと、ほかの Auto の
インスタンスは `setPins()` や端子つきの `begin()` の移り先として表が残ります。使わないものを
「Disabled」にすると、その分が消えます。

| 例 | 全部 Auto | 使わないものを Disabled |
|---|---|---|
| X035 で `Serial` だけ（USART2〜4 が使える石） | 2712 / 216 | 2408 / 196 |
| V203 で `Wire` だけ（I2C2） | 3816 / 156 | 3592 / 152 |
| V307 で `SPI` だけ（SPI2・SPI3） | 2920 / 68 | 2680 / 56 |

Disabled にすると、`Serial`、`Serial1` … の名前が詰まります（有効な USART を番号順に並べた名前のため）。

### Stack Size・Stack Check

Stack Size は RAM の予約で、flash は変わりません。RAM が 4 KB 以下の石では 384 B も選べます（V003 で、Serial の print・printf は約 280 B、SerialSoftUSB は約 340 B 使うので、余りは多くありません。Stack Check で確かめます）。大きなデータを
グローバル変数に置くスケッチは、予約を減らしたぶんをグローバル変数に回せます（ローカル変数を深く使うなら減らせません）。Stack Check（On）は、あふれを見張る処理のぶん flash が
増えます（`Serial` のスケッチで V003・X035 とも +256）。小さくしたいときは既定の Off のままにします。

## 出力の経路

デバッグの線を通す 3 つは、UART の `Serial` より RAM が少なくて済みます。どれもデバッガ（WCH-LinkE や OEP のプローブ）を
つないだまま使います。

| 経路 | V003 | X035 | 向き | 使える条件 |
|---|---|---|---|---|
| `Serial`（UART） | 2120 / 196 | 2712 / 216 | 双方向 | UART の端子 |
| `SerialSDI` | 2376 / 104 | 2408 / 104 | 石 → PC だけ | デバッガ |
| `SerialDMDATA` | 2472 / 156 | 2504 / 156 | 双方向 | デバッガ |
| `SerialDMSeq` | 2712 / 160 | 2664 / 160 | 双方向 | デバッガ。通し番号と CRC で欠けを見つける |

- **RAM がいちばん少ないのは `SerialSDI`** です（V003 で `Serial` より約 90 B 少ない）。返事を受け取る
  必要がなければ、これで足ります。
- flash はどれも同じくらいです（V003 では `Serial` がいちばん小さい）。デバッグの線を通す 3 つには、PC が読んでいなくてもスケッチを止めないための処理が
  入っています。UART と一緒に使うと、両方の分が入ります。
- デバッグの経路は、走っている石に接続するときにクロックが組み直されることがあり、V103 / V205 では
  レジスタが 1 つ壊れることがあります（[系列ごとの注意点](../reference/chip-caveats.ja.md)）。シリアルモニターは、
  モニターの既定の Auto で、スケッチが使う経路を全部一緒に読みます（[デバッグ出力](debug-output.ja.md)）。

## コードの書き方

`Serial` に数を出すスケッチ（V003 で 2120 B）と比べた増え方です。

| 書き方 | V003 | X035 | 増え方（V003） |
|---|---|---|---|
| `Serial.print("count "); Serial.println(n);` | 2120 | 2712 | 基準 |
| `Serial.printf("count %u\n", n);` | 4728 | 5096 | +2.6 KB |
| `String s = "count " + String(n); Serial.println(s);` | 3336 | 4168 | +1.2 KB と heap |
| `Serial.println(v, 2)`（`float v`） | 3688 | 4264 | +1.6 KB |
| `Serial.printf("%.2f\n", v)` | 5576 | 5944 | +3.5 KB |

- **`printf()` より `print()` / `println()`**: printf の書式の解釈だけで 2.6 KB です。printf を 1 か所でも
  使うと、この分が入ります。
- **`String` を避ける**: 連結のたびに heap を使い、RAM の少ない石では断片化も心配になります。`print()` を
  続けて呼べば、同じ出力になります。
- **`float` を避ける**: 浮動小数の計算と表示で 1.6 KB 増えます。値を 100 倍の整数で持ち、整数部と
  小数部を分けて出すと、浮動小数の部品が入りません。`double` はさらに大きくなります。
- **同じ機能は 1 つの書き方にそろえる**: `print()` と `printf()`、`float` と `double` を混ぜると、
  両方の部品が入ります。

## 測り方

自分のスケッチで確かめるときは、ビルドの成果物を残して `llvm-size` で見ます（手順は
[Flash 使用量の調べ方](flash-size.ja.md)）。メニューを変えて比べるときは、FQBN のオプションで渡せます。

```sh
arduino-cli compile -b ch32-riscv-ug:ch32rv:CH32V003:opt=oz_saverestore,float=float --build-path /tmp/b <sketch>
llvm-size -A /tmp/b/<sketch>.ino.elf
```
