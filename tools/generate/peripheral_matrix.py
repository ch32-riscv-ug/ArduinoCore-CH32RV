#!/usr/bin/env python3
"""Peripheral x series support matrix, from the EVT example trees.

What each family's silicon has is not in ch32-device-data, but WCH ships one
EVT example directory per peripheral per family, and that listing is a fact we
can read: `EVT/EXAM/I2C` exists exactly for the families that have an I2C.
So the presence half of the table is generated, not typed.

The EVT trees are **reference only** (they are never copied into this
repository), and they are not present in CI, so this is a tool a maintainer
runs by hand rather than a test:

  uv run --no-project python tools/generate/peripheral_matrix.py \
      --evt-root ~/dev_wch --tables ~/dev_wch/ch32-device-data --out docs/peripheral-support.ja.md

Our own status is the curated half - it cannot be derived from anything - and
lives in STATUS below, so that regenerating never silently drops it.
"""
import argparse
import pathlib
import sys

# EVT directory -> (display name, group). Directories that are not a
# peripheral (build scaffolding, the shared SRC tree, RTOS ports) are either
# grouped or dropped, so the table stays about hardware.
PERIPHERALS = {
    "GPIO":      ("GPIO", "basic"),
    "EXTI":      ("EXTI (外部割込み)", "basic"),
    "INT":       ("PFIC (割込みコントローラ)", "basic"),
    "SYSTICK":   ("SysTick", "basic"),
    "RCC":       ("RCC (クロック)", "basic"),
    "PWR":       ("PWR (低消費電力)", "basic"),
    "FLASH":     ("FLASH (自己書き換え)", "basic"),
    "USART":     ("USART", "basic"),
    "I2C":       ("I2C", "basic"),
    "SPI":       ("SPI", "basic"),
    "ADC":       ("ADC", "basic"),
    "DAC":       ("DAC", "basic"),
    "TIM":       ("TIM (PWM/tone)", "basic"),
    "LPTIM":     ("LPTIM", "basic"),
    "DMA":       ("DMA", "basic"),
    "IWDG":      ("IWDG", "basic"),
    "WWDG":      ("WWDG", "basic"),
    "RTC":       ("RTC", "basic"),
    "BKP":       ("BKP (バックアップレジスタ)", "basic"),
    "CRC":       ("CRC", "basic"),
    "ECDC":      ("ECDC (AES/SM4)", "basic"),
    "OPA":       ("OPA", "analog"),
    "TOUCHKEY":  ("TouchKey", "analog"),
    "TKEY":      ("TouchKey", "analog"),
    "TKey":      ("TouchKey", "analog"),
    "HSADC":     ("HSADC (高速ADC)", "analog"),
    "DFSDM":     ("DFSDM (ΣΔフィルタ)", "analog"),
    "PIOC":      ("PIOC (プログラマブルIO)", "analog"),
    "USB":       ("USB (FS device/host)", "usb"),
    "USBFS":     ("USB (FS device/host)", "usb"),
    "USBHS":     ("USB HS", "usb"),
    "USBSS":     ("USB SS", "usb"),
    "USBPD":     ("USB PD", "usb"),
    "CAN":       ("CAN", "comm"),
    "ETH":       ("Ethernet", "comm"),
    "I2S":       ("I2S", "comm"),
    "SDIO":      ("SDIO", "comm"),
    "FSMC":      ("FSMC/FMC", "comm"),
    "FMC":       ("FSMC/FMC", "comm"),
    "SDMMC":     ("SDMMC", "comm"),
    "SAI":       ("SAI (音声)", "comm"),
    "SWPMI":     ("SWPMI", "comm"),
    "UHSIF":     ("UHSIF (高速パラレル)", "comm"),
    "SerDes":    ("SerDes", "comm"),
    "QSPI":      ("QSPI", "comm"),
    "PSRAM":     ("PSRAM", "comm"),
    "I3C":       ("I3C", "comm"),
    "DVP":       ("DVP (カメラ)", "comm"),
    "LTDC":      ("LTDC (LCD)", "comm"),
    "GPHA":      ("GPHA (2D DMA)", "comm"),
    "ARGB":      ("ARGB (LEDドライバ)", "comm"),
    "RNG":       ("RNG", "comm"),
    "BLE":       ("BLE", "comm"),
    "SDI_Printf": ("SDI print (debug出力)", "debug"),
    "FreeRTOS":  ("FreeRTOS", "rtos"),
    "RT-Thread": ("RT-Thread", "rtos"),
    "rt-thread": ("RT-Thread", "rtos"),
    "HarmonyOS": ("HarmonyOS", "rtos"),
    "TencentOS": ("TencentOS", "rtos"),
}

# EVT directories that are not a peripheral at all.
IGNORED = {"SRC", "APPLICATION", "IAP", "USART_IAP", "CPU", "FPU", "PMP",
           "RunInRam", "RunInRam_LP", "VoiceRcgExam", "GUI"}

# Features WCH shows as an example inside another directory (EXAM/<dir>/<sub>),
# or as one of the directories above that are not a peripheral but are a
# feature of the chip. (directory, name prefixes of the example) -> (row, group).
SUBFEATURES = [
    (("TIM", ("Input_Capture", "Bothedge_Capture")), ("TIM 入力捕捉", "basic")),
    (("TIM", ("Encoder",)), ("TIM エンコーダ", "basic")),
    (("TIM", ("ComplementaryOutput", "Dead_", "PWM_6_Step", "One_Pulse", "Output_Compare")),
     ("TIM 相補PWM・デッドタイム・ワンパルス", "basic")),
    (("ADC", ("ADC_DMA", "ADC_ScanOut", "TIM_Trigger", "SLTIM_Trigger", "ExtLines_Trigger")),
     ("ADC 連続・DMA・トリガ", "analog")),
    (("ADC", ("AnalogWatchdog",)), ("ADC アナログウォッチドッグ", "analog")),
    (("ADC", ("DualADC",)), ("ADC デュアル", "analog")),
    (("OPA", ("CMP",)), ("コンパレータ", "analog")),
    (("PWR", ("PVD",)), ("PVD (電圧検出)", "basic")),
    (("RCC", ("MCO",)), ("MCO (クロック出力)", "basic")),
    (("USART", ("USART_HardwareFlowControl",)), ("USART フロー制御 (RTS/CTS)", "basic")),
    (("USART", ("USART_HalfDuplex",)), ("USART 1線半二重", "basic")),
    (("USART", ("USART_Idle_Recv",)), ("USART 受信イベント (IDLE)", "basic")),
    (("USART", ("USART_DMA",)), ("USART DMA", "basic")),
    (("RCC", ("HSE_CLK",)), ("HSE (外部水晶)", "basic")),
    (("PMP", ("",)), ("PMP (メモリ保護)", "basic")),
    (("CPU", ("PMP",)), ("PMP (メモリ保護)", "basic")),
    (("FPU", ("",)), ("FPU", "basic")),
    (("CPU", ("FPU",)), ("FPU", "basic")),
    (("CPU", ("ICache",)), ("ICache", "basic")),
    (("CPU", ("HSEM", "IPC")), ("V5F (2つ目のコア)/HSEM/IPC", "basic")),
    (("RunInRam", ("",)), ("RAM実行", "basic")),
    (("RunInRam_LP", ("",)), ("RAM実行", "basic")),
]

