# CH32H417 評価ボードでの書き込みと復旧

[English](h417-bench.md)

CH32H417 の評価ボードで、USB3.0-A(SS)を PC に挿したまま実験を回すための手順と注意です。実機で分かったことをまとめています。
道具は [tools/diagnostics/h417-bench](../../tools/diagnostics/h417-bench/README.ja.md) にあります。

## ベンチの構成

常駐ベンチの 6-2（`oep://e8f60ae84dc2/h417qeu6-pico`）の線です。

| 線 | つながっている先 | 備考 |
|---|---|---|
| SWD(PB8 / PB9)と NRST | OEP プローブ(ESP32-P4X e8f60ae84dc2) | プローブの GPIO14 = SWIO(PB9)、GPIO15 = PB8、GPIO13 = NRST |
| コンソールの UART(USART1、PB14 TX / PB15 RX) | 同じプローブの fixture UART | `ch32rv monitor --source fixture-uart --probe oep://e8f60ae84dc2/h417qeu6-pico`(115200)。試験の sketch.yaml の `port_config` も同じ |
| USBFS(PA11 / PA12) | 同じプローブの先の Pico(rp2040-h417)の USB | 直結。Pico の SWD はプローブの GPIO17 / GPIO16 |
| USB3.0-A | PC のハブの USB3 の側 | SS だけ。USB 2.0 の D+ / D− の線は切ってある |
| PB6 / PB7(UART ISP)、BOOT | どこにもつながっていない | |

- 評価ボードは、USB3.0-A の D+ / D− とデバッグ用のヘッダ(P3)が同じ PB8 / PB9 に直結されています。
  - USB 2.0 の線がつながっていると、PC がその線で列挙を試み(カーネルのログでは low-speed で error -71 が続く)、その間は SWD が乱れます。
  - デバッグのピンを別のピンへ移す設定はありません。
  - 6-2 では USB3.0-A の USB 2.0 の線を切ってあるので、SS を挿したまま SWD で書き込めます。
- プローブはハブ 3-2.2 のポート 2 にいます。同じハブのポート 1・3 は別の台(6-1・6-3)、ポート 4 はこのプローブ自身の USB-Serial/JTAG です。電源を切るときは、ほかの台が落ちないかを `uhubctl` で口の中身を見てから決め、共用のセッションに先に知らせます。
- ほかのセッションと台を分け合っています。排他はプローブの lease(pytest の `--device-lock`)で取ります。`bench.lock` は OEP の道具だけが使うので、取りません。

## 書き込みの手段

| 手段 | SS を挿したまま | 条件 |
|---|---|---|
| DFU(FS または SS) | 使える | 動いているアプリに DFU runtime(既定で付く)があり、USB が生きていること。`dfu.py`、または `ch32rv boot dfu flash` |
| SWD(`ch32rv flash`) | 6-2 では使える | USB 2.0 の線が切ってあるので、SS を挿したままプローブで書き込める。USB 2.0 の線がつながっている板では次のとおり: | SS を挿していると、フラッシュの書き込みや長い読み出しが途中で `reason 0x55` になる(`--speed low` でも同じ)。短い操作(halt、レジスタや RAM の読み書き、`reset`)は通ることが多い。USB 2.0 の線(PB8 / PB9)を外して SS だけをつないだ状態でも、ch32rv 0.29.1 の `flash` は `the loader did not read back as written after 3 tries` で 3 回とも失敗した(`target info` は通る)。列挙が PB8 / PB9 を乱すことだけが理由ではないとみる(SS を抜いた同じ条件との比べはまだ) |
| 工場出荷の USB ISP | 使えない | 電源投入時に DP(PA12)が High のときだけ入る。ソフトの BOOT_MODE + リセットでは入らない。6-2 の PA12 は Pico の USB につながっている |
| 工場出荷の UART ISP | 使えない | PB6(TX)/ PB7(RX)。電源投入時に入る(評価ボードの説明書 §5)。ソフトのリセットでは入らなかった(下の「UART ISP に入れるか」)。6-2 では PB6 / PB7 がつながっていない |

**SS を挿したまま回す前提は、「アプリが生きていて、DFU の入口が残っていること」です。** 入口のないイメージ(USB を使わないスケッチ)や、起動直後に止まるイメージを書くと、SS を抜くまで戻せなくなります。

## 実験用スケッチの決まり

