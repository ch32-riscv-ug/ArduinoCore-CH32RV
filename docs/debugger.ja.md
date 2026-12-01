# GDB デバッガ

`arduino-cli debug` と Arduino IDE 2 のデバッガで、ブレークポイント、ステップ実行、バックトレース、変数の読み書きができます。
GDB は ch32rv-toolchain に、GDB サーバーは同梱の ch32rv（0.40.0 から）に入っているので、**OpenOCD などを別に入れる必要は
ありません**。WCH-Link と OEP のプローブの両方で使えます。

## しくみ

arduino-cli と IDE 2（cortex-debug）は、GDB サーバーとして OpenOCD だけを起動できます。同梱の ch32rv は OpenOCD の引数で
起動されると、OpenOCD と同じ形で GDB に応えます。

| 起動するもの | GDB とのつなぎ方 |
|---|---|
| `arduino-cli debug` | 標準入出力（`-c "gdb_port pipe"`） |
| IDE 2（cortex-debug） | TCP（`-c "gdb_port N"`。待ち受けを始めると `Info : Listening on port N for gdb connections` を出す） |

- **チップ:** ボードメニューで選んだ品（Part Number が ANY なら系列）を渡します。
- **プローブ:** `arduino-cli debug -p <口>` で選んだ口を渡します。IDE 2 は口を渡さないので、つながっている WCH-Link と OEP の
  プローブが合わせて 1 台ならそれを使います。2 台以上なら、候補（`wchlink://…` / `oep://…`）を出してエラー（exit 14）に
  なります。そのときは使わないプローブを外すか、`arduino-cli debug -p` で選びます。
- **接続で flash は変わりません。** `load` で書くと、書き込みと同じ方法で書いて照合します。
- monitor のコマンドは `reset halt`・`halt`・`reset`・`resume`・`gdb_sync` を受けます（IDE 2 の起動・リセットのボタンが使う）。
- arduino-cli と同じ OpenOCD の形で起動するほかのデバッガ（VS Code の cppdbg など）のために、起動の引数の最後の
  `-c init -c "reset halt"` で、GDB がつながる前にリセットしてリセットベクタで止めます（`setup()` から追えます）。デバッグを
  終えるときの `monitor shutdown` で、ch32rv が終わります（WSL から起動した Windows 側の ch32rv.exe も残りません）。どちらも
  ch32rv 0.45.0 から。IDE 2 と arduino-cli は、この 2 つを使いません。
- CH32H41x は 2 つの core がデバッグのレジスタを共有するので、ch32rv は一方の core を読み書きする間、もう一方を止めて、終わったら
  走らせ直します（0.46.0 から。前は、V5F の `SerialDMSeq` などが書いた値が、読んだメモリーに混ざることがありました。0.45.0 は
  WCH-Link 経由の書き込みで石を止めるので使いません）。
- 設定は platform.txt の debug の節にあります。`debug/ch32rv.cfg` は ch32rv が読まない説明用のファイルです。

## レジスタの表示（SVD）

IDE 2 のデバッグ画面の **Peripherals（周辺機能）** に、GPIO・USART・TIM・RCC などのレジスタが名前とビットフィールドで
並びます。値を読むだけでなく、書き換えることもできます。arduino-cli のコマンドラインの GDB には効きません。
IDE 2 で、GPIOA の OUTDR（ODR0）が `digitalWrite()` に合わせて変わることを確かめています（2026-11-30）。

- 元は ch32-device-data のレジスタの表（EVT のヘッダーとリファレンスマニュアルで突き合わせたもの）です。ベンダーの SVD は
  使っていません。`tools/generate/svd.py` が family ごとに `debug/svd/<family>.svd` を作り、ボードの `build.svd` が使う
  family を選びます（CH32V203 と V208 は CH32V20x、X033 は CH32X035 など）。
- **family で 1 つ** なので、選んだ品に無い周辺（V203 の Ethernet など）も並びます。無い周辺を読むと、0 か意味の無い値が
  返ります。
- 入れていないもの: EVT が領域の中の 1 ビットに付けた名前（`MODE0_0`、`CKD_1`。広い方の領域 `MODE0`、`CKD` で見る）と、
  列挙値の名前。同じ番地の別名（union。PIOC の 8 / 32 ビットの見え方など）は `alternateRegister` で並びます。

## デバッグ用に最適化する

既定の Optimize（`-Oz` と LTO）では、`loop()` が `main()` に埋め込まれてブレークポイントを置けず、変数も最適化で消えます。
デバッグするスケッチは **IDE 2 のスケッチ → デバッグ用に最適化**（arduino-cli は `compile --optimize-for-debug`）でビルドします。
`-Og` で LTO なしになり、Optimize のメニューより優先します。大きさは LTO ありの 1.4〜2.5 倍になります。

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

デバッグを終えた後の板には、最後に `load` したイメージが残ります。

## IDE 2 で使う

ツール → プログラマで WCH-Link を選び、スケッチ → デバッグを開始します。デバッグに使うプローブは 1 台だけつないでおきます。

## 注意

- **デバッグ中は、同じプローブへのほかの接続を断ります**（ch32rv 0.42.0 から WCH-Link も同じ）。2 つ目のデバッグ、書き込み、
  情報の読み出しは、すぐ次のエラー（exit 13）で止まります。先にデバッグを終えてから書き込みます。

  ```
  a gdb session (ch32rv pid N) is debugging the target on this probe; nothing else may attach while it runs
  ```

  前のデバッグの GDB が残っているとき（IDE やコマンドを強制終了したときなど）も、この pid を名指したエラーになるので、そのプロセス
  を終わらせます。
- **monitor:** OEP のプローブでは、monitor を開いたままデバッグできます（同じブローカーを通る）。WCH-Link では、monitor の Auto
  がまだ Link を直接使うので、デバッグ中に開くとすぐ UART だけを読みます（ch32rv 0.43.0 から。`warning: reading the UART only;
  the debug paths did not open: a gdb session (ch32rv pid N) is debugging the target on this probe ...`）。SerialDMSeq や SerialDMDATA の
  出力は、デバッグを終えて monitor を開き直すと読めます。
- 止めている間も SysTick は数え続けるので、`continue` の後の `millis()` は止めていた時間の分だけ進みます。2^32 tick（144 MHz で
  約 30 秒、48 MHz で約 89 秒）以上止めると、その周回の分は `millis()` に入りません（32 ビットで数えるため）。
- ハードウェアのブレークポイントが無いコア（V203 など）のブレークポイントは、flash のページを書き換えて置きます。1 回に約 2 秒
  かかり、flash の書き換えの回数も使います。
- 別の GDB サーバー（WCH の OpenOCD など）を使うときは、platform.local.txt で `debug.server.openocd.*` を上書きします。

## よくあるエラー

| 症状 | 確認すること |
|---|---|
| `Debugging not supported for board` | 正しい platform / FQBN を使っているか |
| `Function "loop" not defined`、変数が `<optimized out>` | デバッグ用に最適化してビルドしたか |
| 終了コード 14 と、プローブの候補の一覧 | プローブが 2 台以上つながっている。1 台にするか `-p` で選ぶ |
| toolchain の path のエラー | ch32rv-toolchain の `bin/`（`riscv32-unknown-elf-gdb` がある）が入っているか |
| 終了コード 13 と `a gdb session ... is debugging the target` | 同じプローブでデバッグが動いている。終えてから書き込む |
| WCH-Link が開けない、待たされる | monitor など、同じ Link をほかのプロセスが開いていないか |
| ブレークポイントの後に正しく動かない | セッションを始めた後に `load` したか |