# The second source: ch32-device-data's register blocks (index/register_blocks.csv,
# type column), for what has registers but no EVT example. type -> row.
BLOCK_ROWS = {
    "ADC": "ADC", "ARGB": "ARGB (LEDドライバ)", "AWU": "AWU (自動起床)", "BKP": "BKP (バックアップレジスタ)",
    "CAN": "CAN", "CRC": "CRC", "DAC": "DAC", "DFSDM_Channel": "DFSDM (ΣΔフィルタ)",
    "DFSDM_FLT": "DFSDM (ΣΔフィルタ)", "DMA": "DMA", "DVP": "DVP (カメラ)", "ECDC": "ECDC (AES/SM4)",
    "ETH": "Ethernet", "ETH10M": "Ethernet", "EXTI": "EXTI (外部割込み)", "FLASH": "FLASH (自己書き換え)",
    "FMC_Bank1": "FSMC/FMC", "FSMC_Bank1": "FSMC/FMC", "GPHA": "GPHA (2D DMA)", "GPIO": "GPIO",
    "HSADC": "HSADC (高速ADC)", "I2C": "I2C", "I3C": "I3C", "IWDG": "IWDG", "LPTIM": "LPTIM",
    "LTDC": "LTDC (LCD)", "LVDS": "LVDS", "OB": "オプションバイト", "OPA": "OPA",
    "PSRAM": "PSRAM", "PWR": "PWR (低消費電力)", "QSPI": "QSPI", "RCC": "RCC (クロック)", "RNG": "RNG",
    "RTC": "RTC", "SAI_Block": "SAI (音声)", "SDIO": "SDIO", "SDMMC": "SDMMC", "SDS": "SerDes",
    "SPI": "SPI", "SWPMI": "SWPMI", "TIM": "TIM (PWM/tone)", "TKEY": "TouchKey", "UHSIF": "UHSIF (高速パラレル)",
    "USART": "USART", "USBFSD": "USB (FS device/host)", "USBFSH": "USB (FS device/host)",
    "USBHSD": "USB HS", "USBHSH": "USB HS", "USBPD": "USB PD", "USBSSD": "USB SS", "USBSSH": "USB SS",
    "WWDG": "WWDG",
}

GROUPS = [
    ("basic", "基本ペリフェラル"),
    ("analog", "アナログ・タッチ"),
    ("usb", "USB"),
    ("comm", "通信・外部バス"),
    ("debug", "デバッグ出力"),
    ("rtos", "RTOS"),
]

# EVT family directory -> the series this platform builds from it. The EVT
# tree is per family; our board list is per series (SERIES_CONFIG in
# generate.py), and one EVT covers several series.
EVT_FAMILY = [
    ("CH32V003", "V003"),
    ("CH32V006", "V00x/M007"),
    ("CH32V103", "V103"),
    ("CH32V20x", "V203/V208"),
    ("CH32V205", "V205"),
    ("CH32V307", "V303/305/307/317"),
    ("CH32V407", "V407/V467"),
    ("CH32L103", "L103/M103"),
    ("CH32M030", "M030"),
    ("CH32X035", "X033/X035"),
    ("CH32X315", "X305/X315"),
    ("CH32H417", "H415/H416/H417"),
]

