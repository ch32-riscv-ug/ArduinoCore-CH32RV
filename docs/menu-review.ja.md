# boards.txt のメニューの見直し（案、正式リリース前）

TODO「正式リリースの前に」1 の一覧です。**決めるのはユーザー**で、決まったら boards.txt の生成元（tools/generate）を直し、この文書は消します。
印（⚠）は私が気になった所で、直すかどうかは未定です。2026-12-01 の boards.txt（ボード 28、メニュー 32）から作りました。

| id | 表示名 | ボード数 | 値（id = 表示） | 既定（ボード数） | 印 |
|---|---|---|---|---|---|
| `clock` | CPU Clock | 28 | `48` = 48 MHz (default)<br>`24` = 24 MHz<br>`8` = 8 MHz (lowest power)<br>`72` = 72 MHz (USB) (default)<br>`144` = 144 MHz (USB) (default)<br>`120` = 120 MHz (Ethernet on V203RB, no USB)<br>`96` = 96 MHz (USB)<br>`60` = 60 MHz (Ethernet on V203RB, no USB)<br>`160` = 160 MHz (USB) (default)<br>`80` = 80 MHz (USB)<br>`40` = 40 MHz (USB)<br>`200` = 200 MHz (default)<br>`20` = 20 MHz (lowest power)<br>`12` = 12 MHz (USB untested)<br>`240` = 240 MHz (default)<br>`400` = V5F 400 MHz, V3F 100 MHz (default) | `48` (10), `144` (6), `400` (3), `72` (2), `200` (2), `240` (2), `96` (2), `160` (1) | ⚠ 項目名に `(USB untested)`（12 MHz）と `(default)` が入る。正式版で「未確認」を表示名に残すか。既定の表示を `(default)` で書く書き方はほかのメニューとそろっている |
| `clocksrc` | Clock Source | 25 | `internal` = HSI internal (default)<br>`crystal` = HSE 24 MHz crystal | `internal` (21), `crystal` (4) |  |
| `rtcclock` | RTC Clock | 15 | `internal` = LSI internal (default)<br>`crystal` = LSE 32.768 kHz crystal | `internal` (15) |  |
| `opt` | Optimize | 28 | `oz` = -Oz LTO: small (default)<br>`oz_saverestore` = -Oz LTO save-restore: smallest, slower<br>`os` = -Os LTO: faster<br>`o2` = -O2 LTO: fast<br>`o3` = -O3 LTO: fastest<br>`oz_nolto` = -Oz no LTO | `oz` (28) | ⚠ `oz_nolto` が最後、`oz_saverestore` の表示名「smallest, slower」。id は STM32duino と同じ `opt` |
| `float` | Floating Point | 28 | `float_printf` = Float, printf %f (default)<br>`float` = Float<br>`double` = Double<br>`double_printf` = Double, printf %f<br>`double_libc_printf` = Double, libc printf %f %e %g (+6 KB)<br>`double_libc_scanf` = Double, libc scanf %f (+5 KB)<br>`double_printf_scanf` = Double, printf %f, libc scanf %f (+9 KB, tight on 16 KB)<br>`float_printf_scanf` = Float, printf %f, libc scanf %f (+6 KB)<br>`double_libc_printf_scanf` = Double, libc printf/scanf %f %e %g (+9 KB, tight on 16 KB) | `float_printf` (28) | ⚠ 値の並びが Float / Double と printf・scanf の組で順不同（`float_printf_scanf` が最後）。並びと id の付け方（`double_libc_printf` と `double_printf` の違いが名前から読みにくい） |
| `parsefloat` | parseFloat | 28 | `auto` = Auto (default)<br>`int` = Integers only<br>`float` = Float<br>`double` = Double | `auto` (28) | ⚠ `Auto` の意味（Floating Point の選択に従う）が表示から読めない |
| `core` | CPU Core | 3 | `v5f` = V5F (default)<br>`v3f` = V3F | `v5f` (3) | ⚠ H41x だけ。既定 V5F |
| `vio18` | VIO18 Supply | 3 | `strap` = XO strap (default)<br>`3v3` = 3.3 V<br>`2v5` = 2.5 V<br>`1v8` = 1.8 V<br>`1v2` = 1.2 V | `strap` (3) | ⚠ `strap` の表示が `XO strap`（何の印か初めての人に読めるか） |
| `ramsplit` | Flash / RAM Split | 5 | `256k_64k` = 256 KB flash + 64 KB RAM (factory)<br>`224k_96k` = 224 KB flash + 96 KB RAM<br>`192k_128k` = 192 KB flash + 128 KB RAM<br>`288k_32k` = 288 KB flash + 32 KB RAM<br>`128k_192k` = 128 KB flash + 192 KB RAM (newer lots only)<br>`512k_200k` = 512 KB flash + 200 KB RAM (factory)<br>`576k_136k` = 576 KB flash + 136 KB RAM | `256k_64k` (3), `512k_200k` (2) | ⚠ 表示名に `(factory)` と `(newer lots only)`。ほかのメニューの出荷時の印 `(factory)` とそろっている |
| `resetpin` | Reset Pin | 12 | `keep` = Keep chip setting (default)<br>`reset` = Reset pin (NRST) (factory)<br>`gpio` = GPIO | `keep` (12) |  |
| `wdtautostart` | Watchdog Auto Start | 26 | `keep` = Keep chip setting (default)<br>`off` = Off: starts at wdtEnable() (factory)<br>`on` = On: runs from power-on | `keep` (26) |  |
| `erase` | Erase All Flash Before Sketch Upload | 27 | `none` = Disabled (default)<br>`all` = Enabled | `none` (27) | ⚠ 値の id が `none` / `all`、unprotect は `none` / `remove`。表示は両方 Disabled / Enabled |
| `unprotect` | Remove Read Protection Before Sketch Upload | 27 | `none` = Disabled (default)<br>`remove` = Enabled (erases all flash) | `none` (27) | ⚠ 表示名が長い（Remove Read Protection Before Sketch Upload）。IDE で切れる |
| `debuglevel` | Core Debug Level | 28 | `none` = None (default)<br>`error` = Error<br>`warn` = Warn<br>`info` = Info<br>`debug` = Debug<br>`verbose` = Verbose | `none` (28) |  |
| `stack` | Stack Size | 28 | `512b` = 512 B (default)<br>`1k` = 1 KB<br>`2k` = 2 KB<br>`4k` = 4 KB<br>`8k` = 8 KB<br>`16k` = 16 KB<br>`32k` = 32 KB<br>`64k` = 64 KB | `512b` (11), `4k` (7), `1k` (4), `2k` (3), `16k` (3) | ⚠ 既定が系列で 512 B〜16 KB（RAM の 16 分の 1）。表示に既定の理由は出ない |
| `stackcheck` | Stack Check | 28 | `off` = Off (default)<br>`on` = Reset on overflow | `off` (28) |  |

