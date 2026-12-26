# printf と浮動小数

[English](printf-float.md)

小数と `printf()` の使い方、小さい石での大きさ、ツールメニューの選び方です。

## まとめ

- `Serial.print(1.5)`、`Serial.printf("%.2f", v)`、`Serial.parseFloat()` は、既定のままで動きます。
- **既定では、小数は float（有効数字 7 桁ほど）で計算します。** `double` と書いた変数だけが double です。AVR の Arduino と同じ精度で、CH32 の多くの系列では、double にするとスケッチが数 KB 大きくなります。
- 変えたいときは、ツール → Floating Point を選びます。

| したいこと | Floating Point |
|---|---|
| ふつうに使う | Float, printf %f（既定） |
| 小数を使わず、`printf()` で整数だけを出す。1 KB でも小さくしたい | Float |
| GPS の緯度経度、小さな値を何万回も足す計算、ESP32 と同じ結果 | Double, printf %f |
| `%e`、`%g` で出す | Double, libc printf %f %e %g |
| `sscanf("%f")` で小数を読む | 「libc scanf %f」の付いた項目。`Serial.parseFloat()` で済むなら、その方が小さい |

## Floating Point のメニュー

| 項目の id | 計算 | printf の `%f` | scanf の `%f` |
|---|---|---|---|
| **`float_printf`（既定）** | float | 出る | 読まない |
| `float` | float | 出ない | 読まない |
| `double` | double | 出ない | 読まない |
| `double_printf` | double | 出る | 読まない |
| `double_libc_printf` | double | 出る。`%e`、`%g` も | 読まない |
| `double_libc_scanf` | double | 出ない | 読む |
| `double_printf_scanf` | double | 出る | 読む |
| `float_printf_scanf` | float | 出る | 読む |
| `double_libc_printf_scanf` | double | 出る。`%e`、`%g` も | 読む |

- 「出ない」項目では、`%.2f` と書いた所が `%.2f` のまま出ます。
- `Serial.print(float)`、`String(float)`、`dtostrf()` は、どの項目でも使えます。
- 「libc」の付いた項目は、5〜9 KB 大きくなります。V003（16 KB）では、入らないことがあります。

### 計算が float のとき

- `3.3` のような定数も float です。double の正確な値が要る所では、`(double)3.14159265358979L` のように `L` を付けて書きます。
- `double` と書いた変数の計算は、double のままです。その計算を使うと、V003 で最大約 3.7 KB 増えます。
- 小数を表示するだけなら、計算の部品は入りません。

## parseFloat のメニュー

`Serial.parseFloat()` が、読んだ数字から float を作るときの計算です。ふつうは既定の `auto` のままで使います。

| 項目の id | 正しさ | 大きさ |
|---|---|---|
| **`auto`（既定）** | Float の項目では `int`、Double の項目では `double` と同じ | |
| `int` | 11 桁までの数字なら、いちばん近い float になる | 中くらい |
| `float` | 8 回に 1 回ほど、最後の 1 ビットがずれる | いちばん小さい |
| `double` | いつも、いちばん近い float になる | double を使っていないスケッチでは大きい |

## printf が扱う書式

| | 使えるもの |
|---|---|
| 変換 | `d i u o x X c s p %`、`%f %F`（メニューで出す項目のとき） |
| フラグ | `-` `0` `+` 空白 `#` |
| 幅と精度 | 数字か `*`。`%.5d` は 5 桁になるまで 0 を付け、`%.3s` は 3 文字まで、`%.2f` は小数点以下 2 桁 |
| 長さ | `hh h l ll j z t`。`%lld` などの 64 ビットも出る |

- `%e`、`%g`、`%a`、`%n`、`%Lf` は、書いたとおりの文字で出ます。後の引数はずれません。
- `Serial.printf()` に長さの上限はありません。1 行を貯めずに、少しずつ送ります。
- `printf()`、`puts()`、`putchar()`、`std::cout` の出る先は `Serial` です。ほかへ変えるには、そのオブジェクトの `setDebugOutput(true)` を呼びます。
- 1 回の `printf()` で、スタックを 240〜340 バイト使います。

### C の printf との違い

- **ちょうど半分の値の丸め:** このコアは切り上げます。`123456.78125` を `%.4f` で出すと、C は `.7812`、このコアは `.7813` です。
- **大きすぎる値:** 絶対値が 4294967040 を超える小数は、`ovf` と出ます。`Serial.print()` と同じです。

## 時刻の関数

`time()`、`localtime()`、`gmtime()`、`mktime()`、`strftime()` は、C の標準どおりに使えます。時計の合わせ方は [低消費電力と時刻](low-power-and-time.ja.md) にあります。

- `setenv("TZ", ...)` で時間帯を変えた後は、`tzset()` を呼びます。`configTzTime()` を使えば要りません。

## 大きさの目安

V003 で、機能を足していったときの flash（バイト）です。

| スケッチ | `float_printf`（既定） | `float` | `double` |
|---|---|---|---|
| `Serial.begin()` だけ | 2056 | 2056 | 2056 |
| ＋ 整数を `Serial.printf()` | 4808 | 3788 | 3788 |
| ＋ `analogRead() * 3.3 / 1023` を `Serial.println()` | 6908 | 6472 | 8684 |
| ＋ `Serial.printf("%.2f")` | 6924 | 6520（`%.2f` のまま） | 8924（`%.2f` のまま） |

`printf()` そのものが約 1.7 KB なので、いちばん小さくするなら `Serial.print()` を使います。ほかの小さくする方法は [スケッチを小さくする](small-sketch.ja.md)、
仕組みと系列ごとの測定は [printf と浮動小数の実装](../dev/printf-float-internals.ja.md) にあります。