# Our side. (状態, 公開API, 備考). Nothing here is derived - it is the
# maintainer's record of implementation coverage.
#
#   実装済     公開APIと実装がある
#   一部実装   備考に記載した範囲だけ実装がある
#   未実装     siliconに機能はあるがcoreの公開API/実装がない(作る。docs/unimplemented.ja.md)
#   除外       作らないと決めたもの(ユーザーの判断。2026-11-14時点でBLEだけ)
# Everything is to be built (the user, 2026-11-14): only the user excludes a feature, never "not provided".
STATUS = {
    "GPIO": ("実装済", "pinMode/digitalWrite/digitalRead", ""),
    "EXTI (外部割込み)": ("実装済", "attachInterrupt / `CH32RV.attachExtiLine`",
        "GPIOの線はX033/X035・X305/X315が24本、他は16本。PVD・RTCのアラーム・USB/ETH/LPTIM/CMPの起床などGPIO以外の線は`CH32RV.attachExtiLine(CH32RV_EXTI_<名前>, cb, edge)"
        "`、`triggerExtiLine()`(SWIEVR)、`enableExtiLineWakeup()`(休止から起きる)。RTCのアラームの線はsetAlarm()と共有、AWUの線は休止のもので出さない。"
        "ビルドのみ(2026-11-17)。イベントモード(EVENR)は未対応"),
    "PFIC (割込みコントローラ)": ("実装済", "`ch32rv_irq_set_priority`",
        "優先度は`ch32rv_priority.h`の`ch32rv_irq_set_priority()`(PFICのIPRIOR、WCHの`NVIC_SetPriority()`と同じバイト)。割り込みのレベルはV30x・M030が4、"
        "H41xのV5Fが8、ほかは2。コアは優先度を書かず、自分の割り込みも0(一番急ぎ)のまま。下げた割り込みにはコアの割り込みが割り込む(契約はCH32RVのREADME)。selfapiの試験はビルドのみ(2026-11-17)"
        "。VTF・ベクタのRAM化は未実装"),
    "SysTick": ("実装済", "millis/micros/delay", ""),
    "RCC (クロック)": ("一部実装", "F_CPU", "HSI(とHSI由来PLL)。ビルド時にCPU Clockのメニューで選ぶ(項目名に使えるものを書く。取得は`getCpuFrequencyMhz()`/`getApbFrequency()`、実行中に変えるAPIは無い)。既定はV103 72 MHz、V20x/V30x 144 MHz、X033/X035・V00x/M007 48 MHz、L103/M103 96 MHz(L103C8T6をLinkEで実機確認、2026-11-12。OEPのプローブ（P4X、0.0.67）も72/96 MHzのL103に接続できる、2026-12-01)、M030 72 MHz・V205 160 MHz(実機で確認してEVTの既定に)。X315は240 MHz(20 MHzも選べる。HSIからUSBHS PLL、EVTの手順の順に書く。X315MCU6で実機確認)。既定は、実機で動いた中で一番速く、USBのある系列ではUSBも使えるもの。V20x/V30xの120/144 MHzでは、ADCが14 MHzを超えないようAPB2を1/2にする(USART1・SPI1・ADCのクロックが半分になる。APB2のタイマーはHCLKのまま。internal/ch32rv_bus_clock.h)。このときだけ、その計算で100〜130 B増える。V208/V203RBのEthernetは120か60 MHz。X305はX315と同じ項目(240 MHzが既定。実機で未確認)。H415/H416/H417の項目はV5FとV3F(HCLK)の組で、EVTの400/100 MHz(SetSYSCLK_400M)だけ(200/50・25/25はEVTに無いので外した、2026-11-17)。どちらが`F_CPU`かはCPU Coreで決まる。EVTの480 MHzの設定(USBHSのPLLをSYSCLKにする、V5F 480 MHzはコアの電圧を上げる)・295 MHz・600 MHz(HSEだけ)は出さない。HSEは下のClock Sourceメニュー"),
    "PWR (低消費電力)": ("一部実装", "CH32RV.lightSleep / deepSleep",
        "V103以外の11 familyで眠る(V103は最初のlightSleepから戻らず未対応のまま、2026-11-17、TODO)。V003・V00x・M030・X033/X035はAWU、V20x・V205・V30x・V4x7・L103/M103・X305/X315・H41xはRTCのアラームで起こす。"
        "RAMを残す深い休止(V00x・M030・X035のスタンバイ、RTCの系列のストップ。H41x・X305/X315はスタンバイが無い)、タイマー・端子(EXTI)・RTCのアラーム(`enableAlarmWakeup()"
        "`)で起床、millis()は測った分を足す(RTCの系列は端子での起床も測れる)、IWDGは休止中は止まって見える(延ばして間で餌)、deepSleep()はスタンバイのあるRTCの系列でタイマーかアラームだけ・WDTなしなら本物のスタンバイ、"
        "ほかは休止のあと再起動。M030のAWUは約150 ms単位で、端数は普通のWFIで待つ。V103・V4x7・X305/X315・M030はビルドのみ(2026-11-15、実機未確認。V103は以前最初の休止から起きなかった)"
        "。設計と実測はdocs/peripheral-a-design.ja.md 5.1"),
    "FLASH (自己書き換え)": ("実装済", "ch32rv_flash.h",
        "全系列で同じ。CH32RV_FLASH_STORE(T, name)(末尾に型で確保)・CH32RV_FLASH_STORE_DUAL(2組に交互)とCH32RV_FLASH_READ/WRITE、1単位の関数(消す・読む・書く)。上級者向け。推奨は外部のSD・EEPROM。EEPROM.hは無い。例はFlashSettings・FlashSettingsTwoBanks。"
        "H415/H416/H417は自分のイメージも書き換えられる(DFU runtimeが使う)。docs/flash-store.ja.md"),
    "USART": ("実装済", "Serial", "全インスタンス(V205/V30x/V407/V467のUSART6〜10も、Serial9まで)。V205・X305/X315は端子ごとのAF番号を書く(V205RCT6・X315MCU6で既定のTXの波形を確認)。RS485の方向制御は`setMode(UART_MODE_RS485_HALF_DUPLEX)`(DEはRTSに名指した任意の端子をコアがTCの割込みで動かす。DEを持つUSARTは無い)。受信エラーの通知は`onReceiveError()`(ノイズもUART_NOISE_ERRORで)。GPIOのUARTはSoftwareSerial(library、全系列)。IrDAは`setMode(UART_MODE_IRDA)`。マルチプロセッサ(ミュートモード)は`setAddress()`・`writeAddress()`・`mute()`(2026-11-19、実機未確認)。同期モードはSPIのコントローラーとして`UsartSPI`(SPIライブラリ、2026-11-19、実機未確認。V00x・M007には無い)。LINは`setMode(UART_MODE_LIN)`と`sendBreak()`(13ビットのブレーク。受けたブレークは`onReceiveError()`のUART_BREAK_ERROR、2026-11-23、V203・X035・V003・H417でWireSkeinのlin)。スマートカードは未実装。2026-11-17の追加分は実機未確認"),
    "USART フロー制御 (RTS/CTS)": ("実装済", "setPins(rx, tx, cts, rts), setHwFlowCtrlMode()",
        "ESP32の形。端子はvariantの`CH32RV_SERIALn_CTS_ROUTES`/`_RTS_ROUTES`(device-dataのpinout、TX/RXのrouteのもの)。RTSは受信バッファがthresholdに達したらデータレジスタに次の1バイトを残してRTSを上げる(コアが割込みでバッファへ移すため、"
        "USARTのRTSだけでは止まらない)。CTSは端子をプルアップ。CTS/RTSの無いUSART(V30xのUART4〜8など)ではfalse。実機未確認"),
    "USART 1線半二重": ("実装済", "setPins(p, p) / begin(baud, cfg, p, p)",
        "ESP32のone-wireの形。HDSELでTXの端子だけ、開放ドレイン(プルアップが要る)。送信中のUSARTは受信しないので、ESP32と違い自分の送信は受信バッファに戻らない。X033/X035は開放ドレインが無くプッシュプルのまま(相手からの受信は試験で飛ばす)"
        "。V003・V006・V203・V205・X035・H417で送信、X035以外で受信を確認(2026-11-17)"),
    "USART 受信イベント (IDLE)": ("実装済", "onReceive(cb, onlyOnTimeout), setRxTimeout(), setRxFIFOFull()",
        "ESP32の形。IDLEのフラグで1シンボル、それ以上はloop()の後の配信(ch32rv_deliver.h)で数える。FIFOの代わりに受信バッファのバイト数(既定は半分)。IDLEは全USARTにある(EVTの例が無い系列も)"
        "。実機未確認"),
    "USART DMA": ("実装済", "setRxBufferSize(), setTxBufferSize()",
        "ESP32の名前(begin()の前)。その大きさのバッファをDMAが運ぶ: 受信は循環のDMAが割り込みなしで埋め続け(割り込みを止めても届く)、読む側がCNTRで位置を見る。あふれは古いものを上書きしてUART_BUFFER_FULL_ERROR。"
        "送信はwrite()が埋めたものを1回の転送で送り、次はTCの割り込みで。組み込みの64バイトまではその領域、それより大きければヒープ。チャネルはdevice-dataのdma.csv(H41xはDMAMUXで生成器が選ぶ)"
        "、ch32rv_dma_claim()でCH32RVAdcStream・CH32RVLogicCaptureと取り合い、取れない向きとRTSのフロー制御のときは割り込みの経路。全系列でビルドのみ(2026-11-17)"),
    "I2C": ("実装済", "Wire",
        "controllerはpolling、peripheral(slave)は割込み駆動で、1つのWireが両方を兼ねる。multi-masterのアービトレーション(負けたらやり直し)、10 bitのアドレス(`WIRE_10BIT`)"
        "、General Call、SMBusのPEC(2026-11-17、ベンチ未確認)。V205・X305/X315は端子ごとのAF番号を書く(未確認。プルアップの配線が要る)"),
    "SPI": ("一部実装", "SPI",
        "controllerはSPI。peripheral(slave)はCH32RVSPISlave(CS単位の転送、CSは任意の端子、1バイトごとに割込み。実機はV003/V103/V205/V307/X035/X315/L103、"
        "自分の端子をGPIOで叩く自己試験)。V205・X305/X315は端子ごとのAF番号を書く(V205・X315でSCKの波形とスレーブの自己試験を確認)。M103はSPI1のみ"),
    "ADC": ("実装済", "analogRead",
        "X305/X315はADC1〜4がpadを分け合うため`CH32RV_PIN_TO_ADC_INSTANCE`で切替。内部チャネルは`analogReadVref()`・`analogReadTemp()"
        "`・`CH32RV.getVddMillivolts()`(M030はシリコンに無い(RMに記載なし)、温度センサはV103/V20x/V205/V30x/V4x7/L103/M103/H41xのみ、"
        "工場の校正値の1点から換算)。`analogRead()`は変換器の値そのまま(arduino-esp32と同じ)。L103/M103のEVTと同じVDDA/2のオフセット補正は`analogReadCalibrated()"
        "`でかける(ほかの系列では`analogRead()`と同じ)。mVは`analogReadMilliVolts()`(arduino-esp32の名前。直前にVrefintで測った電源電圧で換算、M030は3300 mVと仮定。"
        "精度は未測定)。基準電圧は選べない(`analogReference()`は何もしない)。V003は10 bit。M030のソフト起動はEXTSEL[19:16]=0000(RM 8.3.3。2026-11-17までは他系列と同じ7<<17で予約値の1110を書いていた。"
        "M030のADCは実機で一度も変換していない)"),
    "DAC": ("実装済", "analogWrite(CH32RV_DACn_PIN)、CH32RVDac（三角波・ノイズ・DMA の再生、タイマーのトリガ）", "V303/V305/V307/V317/V407/V467のみ。padはdevice-data由来"),
    "TIM (PWM/tone)": ("実装済", "analogWrite/tone", "`tone()`はtimer割込みでpinをtoggle。使うtimerはvariantが選ぶ(`CH32RV_TONE_TIMER`)。V00x/X035/M030は空きが無く**PWMと共有**。PWMはTIM1〜5とTIM8〜10(V30x・V4x7・H41x)・TIM11〜12(H41x、2026-11-23)の、timerのチャネルが届くどの端子でも出す: 既定のピン、AFIOのremap先、V205・X305/X315・H41xの端子ごとのAF番号、相補出力CHxNの単独(反転しない)。端子の表はvariantの`CH32RV_TIMER_PADS`(device-data、既定のPWMが先)。別の経路へ移ると、そのtimerの古い経路のPWMは止まりLowになる。tone/Servoが使うTIM4/5は除く(`CH32RV_PWM_TIMER_MASK`)。既定ピンはV205のPA0・X315のPA4などで確認、remap先とCHxNはベンチ未確認(2026-11-17)。利用者向けのタイマーAPI(`timerBegin()`/`timerAlarm()`など、arduino-esp32 3.xの形、`CH32RVHwTimer.h`)とTickerライブラリ(arduino-esp32のAPI)はタイマー1本を丸ごと使う(ベンチ未確認)。timer管理はTIM1〜12(V30xのTIM8〜10、V4x7のTIM8、H41xのTIM8〜12)。CH32RVPwmTimerで届く全timerを1本ずつ実機で確認(signals::test_pwm_timers: H417のTIM1〜5・8〜12、V407のTIM1〜5・8、2026-11-23)。入力捕捉・エンコーダはCH32RVTimerInput(library)。ETR・DMAバーストは未実装。CH32RVLogicCapture(TIM+DMAでポートを取り込む)は全系列、実機はH415/H416/H417・V205・X315"),
    "LPTIM": ("実装済", "`CH32RVLowPowerTimer`", "L103・H41x。LSI/LSE で lightSleep() 中も数え、起床の線で起こす。端子の縁の数え(非同期はクロック無しで)、エンコーダー、PWM。H417で実機確認(2026-11-23、出力・エンコーダーは線が無く未確認)。L103はビルドのみ"),
    "DMA": ("一部実装", "CH32RVDma(library)", "CH32RVDma: メモリ間の写しと塗りつぶし(待つ形と、裏で動かしてコールバック)。CH32RVLogicOutput: タイマーの周期でポートのBSHRへパターン(1回・半分を詰め直して連続・DMAの最速。5系列で試験、2026-12-04)。周辺への転送は各ライブラリの中: HardwareSerialの`setRxBufferSize()`/`setTxBufferSize()`(全系列、USARTごとのチャネルはvariantの`CH32RV_SERIALn_DMA_RX`/`_TX`)、CH32RVLogicCapture(全系列、実機はH41xのみ)、CH32RVHsAdc(H41x)、CH32RVAdcStream(ADC1の連続取り込み。全系列、V4x7はDMA1のチャネル12、H41xはDMAMUXでDMA1のチャネル1。実機はX035/V307/V103/V205/V407/X315/H417)が使う。チャネルの取り合いは`ch32rv_dma_claim()`(internal/ch32rv_dma.h)"),
    "IWDG": ("実装済", "`CH32RV.wdtEnable/wdtFeed`",
        "X033/X035はLSIが無くHSI/1024で動く(X035・L103・V103・V307で実機確認)。M030はIWDGが無い"),
    "WWDG": ("実装済", "`CH32RV.wwdgEnable/wwdgFeed`",
        "PCLK1/4096/1〜8で数える7ビットのカウンタ。タイムアウト(最大`wwdgMaxTimeoutUs()`、48 MHzで約43 ms)・窓(早すぎる餌でリセット)・早期警告の割込み(コールバック)"
        "。`getResetReason()`はCH32RVResetReason::WindowWatchdogでIWDGと区別する。止められない。全12 familyでビルドのみ(2026-11-15、実機未確認)"),
    "RTC": ("一部実装", "time() / settimeofday() / `CH32RV.setAlarm`", "V103・V20x・V205・V30x・V4x7・L103/M103・X305/X315・H41x: time()とsettimeofday()がRTC(LSIを測って1 Hz、カウンタはUNIX秒)を読み書きし、リセットとスタンバイをまたいで時刻が残る。暦はPOSIX(localtime_r/mktime)。アラームは`CH32RV.setAlarm(time_t か struct tm, callback)`(割込みで1回、1秒単位)と`enableAlarmWakeup()`(休止を終える)。休止のアラームと同じレジスタを分け合う。V20x・V205・V307・L103で時刻を実機確認(2026-10-28)、H41xも動く。V103・V4x7・X305/X315とアラームのAPIはビルドのみ(2026-11-15)。X305/X315はBDCTLRが無くRTCEN/RTCSELがRTC_CTLRLにあり、アラームはEXTIの20番。LSE は RTC Clock メニュー（立たなければ LSI、2026-11-18。X305/X315 には LSE が無い）、校正は未対応"),
    "BKP (バックアップレジスタ)": ("実装済", "`CH32RV.getBackupRegister/setBackupRegister/backupRegisterCount`",
        "16ビットの語をindex(0から)で読み書き。DR1〜DR4はコアのもの(RTCの印、分周、settimeofday()のずれ)なので、DR5以降を出す: V103・V205・L103/M103は6語、"
        "V20x・V30x・V4x7は6か38語(DR42が残るかを石に聞く)。VBATがあれば電源断でも残る。H41x・X305/X315はBKPのデータレジスタが無く、.noinitのRAMの16語で代わる(チェック語つき。"
        "リセットでは残り、電源を切ると0に戻る。`backupRegistersKeepPower()`がfalse)。ビルドのみ(2026-11-15)"),
    "CRC": ("実装済", "`CH32RV.crc32`",
        "`CH32RV.crc32()`・`ch32rv_crc32()`(ch32rv_crc.h)。CRC-32/MPEG-2(多項式0x04C11DB7、初期値0xFFFFFFFF、反転と最後のXORなし)"
        "。語の部分をハードウェアで、端数とCRCの無い系列は16項目の表で同じ値を出す。前の結果から続けられる。selfapiの試験はビルドのみ(2026-11-17)"),
    "ECDC (AES/SM4)": ("実装済", "CH32RVEcdc", "AES-128/192/256とSM4、ECBとCTRのみ。TLS(mbedTLS)はsoftwareで計算している"),
    "OPA": ("一部実装", "CH32RVOpamp", "CH32固有。OPAは端子を指定して開ループ・PGA(内蔵の倍率)。端子と選択の値はRMから生成。M030は未(コンパレータは下の行)"),
    "TouchKey": ("一部実装", "touchRead / touchSetCycles",
        "arduino-esp32と同じ名前で生の数値。ADC1のTKey(CTLR1 bit24)、最短のサンプル時間とEXTTRIG切りで測る(EVTの長い設定のままでは4095か0)。何もつながない端子で範囲の半分前後になる充電時間を既定にした。"
        "V006・V007/M007・X033/X035・V20x・V30x(X035・V006・V203・V307で値を確認、指での向きはX035のみ)。"
        "TouchKeyの無いV002〜V005(V005にTKeyは無い)は、端子を入力プルのまま向きを変えて充電・放電する途中をADCで取る(SysTickでADCCLKの位相にそろえる、立ち上がりと立ち下がりの差で電源の揺れを打ち消す)。"
        "どの系列も触ると値が上がる(TKeyは最大値から数を引いて返す。X035で指で確認、しっかり触ると数が約30%下がる)。V003(UIAPduino)で指で確認、V005のビルドをV006で確認(2026-12-04)。L103は同じ手順で読めず、V205・H41xは別のTKEYブロックで未実装、"
        "V103は未確認"),
    "PIOC (プログラマブルIO)": ("実装済", "CH32RVPioc(library)", "X035/V205/H41x。.SのプログラムはコアのマクロでclangがアセンブルCH32RVPiocが読み込む。X035/V205はPIOCのSRAMの4 KiBを使うスケッチでだけ空ける。2026-11-19に3系列のベンチで確認"),
    "HSADC (高速ADC)": ("一部実装", "CH32RVHsAdc(library)", "H415/H416/H417。DMAで連続取り込み、USBで流す(HsAdcStream)"),
    "DFSDM (ΣΔフィルタ)": ("一部実装", "CH32RVDfsdm(library)", "PDMマイク、ΣΔ変調器の入力。sincフィルタ・2フィルタ・CKOUT/CKIN。H417で試験(2026-11-23)。ウォッチドッグ・検出・注入変換・DMAは未対応"),
    "USB (FS device/host)": ("一部実装", "`CH32RVUsbDevice` / `CH32RVUsbHost`",
        "stackは自前(TinyUSBは2026-10-20に撤去)。deviceはX035/X033とH417で実機確認、V103・V20x(USBFSとUSBD)・V30x・V205・L103/M103・M030はドライバがありビルドのみ(コントローラとドライバの一覧はdocs/usb.ja.md)"
        "。L103/M103・V20x/V30xはCPU ClockがUSBの作れる周波数のときだけ(メニューの項目に書いてある)。hostはX035(R8T6/C8T6/G8U6/G8R6、F8U6などはシリコンに無い)"
        "とUSBOTG_FSの系列(V20x・V30x・V205・L103/M103・M030・H41x)のUSBFS、V103の旧IP。X035 C8T6でESP32-S3相手に実機確認、ほかはビルドのみ。"
        "工場ISPへの切り替えはX033/X035(実機確認)とX305/X315(ビルドのみ)。ほかはBOOT_MODEが無いかH41xのように動かない"),
    "USB HS": ("一部実装", "`CH32RVUsbDevice`(`CH32RVUsbController::HighSpeed`)",
        "第1世代USBHS(V305/V307/V317、HSEが要る)と第2世代USBHS(V205・V407/V467・X305/X315・H41x)のdeviceドライバがあり、どれもビルドのみ。hostも両世代にある(第2世代はHSハブの先のFS・LSをsplitで。"
        "ビルドのみ)。V303はUSBHSが無い。H41xのUSBHSはSWDと端子を共有する"),
    "USB SS": ("一部実装", "`CH32RVUsbDevice`(`CH32RVUsbController::SuperSpeed`)",
        "H417/H416のUSBSS device。H417で実機確認(DFU、vendor bulkで194〜246 MB/s)。X315のdeviceはビルドのみ。等時の1間隔に複数burst（Mult 1〜2、"
        "`superSpeedBurst()`）はビルドのみ（試験 usb-ss-iso）。hostは未実装"),
    "ソフト USB（GPIO、LS device）": ("一部実装", "CH32RVSoftUsbDevice(library)", "V003・V00x・M007 の 48 MHz、D+ / D- は同じポートの 0〜7 の 2 本（setPins）。HID の feature report のフレームでの双方向のバイト列（5153 B/s・転送の失敗 0、UIAPduino で実機確認 2026-12-02）。V00x / M007 はビルドのみ"),
    "USB PD": ("一部実装", "`CH32RVUsbPd`(library: `USBPD`、`USBPDSource`)",
        "sinkとsource。X035のsinkは実機確認、L103/M103・V205・X305/X315・H41x・M030はビルドのみ(CCの端子と設定はlibraries/CH32RVUsbPd/README.ja.md)"
        "。X033はCCの端子が無い。M030はUSBPD0(PA0/PA1)だけ(比較器のビットが別。USBPD1は未対応)"),
    "CAN": ("未実装", "-", ""),
    "Ethernet": ("一部実装", "`ETH`(Network library)",
        "H417の内蔵MAC+10/100 PHY(`NetworkEthernet.h`)。DHCP〜HTTPSまで実機確認(TCP 20/24 Mbit/s、docs/network-stack.ja.md)"
        "。H415/H416はETHが無い。V307・V407・V208も実機で通る(V208は2026-11-03、TCP 9.3/8.1 Mbit/s、TLSは無し)。V467・V317・V203RBはEVTから移してビルドのみ(V208/V203RBはHCLK 60/120 MHzが要り、"
        "CPU Clock `60MHz`を選ぶ。既定の96 MHzでは`begin()`がfalse)"),
    "I2S": ("実装済", "`I2SClass`(I2S library、ESP_I2Sの形)", "I2S2・I2S3。マスターの出力か入力(SPIのI2Sは半二重)、16/24/32 bit、Philips/左詰め/右詰め/PCM、MCK。DMAの2つの半分。H417で実機確認(2026-11-23、送受信)。V30x・V4x7はビルドのみ。スレーブは未対応"),
    "SDIO": ("実装済", "SD_MMC",
        "SD_MMC library。SD(SDSC/SDHC/SDXC)は1/4 bit、high speed(CMD6、50 MHz)、MMC/eMMCは1/4/8 bit(EXT_CSDのBUS_WIDTH、"
        "HS_TIMING)。ブロックはDMA(取れないときはCPU)。端子はvariantの表(V4x7のremap、H41xのAF)。4 bit・20 MHzはH417で実機確認、DMA・high speed・MMC・remap・AFは2026-11-17に実装(ビルドのみ)"
        "。H416はdevice-dataにD0の端子が無く使えない"),
    "FSMC/FMC": ("未実装", "-", "H417のFMCはSDRAMも扱う"),
    "SDMMC": ("未実装", "-", "H417。host(HS200/HS400)とSDIO slave"),
    "SAI (音声)": ("一部実装", "I2S(library)", "端子がSAIのものならI2Sライブラリが使う。標準とTDM、送受信。H417で試験(2026-11-23)。SPDIF・AC'97・ブロックの同期は未対応"),
    "SWPMI": ("未実装", "-", "NFC/UICCのSWP master"),
    "UHSIF (高速パラレル)": ("一部実装", "CH32RVUhsif(library)",
        "8/16/32 bitの入力・内部クロックだけ(スレーブのモード、出力、外部クロックは未対応)。レジスタは非公開で、実測から作った(docs/h417-uhsif.ja.md)。CH32RVLogicCaptureのbegin(CH32RVLogicUhsif::Data)"
        "が使う"),
    "SerDes": ("未実装", "-", "1.5 Gbpsの差動リンク"),
    "QSPI": ("実装済", "CH32RVQspi(library)", "段ごとに1・2・4線、2つ目のフラッシュ、mode 0/3。メモリマップはH41xのQSPI1だけ。V205で試験(2026-11-23)"),
    "PSRAM": ("未実装", "-", ""),
    "I3C": ("未実装", "-", ""),
    "DVP (カメラ)": ("未実装", "-", "パラレル入力(8〜12 bit、外部PCLK)の候補。docs/unused-peripherals.ja.md"),
    "LTDC (LCD)": ("一部実装", "CH32RVLtdc(library)", "2レイヤー・背景色・8形式。H417で試験(2026-11-23)。V4x7はレイヤー1枚・Ethernet のPLLでビルドのみ"),
    "GPHA (2D DMA)": ("一部実装", "CH32RVGpha", "fill・copy（形式の変換）・blend・CLUT"),
    "ARGB (LEDドライバ)": ("実装済", "`rgbLedWrite` / `ch32rv_rgb_led_write`",
        "ARGBの端子(V4x7はPA15、X3x5はPA15・PD3・PD4)では同じ関数がブロックとDMAで送り、割り込みを止めない(2026-11-17、ビルドのみ)。ほかの端子と系列はソフト(arduino-esp32の名前、"
        "どの端子でも、全系列、2026-11-17)"),
    "RNG": ("実装済", "`ch32rv_random`",
        "`ch32rv_random()`・`ch32rv_fill_random()`(arduino-esp32の`esp_random()`・`esp_fill_random()`)。TLS(mbedTLS)"
        "とTCPの乱数にも使う(`ch32rv_rng_read`)。回路の無い系列ではUIDと時刻を混ぜたソフトの値(暗号には使えない)。`random()`はArduinoのとおり再現できる疑似乱数のまま(`randomSeed(ch32rv_random()"
        ")`)。selfapiの試験はビルドのみ(2026-11-17)"),
    "BLE": ("除外", "-", "V208のみ。ユーザーの判断で作らない(2026-11-14)"),
    "SDI print (debug出力)": ("実装済", "SerialSDI(library)", "送信のみ"),
    "DMDATA mailbox (debug出力)": ("実装済", "SerialDMDATA(library)", "双方向。SerialSDIと同時使用不可"),
    "DMSEQ console (debug出力)": ("実装済", "SerialDMSeq(library)", "双方向。通し番号とCRC-8を使用"),
    "V5F (2つ目のコア)/HSEM/IPC": ("実装済", "CPU Core menu, setup1()/loop1(), CH32RV.startV3F(), CH32RV.hsem*()/ipc*()",
        "H417。スケッチはV5Fで動き、V3Fを2つ目のコアとして使える(例DualCoreV3F・DualCoreMessages)。V3Fは割り込みとV5Fの使わない周辺(Serial1など)を使える。"
        "HSEM・IPCの公開API(2026-11-17、ビルドのみ)。V3Fのヒープ、V3Fを外から止める仕組みは未"),
    "FreeRTOS": ("未実装", "-", "coreはbare metal(ADR-0006)。portはcoreと独立したlibraryとして作る"),
    "RT-Thread": ("未実装", "-", "coreはbare metal(ADR-0006)。portはcoreと独立したlibraryとして作る"),
    "HarmonyOS": ("未実装", "-", "coreはbare metal(ADR-0006)。portはcoreと独立したlibraryとして作る"),
    "TencentOS": ("未実装", "-", "coreはbare metal(ADR-0006)。portはcoreと独立したlibraryとして作る"),
    "TIM 入力捕捉": ("実装済", "CH32RVTimerInput(library)",
        "`CH32RVPulseCapture`: PWM入力モードで周期とHighの時間(割込みなし、`read()`で最新の1周期)。端子はtimerのCH1/CH2(どの経路でも)。実機はV003/V006/V103/V203/V205/V307/L103/X035/X315/H417(既定の経路)"
        "。`CH32RVInputCapture`: エッジごとの時刻(64ビット)をキュー(8個)かcallbackで、どのチャネル・経路でも(CHANGEはペアのチャネルと2つで立ち上がりと立ち下がりを別々に捕捉)"
        "。`timerPulseIn()`: `pulseIn()`をtimerの捕捉で(1 µsの刻み、選んで使う。`pulseIn()`はsoftwareのまま)。2026-11-17の追加分はベンチ未確認"),
    "TIM エンコーダ": ("実装済", "CH32RVTimerInput(library)",
        "`CH32RVEncoder`: エンコーダモードでx4/x2/x1、64ビットの数(桁あふれは更新割込みで数える)。名前はESP32Encoderに合わせた。timerのCH1/CH2の端子(どの経路でも、"
        "A・Bが同じtimerと経路)。実機は入力捕捉と同じ10系列(V205はEVTに例が無く欄は空だが、実機で動いた)"),
    "TIM 相補PWM・デッドタイム・ワンパルス": ("実装済", "CH32RVTimerOutput(library)",
        "`CH32RVComplementaryPwm`: CHxとCHxN(半ブリッジの上下、デッドタイムはDTGの段に丸める、ブレーキ入力BKINで両方Low、`resume()`)。`CH32RVOnePulse`: ワンパルス(`fire()"
        "`か、同じtimerのCH1/CH2のエッジでハードが開始)。`CH32RVOutputCompare`: 出力比較(ACTIVE/INACTIVE/TOGGLE/FORCE、一致のcallback)"
        "。端子はどの経路でも。非対称デッドタイム(M030・H417)、6ステップ・位相シフトは未実装。ベンチ未確認(2026-11-17)"),
    "ADC 連続・DMA・トリガ": ("一部実装", "CH32RVAdcStream(library)",
        "自走の連続変換をDMAの2面バッファで受ける(1〜6本、全系列)。タイマーのトリガ(`beginTimer()`: 系列のトリガ源の空いたタイマー、TRGOかコンペア。周期は正確で、自走の下限より遅くもできる)"
        "と端子の縁のトリガ(`beginExternal()`: 多くの系列でビット11の端子、X305/X315はビット12、V00xはPD3/PC2、M030はPA14/PB6)、`conversions()"
        "`。arduino-esp32の`analogContinuous()`(タイマーで回し、フレームごとの平均)もコアにある。2026-11-17、ビルドのみ。注入変換は未実装"),
    "ADC アナログウォッチドッグ": ("未実装", "-", ""),
    "ADC デュアル": ("未実装", "-", "ADC1とADC2の同時・交互変換"),
    "コンパレータ": ("一部実装", "CH32RVComparator", "OPAの中の比較器(CMP)。端子を指定、read()、出力端子のattachInterrupt、ヒステリシス、H41xの内部基準。V00xはV007/M007のみ。ブレーキ・起床・タイマー入力、M030は未"),
    "PVD (電圧検出)": ("一部実装", "`CH32RV.setLowVoltageDetect` / `isLowVoltage`",
        "VDDが閾値(データシートの下がるときの代表値、系列ごとに4〜8段)を下回るとコールバック。休止からの起床は`enableExtiLineWakeup(CH32RV_EXTI_PVD)`。ビルドのみ(2026-11-17)"
        "。H41xはPVDの割込みが無く未対応、V004/V007/M007はdevice-dataに段が無く未対応"),
    "MCO (クロック出力)": ("未実装", "-", "クロックを端子に出す。ベンチでクロックを測るのにも使える"),
    "HSE (外部水晶)": ("一部実装", "Clock Sourceメニュー",
        "`clocksrc=crystal`でCPU Clockの同じ周波数をEVTの前提の水晶(V00x 24 MHz、V103/V20x/V205/V30x/L103/M030 8 MHz、X305/X315 20 MHz、"
        "V407/V467 25 MHz、V208 32 MHz。EVTの回路図のY1も同じ)から作る。V208は`crystal`が既定。水晶が立たなければHSIで同じ周波数。`CH32RV.getClockSource()"
        "`。V003/V006/V103/V203/V205/V307/L103で実機確認(2026-10-28)。V208(2026-11-03、runtime・uart・synckit・flash・logic)"
        "でも実機確認。H41x は 25 MHz で `crystal` が既定(UHSIF・HSADC の速さが HSI の約 1% のずれから正確になる。H417 で実機確認、2026-11-14: `getClockSource()"
        "` が HSE、10 kHz の PWM が UHSIF で 312.5 サンプル/半周期、HSI では 315)。M030・X305/X315・V407/V467は2026-11-17に入れた(ビルドのみ、"
        "実機で未確認)。X3x5とV4x7はEVTのHSEの設定の手順をそのまま書く(X3x5のPLLはUSBHSのPLL、V4x7の60/120 MHzは水晶からのUSBHSのPLL。HSIのときはメインのPLL)"
        "。V4x7の20 MHzは水晶(25 MHz)と周波数が違うのでHSIのまま。H41xの25 MHzの項目はHSEをそのままSYSCLKにする。M030はUSBのPLL(×18)も水晶が立っていれば水晶から作る。"
        "selfcheck::test_clock_sourceで確かめる。X035にHSEは無い"),
    "PMP (メモリ保護)": ("未実装", "-", ""),
    "FPU": ("実装済", "float/double", "単精度のFPU。`-march`のfでコンパイラが使う"),
    "ICache": ("実装済", "-", "起動時にEVTと同じCORECFGRを書く"),
    "RAM実行": ("実装済", "CH32RV_RAMFUNC", "関数に付けるとRAMに置く(.highcode、起動時に.dataと一緒に写す)。その大きさ分のRAMを使う。H41xは全部RAMで動き、V5Fでは付けた関数がITCMの先頭に優先して入る"),
    "AWU (自動起床)": ("実装済", "CH32RV.enableTimerWakeup",
        "休止からのタイマー起床に使う(V003・V00x・M030はPWRの中、X035は別のブロック)。LSIで動くもの(V00x・M030)は起動後最初の休止で速さを測る。M030は分周が51000固定で約150 ms単位"),
    "LVDS": ("未実装", "-", "V205。用途は未確認(ch32-device-dataに問い合わせ中)"),
    "オプションバイト": ("未実装", "-", "読み出し保護、NRSTの端子をGPIOにする設定など。書き込みツール(ch32rv)の範囲とも重なる"),
}



