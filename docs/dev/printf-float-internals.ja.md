# printf と浮動小数の実装

[English](printf-float-internals.md)

使い方とメニューの選び方は [printf と浮動小数](../guide/printf-float.ja.md) にあります。ここには、部品ごとの大きさ、既定の選び方の理由、系列ごとの測定をまとめます。

書式化は `cores/arduino/ch32rv_format.c`、parseFloat の計算は `cores/arduino/internal/ch32rv_parse_float.h` です。

- 計算が float の項目では `-fsingle-precision-constant` でビルドします。
- FPU の無い系列では、小数の表示の計算を、float の値のビットに対する整数の計算で行います。丸めは float の計算と同じで、出力は 1 文字も変わりません。
- picolibc の printf の項目（`double_libc_printf`、`double_libc_printf_scanf`）では、printf の系統が picolibc の書式化に戻ります。
- 「%f なし」の項目の scanf は、picolibc の整数だけの版です。

## 大きさを決めるもの

スケッチの大きさは、次の部品のどれが入るかで、ほぼ決まります（ch32rv-toolchain 23.1.8-3）。

| 部品 | 中身 | 大きさ | 入る条件 |
|---|---|---|---|
| soft-double | double の演算をソフトで行う関数（compiler-rt） | V003 で全部入ると約 4 KB（足し算 1,148 B、掛け算 950 B、割り算 1,382 B、比較、変換）。使う演算の分だけ | Double の選択肢で小数を使う（`* 3.3` や `print(float)` だけでも）。parseFloat を double で計算する。`double` と書いた変数を使う |
| soft-float | float の演算をソフトで行う関数（compiler-rt） | 使う演算の分だけ（V30x・X3x5・H41x は FPU） | Float の選択肢で小数を計算する（表示だけなら入らない） |
| printf の `%f` | printf の中の小数の処理 | Float で約 0.9〜1.0 KB、Double で約 4.2〜4.8 KB（V003 / X035 / V307。小数を使っていなくても、これだけ） | `%f` ありの選択肢で printf を使う |
| parseFloat の整数の計算（`int`） | 64 bit の割り算 | `float` の計算より 0.1 / 0.1 / 0.7 KB 多い（V003 / X035 / V307） | parseFloat を整数で計算する |

float と double の変換（`__extendsfdf2`、`__truncdfsf2`）、先頭と末尾の 0 のビットを数える関数（`__clzsi2`、`__ctzsi2`）、
32 bit の割り算（`ch32rv_div.S`、割り算の命令のない V00x）はコアのものを使います。compiler-rt のものより小さく
（rv32ec で、変換 98 B と 190 B に対して 210 B と 332 B、clz 78 B に対して 104 B、割り算 4 つで 146 B に対して 684 B）、
結果は同じです（NaN は RISC-V の命令と同じ形にそろえる）。引き算は compiler-rt のもの（足し算を呼ぶだけ）です。

## 既定（`float_printf`）にした理由

- **小数を使わず printf も使わないスケッチ**は、どの選択肢でも同じ大きさです。V003 で一番小さくするなら、この書き方にします。
- **小数を使うスケッチ**は、Float なら soft-double（V003 で最大約 4 KB）が入りません。`%f` を足しても数十 B です。
- **損をするのは、小数を使わずに printf を使うスケッチだけ**です（V003 で +1.0 KB、X035 で +0.9 KB、V307 で +1.0 KB）。16 KB の部品では、printf はもともと贅沢なので、`%f` も書けるほうが混乱が少ないと判断しました。
  - これを省くには、`Float (32-bit)` の選択肢（`float`）を選びます。
- **Double が要るとき**は、`double` か `double_printf` を選びます。GPS の緯度経度（float では 0.5 m ほどの誤差）や、小さな値を何万回も足す計算です。ARM や ESP32 の Arduino と同じ結果がほしいときも同様です。

## 並び順

どちらのメニューも、既定を先頭に置きます。Floating Point の残りは、入る部品の少ない順です。

1. `float_printf`（既定）
2. `float`（soft-float だけ）
3. `double`（小数を使うと soft-double）
4. `double_printf`（printf を使うと soft-double）
5. picolibc の `double_libc_printf`、`double_libc_scanf`、`double_printf_scanf`、`float_printf_scanf`、`double_libc_printf_scanf`（+5〜11 KB）

