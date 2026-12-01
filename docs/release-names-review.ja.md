# 名前の見直し（案、正式リリース前）

TODO「正式リリースの前に」1 の一覧です（メニュー、ボードの id、利用者向けのマクロ）。**決めるのはユーザー**で、決まったら boards.txt の生成元（tools/generate）を直し、この文書は消します。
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

## 利用者向けの文書と例に出てくる `CH32RV_*` のマクロ

README（コアと同梱のライブラリ）、sketch-guide・debug-output・logging・chip-caveats、例のスケッチに出てくるもの（159 個）。
⚠ は internal/ で定義されているのに利用者向けに案内しているもの（公開にするか、案内をやめるか）。

| マクロ | 出てくる文書の数 | 定義 | 例 | 印 |
|---|---|---|---|---|
| `CH32RV_ADC_CTLR1_RESET` | 1 | internal/ | docs/chip-caveats.ja.md | ⚠ internal/ で定義 |
| `CH32RV_ADC_CTLR2_RESET` | 1 | internal/ | docs/chip-caveats.ja.md | ⚠ internal/ で定義 |
| `CH32RV_ADC_DUALMOD_SHIFT` | 1 | variant | CH32RVAdcStream |  |
| `CH32RV_ADC_JTRIGGERS` | 1 | variant | CH32RVAdcStream |  |
| `CH32RV_AFIO_PCFR1` | 1 | internal/ | docs/chip-caveats.ja.md | ⚠ internal/ で定義 |
| `CH32RV_AFIO_PCFR1_OFFSET` | 1 | internal/ | docs/chip-caveats.ja.md | ⚠ internal/ で定義 |
| `CH32RV_BOOT_HOLD_MS` | 1 | boards.txt / -D | CH32RV |  |
| `CH32RV_CAN1_RX` | 1 | library | Arduino_CAN |  |
| `CH32RV_CMP_PADS` | 1 | variant | CH32RVComparator |  |
| `CH32RV_DAC1_DMA` | 1 | variant | CH32RVDac |  |
| `CH32RV_DAC1_PIN` | 2 | variant | CH32RVDac, CH32RVDac |  |
| `CH32RV_DAC_TRIGGERS` | 1 | variant | CH32RVDac |  |
| `CH32RV_DFSDM_PADS` | 4 | variant | CH32RVDfsdm, CH32RVDfsdm, CH32RVDfsdm |  |
| `CH32RV_DMA_MEM` | 7 | core | CH32RVHsAdc, CH32RVHsAdc, CH32RVLogicCapture |  |
| `CH32RV_DMDATA_GRACE_MS` | 1 | library | SerialDMDATA |  |
| `CH32RV_DMDATA_PRESENT_MS` | 1 | library | SerialDMDATA |  |
| `CH32RV_DMDATA_RX_BUFFER_SIZE` | 1 | library | SerialDMDATA |  |
| `CH32RV_DMDATA_TX_BUFFER_SIZE` | 1 | library | SerialDMDATA |  |
| `CH32RV_DMSEQ_GRACE_MS` | 1 | library | SerialDMSeq |  |
| `CH32RV_DMSEQ_PRESENT_MS` | 1 | library | SerialDMSeq |  |
| `CH32RV_DMSEQ_RX_BUFFER_SIZE` | 1 | library | SerialDMSeq |  |
| `CH32RV_DMSEQ_TX_BUFFER_SIZE` | 1 | library | SerialDMSeq |  |
| `CH32RV_DM_DATA0_ADDR` | 1 | library | SerialSDI |  |
| `CH32RV_ECDC_BASE` | 1 | variant | CH32RVEcdc |  |
| `CH32RV_EXTI_PVD` | 3 | internal/ | CH32RV, CH32RV, CH32RV | ⚠ internal/ で定義 |
| `CH32RV_EXTI_USBFS_WAKEUP` | 2 | internal/ | CH32RV, CH32RV | ⚠ internal/ で定義 |
| `CH32RV_FLASH_ERASE_SIZE` | 4 | core | CH32RV, CH32RV, CH32RV |  |
| `CH32RV_FLASH_OFFSET` | 2 | core | CH32RV, CH32RV |  |
| `CH32RV_FLASH_STORE` | 7 | core | README.ja.md, README.md, CH32RV |  |
| `CH32RV_FLASH_WRITE_SIZE` | 3 | core | CH32RV, CH32RV, CH32RV |  |
| `CH32RV_GPHA_BASE` | 1 | variant | CH32RVGpha |  |
| `CH32RV_HAS_CRC_HARDWARE` | 1 | core | CH32RV |  |
| `CH32RV_HAS_UNIQUE_ID` | 2 | library | CH32RV, CH32RV |  |
| `CH32RV_HCLK_HZ` | 2 | internal/ | README.ja.md, README.md | ⚠ internal/ で定義 |
| `CH32RV_I2S2_PADS` | 3 | variant | I2S, I2S, I2S |  |
| `CH32RV_I2S3_PADS` | 2 | variant | I2S, I2S |  |
| `CH32RV_INTERRUPT` | 1 | internal/ | docs/chip-caveats.ja.md | ⚠ internal/ で定義 |
| `CH32RV_IRQN_CORE_SYSTICK` | 1 | core | CH32RV |  |
| `CH32RV_IRQ_FAST_SLOTS` | 1 | core | CH32RV |  |
| `CH32RV_IRQ_PREEMPT_BITS` | 1 | core | CH32RV |  |
| `CH32RV_IRQ_PREEMPT_LEVELS` | 3 | core | CH32RV, CH32RV, CH32RV |  |
| `CH32RV_IRQ_PRIORITY` | 3 | core | CH32RV, CH32RV, CH32RV |  |
| `CH32RV_LTDC_PADS` | 3 | variant | CH32RVLtdc, CH32RVLtdc, CH32RVLtdc |  |
| `CH32RV_MCO_HSI` | 1 | variant | CH32RV |  |
| `CH32RV_MCO_PIN` | 1 | variant | CH32RV |  |
| `CH32RV_OPA_PADS` | 1 | variant | CH32RVOpamp |  |
| `CH32RV_PIN` | 1 | internal/ | CH32RV | ⚠ internal/ で定義 |
| `CH32RV_PIN_BIT` | 6 | internal/ | CH32RVLogicCapture, CH32RVTimerInput, CH32RVTimerInput | ⚠ internal/ で定義 |
| `CH32RV_PIN_RESOLVE` | 6 | core | CH32RVLogicCapture, CH32RVTimerInput, CH32RVTimerInput |  |
| `CH32RV_PIOC_BASE` | 10 | variant | CH32RVPioc, CH32RVPioc, CH32RVPioc |  |
| `CH32RV_PIOC_PADS` | 2 | variant | CH32RVPioc, CH32RVPioc |  |
| `CH32RV_PORT_COUNT` | 1 | internal/ | CH32RV | ⚠ internal/ で定義 |
| `CH32RV_PWM_PIN_TO_CHANNEL` | 3 | core | CH32RVLogicCapture, CH32RVTimerInput, CH32RVTimerInput |  |
| `CH32RV_PWM_PIN_TO_TIMER` | 3 | core | CH32RVLogicCapture, CH32RVTimerInput, CH32RVTimerInput |  |
| `CH32RV_QSPI1_PADS` | 1 | variant | CH32RVQspi |  |
| `CH32RV_QSPI_PADS_ANY` | 1 | variant | CH32RVQspi |  |
| `CH32RV_RAM_SIZE` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_RNG_BASE` | 3 | boards.txt / -D | CH32RV, CH32RV, CH32RV |  |
| `CH32RV_SAI_PADS` | 1 | variant | I2S |  |
| `CH32RV_SDIO_PADS` | 1 | variant | SD_MMC |  |
| `CH32RV_SDI_GRACE_MS` | 1 | library | SerialSDI |  |
| `CH32RV_SDI_PRESENT_MS` | 1 | library | SerialSDI |  |
| `CH32RV_SDI_TX_BUFFER_SIZE` | 1 | library | SerialSDI |  |
| `CH32RV_SERIAL1_CTS_ROUTES` | 1 | variant | CH32RV |  |
| `CH32RV_SERIAL2_TX` | 2 | variant | CH32RV, CH32RV |  |
| `CH32RV_SERIAL_RX_BUFFER_SIZE` | 2 | core | CH32RV, CH32RV |  |
| `CH32RV_SERIES_CH32H416` | 2 | boards.txt / -D | CH32RVQspi, I2S |  |
| `CH32RV_SERIES_CH32M007` | 2 | boards.txt / -D | CH32RVLogicCapture, CH32RVSPISlave |  |
| `CH32RV_SERIES_CH32V002` | 2 | boards.txt / -D | CH32RVLogicCapture, CH32RVSPISlave |  |
| `CH32RV_SERIES_CH32V003` | 2 | boards.txt / -D | CH32RVLogicCapture, CH32RVSPISlave |  |
| `CH32RV_SERIES_CH32V004` | 2 | boards.txt / -D | CH32RVLogicCapture, CH32RVSPISlave |  |
| `CH32RV_SERIES_CH32V005` | 2 | boards.txt / -D | CH32RVLogicCapture, CH32RVSPISlave |  |
| `CH32RV_SERIES_CH32V006` | 2 | boards.txt / -D | CH32RVLogicCapture, CH32RVSPISlave |  |
| `CH32RV_SERIES_CH32V007` | 2 | boards.txt / -D | CH32RVLogicCapture, CH32RVSPISlave |  |
| `CH32RV_SERIES_CH32V205` | 11 | boards.txt / -D | CH32RVPioc, CH32RVPioc, CH32RVPioc |  |
| `CH32RV_SERIES_CH32X033` | 10 | boards.txt / -D | CH32RVPioc, CH32RVPioc, CH32RVPioc |  |
| `CH32RV_SERIES_CH32X035` | 10 | boards.txt / -D | CH32RVPioc, CH32RVPioc, CH32RVPioc |  |
| `CH32RV_SERVO_TIMER` | 1 | variant | Servo |  |
| `CH32RV_SPI1_MISO` | 1 | variant | CH32RVSPISlave |  |
| `CH32RV_SPI1_MOSI` | 1 | variant | CH32RVSPISlave |  |
| `CH32RV_SPI1_SCK` | 1 | variant | CH32RVSPISlave |  |
| `CH32RV_TIM2_BASE` | 1 | internal/ | CH32RV | ⚠ internal/ で定義 |
| `CH32RV_TIMER_ANY` | 1 | core | CH32RV |  |
| `CH32RV_TIMER_ITR` | 1 | variant | CH32RVTimerOutput |  |
| `CH32RV_TIMER_PADS` | 2 | variant | CH32RVTimerInput, CH32RVTimerOutput |  |
| `CH32RV_TIMER_PAD_BKIN` | 1 | core | CH32RVTimerOutput |  |
| `CH32RV_TIMER_PAD_CH` | 3 | core | CH32RVTimerInput, CH32RVTimerOutput, CH32RVTimerOutput |  |
| `CH32RV_TIMER_PAD_CHN` | 1 | core | CH32RVTimerOutput |  |
| `CH32RV_TIMER_ROLE` | 3 | core | CH32RVTimerInput, CH32RVTimerOutput, CH32RVTimerOutput |  |
| `CH32RV_TIMER_WHOLE` | 2 | core | CH32RV, CH32RV |  |
| `CH32RV_TIM_ATRLR` | 1 | internal/ | CH32RV | ⚠ internal/ で定義 |
| `CH32RV_TONE_TIMER` | 2 | variant | CH32RVTimerInput, CH32RVTimerInput |  |
| `CH32RV_USB_DEVICE_CONSUMER_CONTROL_MUTE` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_CONSUMER_CONTROL_NEXT_TRACK` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_CONSUMER_CONTROL_PLAY_PAUSE` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_CONSUMER_CONTROL_PREVIOUS_TRACK` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_CONSUMER_CONTROL_VOLUME_DOWN` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_CONSUMER_CONTROL_VOLUME_UP` | 2 | boards.txt / -D | CH32RVUsbDevice, CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_CONTROL_STAGE_ACK` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_CONTROL_STAGE_SETUP` | 3 | boards.txt / -D | CH32RVUsbDevice, CH32RVUsbDevice, CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_CENTER` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_DOWN` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_DOWN_LEFT` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_DOWN_RIGHT` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_LEFT` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_RIGHT` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_UP` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_UP_LEFT` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_GAMEPAD_HAT_UP_RIGHT` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_EN_US` | 3 | boards.txt / -D | CH32RVUsbDevice, CH32RVUsbDevice, CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_KEYBOARD_LAYOUT_JA_JP` | 2 | boards.txt / -D | CH32RVUsbDevice, CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MIDI_CIN_CHANNEL_PRESSURE` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MIDI_CIN_CONTROL_CHANGE` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MIDI_CIN_NOTE_OFF` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MIDI_CIN_NOTE_ON` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MIDI_CIN_PITCH_BEND_CHANGE` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MIDI_CIN_POLY_KEYPRESS` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MIDI_CIN_PROGRAM_CHANGE` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MOD_LEFT_SHIFT` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_MOUSE_LEFT` | 4 | boards.txt / -D | CH32RVUsbDevice, CH32RVUsbDevice, CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_SYSTEM_CONTROL_POWER_OFF` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_SYSTEM_CONTROL_STANDBY` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_DEVICE_SYSTEM_CONTROL_WAKE_HOST` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_A` | 4 | boards.txt / -D | CH32RVUsbDevice, CH32RVUsbDevice, CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_D` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_F` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_G` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_H` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_J` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_K` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_L` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_LANG1` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_S` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HID_KEY_SEMICOLON` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_USB_HOST_ANY_ADDRESS` | 2 | library | CH32RVUsbHost, CH32RVUsbHost |  |
| `CH32RV_USB_HOST_ANY_PORT` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_AUDIO_PROTOCOL_UAC2` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_AUDIO_RING_SIZE` | 2 | library | CH32RVUsbHost, CH32RVUsbHost |  |
| `CH32RV_USB_HOST_KEYBOARD_LAYOUT_JA_JP` | 1 | boards.txt / -D | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_MAX_LISTENERS_PER_EVENT` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_MAX_PACKET` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_NETWORK_NTB_IN_MAX` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_NETWORK_RX_RING_SIZE` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_PORT_HIGH_SPEED` | 1 | boards.txt / -D | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_PORT_SUPER_SPEED` | 1 | boards.txt / -D | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_SPEED_FULL` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_SPEED_HIGH` | 2 | library | CH32RVUsbHost, CH32RVUsbHost |  |
| `CH32RV_USB_HOST_SPEED_LOW` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_SPEED_SUPER` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_STRING_MAX` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_USB_HOST_VIDEO_FORMAT_YUY2` | 1 | library | CH32RVUsbHost |  |
| `CH32RV_V3F_STACK_SIZE` | 1 | core | CH32RV |  |
| `CH32RV_VERSION_MAJOR` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_VERSION_MINOR` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_VERSION_PATCH` | 1 | boards.txt / -D | CH32RVUsbDevice |  |
| `CH32RV_WIRE_ARBITRATION_RETRIES` | 1 | library | Wire |  |
| `CH32RV_WIRE_BUFFER_SIZE` | 1 | library | Wire |  |
| `CH32RV_WIRE_CLEAR_STRETCH_US` | 1 | library | Wire |  |
| `CH32RV_WIRE_TIMEOUT_US` | 1 | library | Wire |  |