# The cells. Each family gets a mark for *this core on that family*, not just
# "EVT has an example": a row's state is the default for every family with an
# EVT example, and CELLS overrides it where a family differs (or where EVT has
# no example but the core works anyway, e.g. SysTick on V407).
#
#   ●  使える                 ◐  一部だけ(備考)
#   ○  siliconにあるが未実装  −  coreでは提供しない
#   空欄  EVTに例が無い(siliconに無いとは限らない)
MARK = {"実装済": "●", "一部実装": "◐", "未実装": "○", "除外": "−"}

ALL = "*"
CELLS = {
    "GPIO": {ALL: "●"},
    "EXTI (外部割込み)": {ALL: "●"},
    "PVD (電圧検出)": {"V003": "●", "V00x/M007": "◐", "V103": "●", "V203/V208": "●", "V205": "●",
                       "V303/305/307/317": "●", "V407/V467": "●", "L103/M103": "●", "X033/X035": "●",
                       "X305/X315": "●", "H415/H416/H417": "○"},
    "PFIC (割込みコントローラ)": {ALL: "●"},
    "SysTick": {ALL: "●"},
    "RCC (クロック)": {ALL: "◐"},
    "HSE (外部水晶)": {"V407/V467": "◐", "M030": "◐", "X305/X315": "◐", "H415/H416/H417": "◐"},
    "ADC": {ALL: "●"},
    "USB (FS device/host)": {"V103": "◐", "V203/V208": "◐", "V303/305/307/317": "◐", "X033/X035": "●",
                             "V205": "◐", "L103/M103": "◐", "M030": "◐", "H415/H416/H417": "◐"},
    "USB HS": {"V303/305/307/317": "◐", "V205": "◐", "V407/V467": "◐", "X305/X315": "◐", "H415/H416/H417": "◐"},
    "USB PD": {"X033/X035": "◐", "V205": "◐", "L103/M103": "◐", "M030": "◐", "X305/X315": "◐", "H415/H416/H417": "◐"},
    "USB SS": {"H415/H416/H417": "◐", "X305/X315": "◐"},
    "ソフト USB（GPIO、LS device）": {"V003": "◐", "V00x/M007": "◐"},
    "TouchKey": {"V003": "◐"},
    "Ethernet": {"H415/H416/H417": "◐", "V203/V208": "◐", "V303/305/307/317": "◐", "V407/V467": "◐"},
    "FLASH (自己書き換え)": {ALL: "●"},
    "RAM実行": {ALL: "●"},
    "HSADC (高速ADC)": {"H415/H416/H417": "◐"},
    "V5F (2つ目のコア)/HSEM/IPC": {"H415/H416/H417": "●"},
    "ADC 連続・DMA・トリガ": {ALL: "◐"},
    # ch32-device-data lists a DAC block for V103, but no V103 part has one (parts.csv; asked upstream).
    "DAC": {"V103": ""},
    # No BKP data registers there: a .noinit record stands in (STATUS's note).
    "BKP (バックアップレジスタ)": {"X305/X315": "◐", "H415/H416/H417": "◐"},
    # The AWU of V003 / V00x / M030 sits in PWR, which the scan cannot see.
    "AWU (自動起床)": {"V003": "●", "V00x/M007": "●", "M030": "●", "X033/X035": "●"},
    "FPU": {"V303/305/307/317": "●", "X305/X315": "●", "H415/H416/H417": "●"},
    "SDI print (debug出力)": {ALL: "●"},
    "DMDATA mailbox (debug出力)": {ALL: "●"},
    "DMSEQ console (debug出力)": {ALL: "●"},
    "OPA": {"V003": "●", "V00x/M007": "●", "V203/V208": "●", "V205": "●", "V303/305/307/317": "●", "V407/V467": "●", "L103/M103": "●", "M030": "○", "X033/X035": "●", "H415/H416/H417": "●"},
    "DFSDM (ΣΔフィルタ)": {"H415/H416/H417": "●"},
    "コンパレータ": {"V00x/M007": "●", "V205": "●", "L103/M103": "●", "M030": "○", "X033/X035": "●", "H415/H416/H417": "●"},
    "LTDC (LCD)": {"H415/H416/H417": "●"},
    "GPHA (2D DMA)": {"H415/H416/H417": "●"},
}

