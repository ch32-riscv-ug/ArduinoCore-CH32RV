# GDB デバッガ

[English](debugger.md)

`arduino-cli debug` と Arduino IDE 2 のデバッガで、ブレークポイント、ステップ実行、バックトレース、変数の読み書きができます。
WCH-Link と OEP プローブの両方で使えます。**別に入れるものはありません。**

## デバッグ用にビルドする

ふつうのビルドは小さくする最適化が強く、`loop()` にブレークポイントを置けず、変数も見えません。デバッグするときは、次のようにビルドし直します。

- **IDE 2:** スケッチ → デバッグ用に最適化 にチェックを入れて、書き込む
- **arduino-cli:** `compile --optimize-for-debug`

大きさは 1.4〜2.5 倍になります。Optimize のメニューより、こちらが優先します。flash に入らないときは、使うライブラリを減らして問題の所だけを試します。

## IDE 2 で使う

1. デバッグに使うプローブを 1 台だけつなぐ。
2. ツール → 書込装置（Programmer）で WCH-Link を選ぶ。OEP プローブでも同じ。
3. デバッグ用に最適化して書き込む。
4. スケッチ → デバッグを開始（虫の付いた再生ボタン）。行番号の左を押すと、ブレークポイントが付く。

**Peripherals（周辺機能）** の欄では、GPIO、USART、TIM、RCC などのレジスタを名前で見られ、書き換えることもできます。一覧は石の仲間ごとに 1 つなので、選んだ型番に無いものも並びます。

## arduino-cli で使う

```sh
arduino-cli compile --optimize-for-debug --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6 ./MySketch
arduino-cli debug --fqbn ch32-riscv-ug:ch32rv:CH32V203:part=CH32V203C8T6 \
  -P wch-link -p wchlink://<serial> ./MySketch
```

GDB のプロンプトが出たら、たとえば次のように使います。

```text
(gdb) monitor reset halt
(gdb) load
(gdb) break loop
(gdb) continue
```

つなぐだけでは、flash の中身は変わりません。`load` で書いたスケッチは、デバッグを終えた後も残ります。

## 知っておくこと

- **デバッグ中は、同じプローブで書き込みはできません。** 先にデバッグを終えます。
- **シリアルモニター** は、デバッグの前でも途中でも開けます。`wchlink://` では、デバッグ中は UART だけを読み、`SerialDMSeq` などの出力はデバッグが終わると出ます。デバッグ中にも読みたいときは、[Monitor Source](debug-output.ja.md#読むものを-1-つに決める) で `dmseq` などを選びます。
- **止めている間も `millis()` は進みます。** 長く止めた分（144 MHz で約 30 秒以上、48 MHz で約 89 秒以上）は、一部が数に入りません。
- **V003、V006、V103、V203C8 など、ハードウェアのブレークポイントが無い石** では、ブレークポイントを flash に書き込みます。書くのはプログラムを走らせる直前で、前に走らせたときから変わったときだけです。それでも flash の書き換えの回数（多くの系列で 1 万回）は使うので、長く続くデバッグでは、付けたり消したりを減らします。
- **変数が変わったときに止める機能（GDB の `watch`）は、CH32V407 / V467 と CH32H415 / H416 / H417 で使えます。** GDB のプロンプトで `watch turns` と打って走らせると、書き込みの後で止まり、前と後の値が出ます。読んだときに止めるなら `rwatch`、読み書きの両方なら `awatch` です。
  - ブレークポイントと合わせて 4 つまでです。DMA による書き込みでは止まりません。
  - 変数を含む 4 バイトをまとめて見張ります。すぐ隣の変数がひんぱんに書かれると、止まらなくてもスケッチが遅くなります。
  - H41x の V5F では、変数の先頭の番地から始まる読み書きだけで止まります。
  - ほかの石では、`Could not insert hardware watchpoint` と出て走り出しません。`delete` で外して、変数を書いている行に条件付きのブレークポイントを置きます（例: `break debug.ino:9 if turns == 5`）。
- **CH32H415 / H416 / H417 では、ツール → CPU Core で選んだコアだけをデバッグします。** 既定の V5F では、`setup1()` と `loop1()`（V3F で動く側）に置いたブレークポイントでは止まりません。V5F を止めている間も V3F は動き続けますが、`millis()` が進まないので、V3F の側の `delay()` は V5F を再開するまで終わりません。
- 休止（`deepSleep()` など）に入ると、接続が切れます。

## よくあるエラー

| 症状 | 確かめること |
|---|---|
| `Debugging not supported for board` | ボードに CH32 のものを選んでいるか |
| `Function "loop" not defined`、変数が `<optimized out>` | デバッグ用に最適化してビルドしたか |
| 終了コード 14 と、プローブの一覧 | プローブが 2 台以上つながっている。1 台にするか、arduino-cli の `-p` で選ぶ |
| 終了コード 13 と `a gdb session (ch32rv pid N) is debugging the target` | 同じプローブで前のデバッグが動いている。終わらせてからやり直す。残っていたら、その pid のプロセスを終わらせる |
| WCH-Link が開けない | WCH-LinkUtility など、ほかの道具が開いていないか |
| ブレークポイントで止まるが、行がずれている | 今のスケッチを書き込んだか（`load` したか） |

## ほかの道具から使う

GDB サーバーは同梱の ch32rv です。OpenOCD の引数で起動すると、OpenOCD と同じ形で GDB に応えるので、OpenOCD を前提にした道具からそのまま使えます。

| 起動するもの | GDB とのつなぎ方 |
|---|---|
| `arduino-cli debug`、VS Code の cppdbg など | 標準入出力（`-c "gdb_port pipe"`） |
| IDE 2（cortex-debug） | TCP（`-c "gdb_port N"`） |

- 起動の引数の最後に `-c init -c "reset halt"` を付けると、GDB がつながる前にリセットして止めるので、`setup()` の前から追えます。
- `monitor` のコマンドは `reset halt`、`halt`、`reset`、`resume`、`gdb_sync`、`shutdown` を受けます。
- 別の GDB サーバー（WCH の OpenOCD など）を使うときは、platform.local.txt で `debug.server.openocd.*` を上書きします。
- H41x では、2 つのコアがデバッグのレジスタを共有します。一方のコアを読み書きする間、もう一方は止まります。