1. **`UsbFallback.h` を入れる。**
   - SS で 5 秒 configured にならなければ FS に移り、FS でもだめなら SS に戻ります。
   - UART と CDC で、`p`(状態を返す)、`f`(FS へ)、`s`(SS へ)を受けます。どれも 1 文字だけの行で送ります。
   - 状態の判定に「`millis() | 1` を設定済みの印」にする書き方は使わないこと(1 ms 未来の値になり、時間切れがすぐ起きる)。
2. **USB を使わないスケッチは書かない。** 試験用のコピーには、`CH32RVUsbDevice` と CDC を足して `begin()` しておきます。DFU runtime は既定で付きます。
3. **初めて動かす周辺回路のコードには、止まらない作りを入れる。**
   - 待ちのループには必ず時間切れを付けます。
   - DMA は、書き込みの範囲が有界な方式にします。HSADC のピンポンなしの DMA は、DMA_LEN を越えて書き続けて、ほかの変数を壊しました。
4. **USBHS / USBSS / OTG のリセットとクロックには触らない。** 特に halt 中は避けます(下の「やってはいけないこと」)。
5. **VIO18 の端子(PB0〜1、PB10〜14、PC0〜3、PC6〜12、PD0〜7、PD9〜15、PE0〜1、PE7〜15、PF0〜5、PF11〜14)に注意する。**
   - 評価ボードの VIO18 は 1.2 V で起動し、入力は VIO18 + 0.3 V までです。
   - 3.3 V の信号を扱うときは、メニューの VIO18 Supply か `CH32RV.setVio18Millivolts(3300)` で 3.3 V にします。
6. QingKe V3F では `csrr mcycle` が不正命令になります。時間は `micros()` で測ります。

## 復旧の手順(軽いものから順に)

機材に触れてもらう前に、上から順に試します。

1. **UART のコマンド:** コンソールに `p` を送って生きているかを見て、`f` / `s` で FS / SS を切り替えます。6-2 では `ch32rv monitor --source fixture-uart --probe oep://e8f60ae84dc2/h417qeu6-pico` で打ちます。UART が tty の台(LinkE など)では `python3 uart.py <tty> p` でも送れます。
2. **ホストから configuration を 0 にする:** SS で configured のまま FS に移したいとき、`SET_CONFIGURATION(0)` を送ります(pyusb の `ctrl_transfer(0x00, 9, 0, 0)`)。5 秒後に、UsbFallback が FS へ移ります。
3. **DFU:** `dfu.py <bin>`。
   - SS の構成記述子が壊れていて DFU のインターフェースが見えないときは、番号を指定して DETACH を送ります(`dfu.py <bin> 3`)。
   - ただし、libusb は、パースできた構成にないインターフェースへの要求を `Entity not found` で断ります。
4. **NRST のリセット:** `ch32rv --probe oep://e8f60ae84dc2/h417qeu6-pico --chip CH32H417 --connect-under-reset reset`。
   - SS を挿したままでも、たいてい通ります。
   - NRST を 20 ms 下げて接続し直すだけで、フラッシュにもオプションバイトにも触りません。
5. **RAM 上で落ちたアプリを、書き換えて起動し直す**(`ram_restart.sh <elf> <関数名>`)。
   1. `dbg regs` で pc を見て、`llvm-addr2line -f -C -e <elf>` で場所を調べます。止まっている先が既定の割り込みハンドラ(どの名前でも同じ無限ループ)なら、例外か処理されない割り込みです。
   2. `dbg reg read csr:834`(mcause)、`csr:833`(mepc)で、原因と場所を読みます。数字は 10 進で書きます(0x342 = 834)。
   3. 原因の関数の入口を `c.li a0,0; c.jr ra` に書き換えます。次に `x2`(sp)を `_eusrstack` に、pc を `ch32rv_loadcode_ram` にして再開します。
   4. イメージの複写を飛ばして .bss の初期化から起動し直すので、RAM の書き換えは残ります。
   5. **必ず M モードで止めること**(例外のハンドラの中)。`loop()` の中(U モード)で止めて同じことをすると、`csrw 0xbc0` が不正命令になります。
   6. 単純な待ちループで止まっているだけなら、その分岐を `c.nop`(0x0001)に書き換えて再開するだけで抜けられます。
   7. 起動し直したアプリが USB を使えるようになれば、DFU で正しいイメージに戻せます。前の実行の USB の状態が残って USB が立ち上がらないことがありますが、**その対策に RCC のリセットのビットを使ってはいけません**(下の「やってはいけないこと」)。
