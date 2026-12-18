# ch32fun との大きさの比較

[English](size-vs-ch32fun.md)

「ch32fun へ逃げられない軽さ」（[ADR-0016](../adr/0016-execution-model.ja.md) の理由）の物差しです。
互換は目標にしません。Arduino から入った人が「重いから ch32fun にしよう」と思わない差に保てているかを見ます。

## 測り方

- ch32fun は cnlohr/ch32fun の a800cbd。`examples/blink` と、`SystemInit()` だけの空の `main()`。
  `make TARGET_MCU=<MCU> PREFIX=riscv-none-elf <name>.elf`。ch32fun が勧める上流の GCC（xPack GCC 14.3.0-1）でビルドした。
- このコアは同じ動作の Arduino スケッチを既定のメニューでビルドする。空の `setup()` / `loop()` と、同じ 4 端子（PD0・PD4・PD6・PC0）を
  250 ms ごとに切り替える Blink。道具は ch32rv-toolchain 23.1.8-1（clang、`-Oz`、LTO）。
- Flash は `.vector`・`.text`・`.rodata`・`.data` の和、RAM は `.data` と `.bss` の和。stack の予約は含まない。

| | ch32fun | このコア | 差 |
|---|---:|---:|---:|
| 空、CH32V003 | 544 B / 0 B | 812 B / 16 B | +268 B / +16 B |
| 空、CH32X035 | 572 B / 0 B | 836 B / 16 B | +264 B / +16 B |
| Blink（4 端子）、CH32V003 | 692 B / 0 B | 1064 B / 16 B | +372 B / +16 B |

V003 の 16 KB に対して、Blink の差は 2.3 % です。

## 差の中身（空のスケッチ、CH32V003）

| 部分 | 大きさ | 中身 |
|---|---:|---|
| 割り込みの表（`.vector`） | 156 B | 石の全部の割り込みの入口 |
| 起動（`handle_reset`） | 約 170 B | `.data` の転送、`.bss` の消去、C++ のコンストラクタ |
| `SystemInit()` | 258 B | RCC を既知の状態へ戻し、クロックの分周を変える前にフラッシュの待ちを上げる（下げるのは後） |
| `SysTick_Handler` | 186 B | `millis()` の 1 ms ごとの割り込み。割り込みが遅れた分の ms を取り戻し、デバッガがクロックを書き換えたら `SystemInit()` をやり直す |
| `main` | 34 B | `setup()` と `loop()` の呼び出し |
| RAM | 16 B | `millis()` の数、SysTick の基準の値、tick のフック、`SystemInit()` の印 |

ch32fun の `Delay_Ms()` は CPU を回して待つだけで時刻を持たず、`funDigitalWrite()` はレジスタへ直接書くマクロです。Blink で増える
252 B は、端子の番号から port と bit を引いて範囲を確かめる `pinMode()` / `digitalWrite()` と、`millis()` で待つ `delay()` の分です。

どれも Arduino の API（`millis()`、端子の番号、C++）か、デバッガ接続時の復帰の分で、使わない機能の固定費ではありません。
システムの登録の仕組み（ADR-0016）、CH32RVSyncKit、CH32RVTaskKit は、使わなければこの数字に入りません。