端子のメニュー（`pin_usart1`〜`pin_usart10`、`pin_i2c1`〜`2`、`pin_spi1`〜`3`）は、値が品ごとの経路（`auto` が既定、ほかは端子の名前）で、メニューごとの値の数は USART1 が 61、SPI1 が 105 と多い。⚠ Arduino IDE 2 は id の順に並べるので、頭をそろえて `pin_` にしている。品（`part`）は 106 の値で、ボードごとに 1 つの ANY と品番。

## ボードの id と表示名

⚠ 汎用のボードは `CH32<系列>`、製品ボードは `UIAPDUINO_V003_V14`（板の名前と版）で、形が違う。表示名の `Generic` も、製品ボードが増えたときの並びでどう見えるか。

| id（FQBN） | 表示名 |
|---|---|
| `CH32V002` | Generic CH32V002 |
| `CH32V003` | Generic CH32V003 |
| `CH32V004` | Generic CH32V004 |
| `CH32V005` | Generic CH32V005 |
| `CH32V006` | Generic CH32V006 |
| `CH32V007` | Generic CH32V007 |
| `CH32V103` | Generic CH32V103 |
| `CH32V203` | Generic CH32V203 |
| `CH32V205` | Generic CH32V205 |
| `CH32V208` | Generic CH32V208 |
| `CH32V303` | Generic CH32V303 |
| `CH32V305` | Generic CH32V305 |
| `CH32V307` | Generic CH32V307 |
| `CH32V317` | Generic CH32V317 |
| `CH32V407` | Generic CH32V407 |
| `CH32V467` | Generic CH32V467 |
| `CH32X033` | Generic CH32X033 |
| `CH32X035` | Generic CH32X035 |
| `CH32X305` | Generic CH32X305 |
| `CH32X315` | Generic CH32X315 |
| `CH32L103` | Generic CH32L103 |
| `CH32M007` | Generic CH32M007 |
| `CH32M030` | Generic CH32M030 |
| `CH32M103` | Generic CH32M103 |
| `CH32H415` | Generic CH32H415 |
| `CH32H416` | Generic CH32H416 |
| `CH32H417` | Generic CH32H417 |
| `UIAPDUINO_V003_V14` | UIAPduino Pro Micro CH32V003 V1.4 |