picolibc の項目の大きさは、`sscanf("%f")` と `snprintf("%f %e %g")` を 1 回ずつ使うスケッチで、
`double` より増える分です。

| 項目 | X035 | V003 |
| --- | ---: | ---: |
| `double_libc_printf` | +5.8 KB | +6.7 KB |
| `double_libc_scanf` | +5.0 KB | +5.8 KB |
| `double_printf_scanf` | +9.1 KB | +10.4 KB |
| `float_printf_scanf` | +5.9 KB | +6.9 KB |
| `double_libc_printf_scanf` | +9.2 KB | +10.7 KB |

V003（16,384 B）では、このスケッチだけで `double_printf_scanf` が 16,088 B、`double_libc_printf_scanf` が 16,296 B になります。

## 大きさの実測（スケッチ全体の flash、ch32rv-toolchain 23.1.8-3）

| スケッチ | 系列 | `double` | `double_printf` | `float` | `float_printf` |
|---|---|---|---|---|---|
| `Serial.printf` で整数 | V003 | 3704 | 8536 | 3704 | 4728 |
| | X035 | 4168 | 8360 | 4168 | 5096 |
| | V307 | 4888 | 9112 | 4888 | 5832 |
| アナログ値を float にして `Serial.print` | V003 | 6984 | 6984 | 4760 | 4760 |
| | X035 | 7048 | 7048 | 5000 | 5000 |
| | V307 | 6344 | 6344 | 3912 | 3912 |
| `printf()` で整数 | V003 | 3752 | 8552 | 3752 | 4808 |
| `snprintf` で整数 | V003 | 3864 | 8648 | 3864 | 4888 |
| `String(float)` | V003 | 7688 | 7688 | 5432 | 5432 |
| | X035 | 8024 | 8024 | 5944 | 5944 |

- **`%f` を有効にする費用**：printf の書式化の中に `%f` の処理があると、`%f` を書かなくても、浮動小数の計算の処理がつながります。
  - double のとき：約 4.2〜4.8 KB
  - float のとき：約 0.9〜1.0 KB（float の計算を整数で行うため）。単精度の FPU のある V307 も同じくらい
- スケッチがもともと浮動小数を表示していれば、その処理はすでに入っているので、増えるのは数百 B です。
- **小数を表示するスケッチは、float にすると約 2.0〜2.4 KB 小さくなります**（V003、X035、V307）。
- **定数と `printFloat` の片方だけを float にすると、逆に大きくなります**（float と double の両方の処理が入るため）。そのため、メニューでまとめて切り替える作りにしています。

## parseFloat の計算

`Serial.parseFloat()` などの `Stream::parseFloat()` は、読んだ数字から float を作ります。その計算を、parseFloat のメニューで 3 通りから選べます（既定の `auto` は、Float の項目で `int`、Double の項目で `double`）。正しさを取るか、大きさを取るかの選択です。

| parseFloat | 結果 | 引き込む処理 |
|---|---|---|
| `double` | どの入力でも、いちばん近い float（上流の Arduino と同じ） | double の計算 |
| `int` 整数 | 有効数字 11 桁までの入力なら、いちばん近い float | 64 bit の整数の割り算 |
| `float` | 8 つに 1 つほどの入力で、最後の 1 ビットがずれる | float の計算だけ |

- `int` で 12 桁以上の入力が 1 ビットずれるのは、値が 2 つの float のちょうど中間に、11 桁目より細かいところまで近いときだけです。
- どの選択肢でも double の `0.1` を使います。

### 大きさ（スケッチ全体、ch32rv-toolchain 23.1.8-3）

| スケッチ（Floating Point ＋ parseFloat） | 系列 | `double`＋`double` | `double`＋`int` | `double`＋`float` | `float`＋`double` | `float`＋`int` | `float`＋`float` |
|---|---|---|---|---|---|---|---|
| `parseFloat` の値を `Serial.println(v, 6)` | V003 | 6184 | 7528 | 7576 | 6056 | 5208 | 5112 |
| | X035 | 6376 | 7496 | 7592 | 6248 | 5416 | 5336 |
| | V307 | 7144 | 7544 | 6968 | 6792 | 5160 | 4424 |
| `parseFloat` の値を 1000 倍して整数で表示 | V003 | 5992 | 4552 | 4456 | 5992 | 4552 | 4456 |
| | X035 | 6152 | 4744 | 4696 | 6152 | 4744 | 4696 |
| | V307 | 6296 | 4664 | 3960 | 6296 | 4664 | 3960 |