# Rows that are not an EVT directory: features of the core itself.
EXTRA_ROWS = [
    ("DMDATA mailbox (debug出力)", "debug"),
    ("DMSEQ console (debug出力)", "debug"),
    ("V5F (2つ目のコア)/HSEM/IPC", "basic"),
    # Only in ch32-device-data's register blocks (no EVT example).
    ("AWU (自動起床)", "basic"),
    ("オプションバイト", "basic"),
    ("LVDS", "comm"),
    # USB bit-banged on GPIO (a library; no USB block).
    ("ソフト USB（GPIO、LS device）", "usb"),
]


def cell(name: str, heading: str, family: str, present: dict) -> str:
    over = CELLS.get(name, {})
    if heading in over:
        return over[heading]
    if ALL in over:
        return over[ALL]
    if not present.get(name, {}).get(family):
        return ""
    state = STATUS.get(name, ("未実装", "-", ""))[0]
    return MARK[state]

def scan(evt_root: pathlib.Path) -> dict:
    """{display name: {evt family: True}} from the EVT example directories."""
    present: dict = {}
    missing = []
    for family, _series in EVT_FAMILY:
        exam = evt_root / family / "EVT" / "EXAM"
        if not exam.is_dir():
            missing.append(str(exam))
            continue
        for entry in sorted(exam.iterdir()):
            if not entry.is_dir():
                continue
            for (where, prefixes), (row, _group) in SUBFEATURES:
                if entry.name != where:
                    continue
                if any(sub.is_dir() and sub.name.startswith(prefixes) for sub in entry.iterdir()):
                    present.setdefault(row, {})[family] = True
            if entry.name in IGNORED:
                continue
            known = PERIPHERALS.get(entry.name)
            if known is None:
                print(f"note: {family}: unclassified EVT directory "
                      f"{entry.name!r}", file=sys.stderr)
                continue
            present.setdefault(known[0], {})[family] = True
    if missing:
        raise SystemExit("EVT trees not found:\n  " + "\n  ".join(missing))
    return present