6. **WCH-LinkE が固まったとき**(LinkE でつないだ板。6-2 には無い):
   - 症状は、どの命令も `transfer timed out` / `endpoint stalled` になり、LinkE が USB から消えたり出たりすることです。
   - fw 2.22 は、応答のないターゲットへの接続に何度か失敗すると固まります。USB のリセットでは戻りません。
   - LinkE の口だけを `uhubctl -l <ハブ> -p <ポート> -a cycle -d 2` で入れ直し、ほかの接続を挟まずに `--connect-under-reset target info` を 1 回だけ実行します。失敗が続くときは、何度も試さず、電源の入れ直しからやり直します。
   - LinkE が出直すたびに、udev から `board-identify@<tty>.service`(root)が起動して、LinkE のインターフェースを取り、ターゲットに接続しにいきます。それで「interface is busy」になったり、固まったターゲットを叩いて LinkE を固めたりします。
   - 復旧の間は止めてもらいます: `sudo systemctl mask board-identify@<tty>.service`、`sudo systemctl stop board-identify@<tty>.service`。済んだら `unmask` します。
7. **PC の列挙を止める**(USB 2.0 の線がつながっている板): USB3.0-A の USB 2.0 側の列挙が SWD を邪魔するときは、`echo 1 | sudo tee /sys/bus/usb/devices/usb3/3-0:1.0/usb3-port3/disable` で止めます。済んだら `echo 0` で戻します。root が要ります。
8. **最後の手段:** H417 の電源の入れ直し。H417 は USB3 の口からも給電されるので、プローブの口と USB3 の口の両方を `-e` なしで切ります(`-e` は VBUS を落としません)。ほかの台が同じハブにいるので、切る前に口の中身を確かめ、共用のセッションに知らせます。

## やってはいけないこと

- **`ch32rv recover` を H417 に使わない。** H417 では ch32rv 自身が断ります。
  - 中身は LinkE の独自の消去(命令 0x0d 0x08 / 0x0f)ですが、H417 には手順が合っていません。
  - コードのフラッシュに消え残りが出たうえ、オプションバイトが USER = 0x3F、DATA と WRP が消去済み(0xe339)に書き換わりました。
  - オプションバイトは `target option reset` で工場出荷の値に戻せます(SS を抜いた状態で)。
- **halt 中に RCC_HBRSTR(0x4002102C)の USB のビットを書かない。**
  - ビットは、1 を書いている間ずっとリセットを保ちます。USBHS(ビット 11)、USBSS(ビット 12)、OTG(ビット 17)が対象です。
  - halt 中に 0x00021800 を書いた直後から SWD が応答しなくなり、そのあと NRST での接続を試すと、LinkE が RST を駆動するたびに落ちるようになりました。ソフトでは戻せず、電源の入れ直しが必要になりました。
- 応答のないターゲットへの接続を何度も繰り返さない(LinkE が固まります)。
- USB 2.0 の線がつながった板で、SS を挿したまま `ch32rv flash` を当てにしない(途中で失敗し、消去だけ通ることがあります)。

## SS のケーブルを抜いた後の復旧

- LinkE でつないだ板では、SS のケーブルを抜いた後、LinkE が約 10 秒ごとに切断と再接続を繰り返すことがある。`uhubctl` で LinkE の口の電源を入れ直すと
  安定し、SWD で H417 に接続して `ch32rv flash` で書ける。
- UsbFallback 入りの例は、SS が無いと 5 秒で FS に移る。
- 試験用の例を SWD で回すスクリプトは、例の `sketch.yaml` を外してからビルドする。外さないと、そのプロファイルが指すリリース版のコアでビルドされる。

## UART ISP に入れるか(試した結果)

入っているかは、WCH の ISP の Identify(`57 AB A1 12 00 00 00 "MCU ISP & WCH.CN" 合計`)を UART に送り続け、`55 AA` で始まる返事が来るかで見た。

- オプションバイト: USER = 0xFF(USARTDLEN=1、USBFSDLEN=1)。UART ISP は有効。
- 返事なし(どれもアプリがそのまま起動した):
  - アプリが動いている間
  - `ch32rv reset`(デバッグ線)
  - `ch32rv --connect-under-reset reset`(NRST)
  - PFIC のシステムリセット
  - FLASH_STATR の BOOT_MODE を立ててからのシステムリセット。BOOT 域は通っている(起動後の STATR が 0x9000 から 0xF000 になる)
- Identify は 50 ms おきでも、すき間なく(5 秒で約 2000 回)送っても同じ。
- 電源の入れ直し(説明書の条件)は試していない。今の 6-2 は PB6 / PB7 がつながっていないので、この確かめには線が要る。