- **double の計算がすでに入っているスケッチ**（Double の選択肢で float を表示するもの）では、FPU の無い石で `double` がいちばん小さくなります。
- **それ以外**では、`int` と `float` が 0.8〜2.4 KB 小さくなります。

## printf の作り

- `%lld`、`%llu`、`%llx` などの 64 bit は、実行時のルーチンの 64 bit の割り算を使わずに、32 bit の割り算で 16 bit ずつ出します。printf を使うスケッチは、使わなくても V003 で約 50 B 増えます（X035 は約 25 B）。
- そのかわり、printf の数字は 1 桁ごとに割り算が 4 回になります。`Serial.print(int)` は別の処理なので変わりません。
- **picolibc の中から呼ばれる printf**：picolibc の関数が `snprintf` などを呼ぶと、コアの定義が先に見つかるので、コアの書式化で動きます。
  - コアの名前と picolibc の名前がぶつかって、リンクに失敗することはありません。
- **出力のしかた**：行を一時領域に組み立てずに、出力先へ少しずつ書きます。ヒープも使いません。
- **`printf()`、`puts()`、`putchar()`**：picolibc の FILE を通さず、すぐに標準出力の先（`Serial` など）へ書きます。
  - この 3 つを混ぜても、順番どおりに出ます。
  - `fputs()`、`fwrite()`、`fprintf()` で `stdout` に書くものは picolibc の FILE を通りますが、バッファを持たず 1 文字ずつすぐに書くので、混ぜても順番は入れ替わりません（`cores/arduino/ch32rv_stdio_file.c`）。
- **picolibc の選択肢では**、printf の系統は picolibc のものに戻ります。

## 時刻の関数

`strftime()`、`gmtime_r()`、`gmtime()`、`localtime_r()`、`localtime()`、`tzset()` は、コアのものを使います（`cores/arduino/ch32rv_strftime.c`、`ch32rv_gmtime.c`、`ch32rv_localtime.c`、`ch32rv_tzset.c`）。`mktime()` もコアのものです（`ch32rv_mktime.c`）。出す文字と結果は newlib 4.5 と同じです。`time()`、`ctime()` などは picolibc のものです。

picolibc のものと比べると、コアのものはどれも小さくなります（flash、ch32rv-toolchain 23.1.5-2）。

| スケッチ（Float + printf %f） | 系列 | picolibc | コア |
|---|---|---|---|
| `gmtime_r()` の結果を `Serial.print` | V003 | 5160 | 3876 |
| | X035 | 4976 | 3684 |
| `gmtime_r()` と `strftime("%F %T %s")` | V003 | 入らない（4.2 KB 超える） | 10684 |
| | X035 | 19552 | 10176 |
| `setenv("TZ")`、`tzset()`、`localtime_r()`、`strftime("%F %T %Z %z")` | V003 | 入らない（5.8 KB 超える） | 14672 |
| | X035 | 21156 | 14120 |
| `mktime()` | V003 | 9148 | 6516 |

newlib との違いは次の 2 つだけです。

- **`strftime()` の `%s`、`%z`、`%Z`**：`tzset()` を呼びません。最後に `tzset()`、`configTzTime()`、`localtime_r()` のどれかで読んだ時間帯を使います。`setenv("TZ", ...)` だけで変えた TZ は、次の `tzset()` のあとから使われます。
- **`strftime()` の大きさ 0**：何も書かずに 0 を返します（newlib は、渡した領域の外に書いていました）。

`tzset()` は、前回読んだ TZ の文字列をハッシュ（32 bit）で覚えていて、同じなら読み直しません（newlib は、ヒープに写しを取って比べていました）。

`gmtime_r()` は、newlib と同じく、日数を 32 bit で数えます。紀元から約 580 万年より先では、日数がひと回りします。