def scan_blocks(tables: pathlib.Path, present: dict) -> None:
    """Add what ch32-device-data's register blocks show (index/register_blocks.csv)."""
    import csv
    families = {f for f, _s in EVT_FAMILY}
    with open(tables / "index" / "register_blocks.csv", newline="") as fh:
        for r in csv.DictReader(fh):
            row = BLOCK_ROWS.get(r["type"])
            if row and r["family"] in families:
                present.setdefault(row, {})[r["family"]] = True


def render(present: dict) -> str:
    families = [f for f, _s in EVT_FAMILY]
    order = {}
    for name, group in list(PERIPHERALS.values()) + [row for _k, row in SUBFEATURES] + EXTRA_ROWS:
        order.setdefault(group, [])
        if name not in order[group]:
            order[group].append(name)

    out = ["# ペリフェラル対応表(family別)", "",
           "**生成物**: `tools/generate/peripheral_matrix.py`が"
           "EVTの`EXAM/`ディレクトリ一覧から作ります。手で編集しないでください。",
           "",
           "```",
           "uv run --no-project python tools/generate/peripheral_matrix.py \\",
           "    --evt-root ~/dev_wch --tables ~/dev_wch/ch32-device-data --out docs/peripheral-support.ja.md",
           "```", "",
           "列はfamily(EVTの単位)ごとで、セルは**このcoreがそのfamilyで使えるか**です。"
           "siliconにあるかどうかは、EVTに**そのペリフェラルの例があるか**(例の中の"
           "サブフォルダ、たとえば`RCC/MCO`や`TIM/Encoder`も含む)と、"
           "`ch32-device-data`の`index/register_blocks.csv`に**レジスタのブロックがあるか**の"
           "どちらかで判断しています(EVTは**参照のみ**で、このrepositoryには取り込みません)。",
           "family内のseriesで違うところ(V303にUSBHSが無い、X305にSPI1が無いなど)は備考に書きます。",
           "",
           "「状態」と各セルはこのcoreの実装状況で、生成ではなく"
           "`peripheral_matrix.py`の`STATUS`と`CELLS`で維持管理しています。"
           "実機で確かめた範囲は[test-coverage.ja.md](test-coverage.ja.md)を見てください。",
           "",
           "| 記号 | 意味 |", "|---|---|",
           "| ● | 使える |",
           "| ◐ | 一部だけ使える(備考に記載) |",
           "| ○ | siliconにあるが未実装 |",
           "| − | 作らないと決めたもの(ユーザーの判断。今はBLEだけ) |",
           "| 空欄 | EVTに例が無く、レジスタのブロックも無い |", "",
           "**空欄は「siliconに無い」とは限りません**。EVTに例が置かれていないだけの"
           "こともあります。実装する前に"
           "reference manualか`ch32-device-data`で裏を取ってください。", "",
           "| 状態 | 意味 |", "|---|---|",
           "| 実装済 | 公開APIと実装がある |",
           "| 一部実装 | 備考に記載した範囲だけ実装がある |",
           "| 未実装 | siliconに機能はあるがcoreの公開API/実装がない |",
           "| 除外 | 作らないと決めたもの(ユーザーの判断。今はBLEだけ)。ほかはすべて作る。"
           "未実装の一覧と順番は[unimplemented.ja.md](unimplemented.ja.md) |", ""]

    for group, title in GROUPS:
        names = order.get(group, [])
        if not names:
            continue
        out.append(f"## {title}")
        out.append("")
        out.append("| ペリフェラル | 状態 | Arduino API | " +
                   " | ".join(s for _f, s in EVT_FAMILY) + " | 備考 |")
        out.append("|---|---|---|" + "---|" * len(families) + "---|")
        for name in names:
            state, api, note = STATUS.get(name, ("未実装", "-", ""))
            cells = [cell(name, heading, f, present) for f, heading in EVT_FAMILY]
            out.append(f"| {name} | {state} | {api} | " +
                       " | ".join(cells) + f" | {note} |")
        out.append("")

    out += ["## この表の使いかた", "",
            "- 状態は repository 内の実装範囲を表します。",
            "- series列が空欄のペリフェラルは、そのfamilyの silicon に無いか"
            "EVTに例が無いかのどちらかです。実装するときは"
            "`ch32-device-data`側でも裏を取ってください。", ""]
    return "\n".join(out)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--evt-root", type=pathlib.Path, required=True,
                    help="directory holding the per-family EVT trees")
    ap.add_argument("--tables", type=pathlib.Path, required=True,
                    help="a ch32-device-data checkout (index/register_blocks.csv)")
    ap.add_argument("--out", type=pathlib.Path, required=True)
    args = ap.parse_args()
    present = scan(args.evt_root.expanduser())
    scan_blocks(args.tables.expanduser(), present)
    text = render(present)
    args.out.write_text(text, encoding="utf-8")
    print(f"wrote: {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
