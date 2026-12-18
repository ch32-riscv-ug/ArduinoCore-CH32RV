# 未実装の機能（2026-11-14）

機能は基本すべて作ります。作らないのは特殊なもの（今は BLE だけ）で、それはユーザーが決めます（2026-11-14）。
実装が無いこと、実機や相手が無いことは、外す理由にしません。確かめる機材が無いものも先に実装し、試験（sketch と pytest）と
配線の案を用意して「配線待ち」にします（[テスト計画](../../tests/TEST_PLAN.ja.md) の「試験の段階と役割」）。

この一覧は、対応表・各 README・FEATURE_CANDIDATES・ADR・TODO・coverage・EVT の例とレジスタの一覧を突き合わせた棚卸しです
（行ごとの根拠は棚卸しの元の表にあり、主なものを「根拠」に残しました）。「対象外」「範囲外」「不要そう」と書かれていたものも
未実装として数えています。

- **決定済み・保留**: ユーザーが過去に「作らない」「今はやらない」と決めたものは、その決定のまま（優先の欄に書く）。作る対象には
  しない（2026-11-17、ユーザー: 実装しないことにしたはず）。
- **優先**（案。ユーザーと決める）: 1 = Arduino の利用者がよく使う API と、今の実装の穴（系列の抜け、ライブラリの片側だけ）。
  2 = ほかのペリフェラルと機能。範囲を広げるもの（RTOS の port、互換層、別アーキテクチャなど）は「対象外（今は足さない）」で、要望や必要が出たら個別に見直す（2026-12-18、ユーザー）。
  未実装はどれも、実装済みの機能の磨き込みより先に置きます。
- **試験**: 自動 = 常駐ベンチか CI で回せる（DUT の自己検査、OEP プローブ、PC・Pico・ESP32・CH32RV どうしの対向）。
  単発 = 計測器や専用の機材を人が用意して測る（日付と条件を文書に残す）。単発→自動 = 立ち上げは単発、通ったら自動にする。

## クロック・電源・システム

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| HSE（外付け水晶）の残りの系列 | M030、X315（X305）、V407/V467 | 実装済み（2026-11-17、ビルドのみ。水晶は EVT の前提と回路図の Y1: M030 8 MHz、X3x5 20 MHz、V4x7 25 MHz。X3x5・V4x7 は EVT の HSE の手順。V4x7 の 20 MHz は HSI のまま。selfcheck::test_clock_source を clocksrc=crystal で流す） | 単発→自動 | 水晶の載った板（EVT 板）。自己（selfcheck-clocks で RCC を読む＋時間の速さ） | PS:62, PM:294 |
| HSE の周波数の選択（EVT の前提以外の水晶） | HSE のある全系列 | 2 | 単発→自動 | 別の周波数の水晶の板。自己 | ../README.ja.md:49 |
| HSI の外での MCO（クロック出力） | 全 12 family | 実装済み（2026-11-19、`CH32RV.setClockOutput(CH32RV_MCO_SYSCLK / _HSI / _HSE / _PLL …)`。源の名前・値・端子は生成の `CH32RV_MCO_*`（registers.csv の CFGR0 の MCO、pinout の RCC MCO）。X035 の PB9 に HSI（48 MHz）が出ることをプローブで確認。system::test_clock_output は 25 MHz 以下の源を 100 MS/s で判定し、V003（v003f4p6、PC4 の 24 MHz）で通る（2026-11-19）。ほかの台は MCO の端子に試験で使える線が無いか、源が 25 MHz より速い） | 自動 | プローブ 1 本（周波数を測る） | PS:61, PM:292 |
| 実行中のクロック変更 | 全系列 | 決定済み: 作らない（SYS-05） | — | 自己（変更前後で millis・Serial・PWM の selfcheck） | PS:40, FC:33 |
| H41x・X305 の CPU Clock メニュー | H415/H416/H417、X305 | 実装済み（2026-11-17、ビルドのみ。H41x は V5F / V3F の組で 400/100（既定）・200/50・25/25 MHz、F_CPU は CPU Core で決まる。X305 は X315 と同じ 240 / 20 MHz） | 自動 | 自己（selfcheck） | PS:40, TODO:504 |
| HSI / LSI の校正（トリム）API | V103、V20x、V205、V30x、V407、L103、M030、H417 | 実装済み（2026-11-18、`getHsiTrim()` / `setHsiTrim()` / `calibrateHsi()`（LSE を基準）。LSI は RTC が起動時に測る。V203・V103 で selfcheck::test_hsi_calibration（rtcclock=crystal）） | 自動 | 自己（HSE か RTC と比べる）、またはプローブで周波数 | EVT RCC/HSI_Calibration, RCC/LSI_Calibration |
| LSE（32 kHz 水晶） | RTC のある系列 | 実装済み（2026-11-18、RTC Clock メニュー。立たなければ LSI。`CH32RV.getRtcClock()`。V103 の EVT・V203・H417 の台で立つことを確かめた。水晶の無い板で LSI に戻る道は実機では未確認。X305/X315 には LSE が無い（RTC は LSI か HSE ÷512） | 単発→自動 | LSE の載った板。自己 | PS:53 |
| PVD（電圧低下の検出・割込み・起床） | V003〜H417 の 11 family | 実装済み（2026-11-17。`CH32RV.setLowVoltageDetect(mV, cb)` / `clearLowVoltageDetect()` / `isLowVoltage()` / `getLowVoltageLevel()`、起床は `enableExtiLineWakeup(CH32RV_EXTI_PVD)`。H41x は PVD の割込み（EXTI の線）が無く、V004 / V007 / M007 は device-data に段が無いので未対応のまま） 実機で通った系列（2026-11-19 の集計）: L103・V003・V006・V103・V203・V205・V407・X035。 | 単発→自動 | 自己（selfexti::test_pvd: 閾値を VDD の上と下に。3.3 V の板で上にできるのは V003・V103・X035）。本当の低下は可変電源（VDD を下げる。単発） | PS:60, PM:290 |
| 休止（lightSleep / deepSleep）の残りの系列 | M030、X315（X305）、V407/V467 | 実装済み（2026-11-15。V4x7・X3x5 は RTC のアラーム、M030 は AWU。V103 は 2026-11-18 に実機で通った: 1 秒未満の端数の WFI が SysTick で終わらないので起きたまま待つ。selfsys・selfexti・system） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・V208・V307・V407・X035・X315。 | 自動 | プローブ（端子で起こす・時間を測る）。system::test_sleep、selfsys::test_light_sleep | libraries/CH32RV/README.ja.md |
| 周辺を動かしたままの休止 | 全系列 | 2 | 実装済み（2026-11-23、`CH32RV.idle(ms)`: CPU だけ WFI、周辺と割り込みは動いたまま（STM32LowPower の LowPower.idle の意味）。selfsys::test_idle が V203・V103・H417 で通る。V003 は試験のタイマーが Flash に入らず idle の時間だけ） | プローブ | FC:31 |
| Standby の RAM 保持・低電圧の形 | V20x、V205、V30x、V407、L103 | 2 | 単発→自動 | プローブ（起床）＋電流計 | PS:41, EVT PWR/Standby_RAM_Mode・Standby_RAM_LV_Mode・Standby_RAM_Application |
| 停止モード 3（LPDS=1、FLASH_LP） | L103/M103、V205 | 2 | 単発→自動 | 電流計、プローブ | TODO:191 |
| VDD12 の外部給電・低消費の Stop | H417、X315 | 2 | 単発 | 外部 1.2 V 電源の板（手作業） | EVT PWR/VDD12_ExternPower・VDD12_ExternPowerInStopLP |
| 過電圧保護（OVP）の設定 | M030 | 2 | 単発 | 可変電源（壊す試験に近い。専用チップ） | docs/adr/0017-option-byte-menus.ja.md:23, EVT CH32M030 PWR/PWR_OVP |
| RTC の残りの系列 | H41x、V4x7、X315、V103 | 実装済み（H41x は 2026-11-14。V4x7・X3x5・V103 は 2026-11-15） 実機で通った系列（2026-11-19 の集計）: H417・L103・V103・V203・V205・V208・V307・V407・X315。 | 自動 | 自己（selfsys::test_rtc） | PS:53 |
| RTC のカレンダー・アラームの公開 API | RTC の系列 | 実装済み（2026-11-15。暦は POSIX、`CH32RV.setAlarm()`・`enableAlarmWakeup()`） 実機で通った系列（2026-11-19 の集計）: H417・L103・V103・V203・V205・V208・V307・V407・X315。 | 自動 | 自己＋プローブ。system::test_rtc_alarm、selfsys::test_rtc_alarm | libraries/CH32RV/README.ja.md |
| RTC の校正・校正クロック出力 | V103、V20x、V205、V30x、V407、H417、X315 | 実装済み（2026-11-18、`setRtcCalibration(ppm)`（分周＋CAL、V103・H41x・X3x5 は分周だけ）と `setRtcOutput()`（TAMPER に ÷64・アラーム・秒）。selfcheck::test_rtc_calibration / test_rtc_output を V203・V103・H417 で（rtcclock=crystal,clocksrc=crystal）） | 自動 | プローブ（1 Hz / 512 Hz を測る） | EVT RTC/RTC_Calibrations, RTC/RTC_OutputCalibrateClock（V205） |
| BKP の公開 API | RTC の系列 | 実装済み（2026-11-15。`CH32RV.get/setBackupRegister()`。H41x・X3x5 は .noinit の RAM） 実機で通った系列（2026-11-19 の集計）: H417・L103・V103・V203・V205・V208・V307・V407・X315。 | 自動 | 自己（リセットをまたいで読む）。system::test_backup_registers、selfsys::test_backup_registers | libraries/CH32RV/README.ja.md |
| WWDG | 全 12 family | 実装済み（2026-11-15、`CH32RV.wwdgEnable()`。2026-11-19 に V203・H417・X035 で system::test_window_watchdog が通った） | 自動 | 自己（窓の外で餌→リセット理由）とプローブ（餌からリセットまで）。system::test_window_watchdog、selfsys::test_window_watchdog | libraries/CH32RV/README.ja.md |
| IWDG のオプションバイト（Watchdog Auto Start メニュー）の残り | V103、H41x | 実装済み（H41x は 2026-11-20、V103 は 2026-12-17。V103 は 3-1 の v103r8t6 で on にして USER が FE、off で FF に戻り、ほかのオプションバイトは元のまま） | 自動 | 自己（書き換えと戻し） | docs/adr/0017-option-byte-menus.ja.md:21 |
| PFIC の割込み優先度の設定 | 全系列 | 実装済み（2026-11-17。`ch32rv_priority.h` の `ch32rv_irq_set_priority()`、コアの割り込みとの約束は CH32RV の README） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・V307・V407・X035・X315。 | 自動 | 自己（タイマー 2 本で入れ子を確かめる）。selfapi::test_priorities | libraries/CH32RV/README.ja.md |
| VTF（高速割込み）、割込みの入れ子、ベクタを RAM へ | 全系列 | 一部済み（VTF は 2026-11-19 に `ch32rv_irq_set_fast()`、H417・V203・X035・V006 で selfapi::test_vtf。入れ子は `ch32rv_irq_set_priority()`（selfapi::test_priorities）。ベクタの RAM 化の目的（実行時にハンドラーを付ける）は 2026-11-20 に `ch32rv_irq_attach()` / `ch32rv_irq_detach()` で済み: 表は動かさず、Default_Handler から mcause で振り分ける（X035・V003・V203・H417 で selfapi::test_irq_attach）。残り: V103 の VTF（別の形）） | 自動 | 自己（遅延を SysTick で測る） | EVT INT/Interrupt_VTF, INT/VectorInRAM |
| オプションバイト（読み出し保護・書き込み保護・DATA0/1・START_MODE・STANDYRST/STOPRST・USARTDLEN 等・PORCTR・RST_PIN_SEL・CFGCANM） | 全 12 family | 2 | 自動 | 自己（読み戻し）。保護は解くとフラッシュが消えるので専用チップ | PS:69, PM:308 |
| PMP（メモリ保護） | V20x、V30x、V4x7、L103、X035、H41x | 2 | 自動 | 自己（禁止域に触れて例外） | PS:63, PM:296 |
| フラッシュの ECC の診断 | M030 | 2 | 自動 | 自己 | EVT CH32M030 FLASH/FLASH_ECC, TODO:318 |
| BootAsUser（BOOT 域をユーザーに） | V003、V006、X035 | 作らない（2026-11-24、ユーザー: 得るものが少ない）。増えるのは 1920 バイト（V003 で約 12 %）だけで、工場のブートローダー（USB / UART の ISP、UIAPduino の HID）が消え、書き込みはデバッガだけ、BOOT 域にデータは置けず、V003 では BOOT 域との呼び出しに 1 回約 1 µs かかる。16 KB が苦しいときは V006 などの大きい石を使う | — | — | EVT FLASH/BootAsUser |
| ADC・I2C のクロック範囲（バスを分周できない系列） | X315、H417、M030 | 2 | 自動 | プローブ（I2C の SCL） | TODO:190 |

## GPIO・割込み

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| GPIO 以外の EXTI の線（PVD・USB 起床など。RTC のアラームは `CH32RV.setAlarm()` が使う） | 全系列 | 実装済み（2026-11-17、ビルドのみ。`CH32RV.attachExtiLine()` / `detachExtiLine()` / `triggerExtiLine()` / `enableExtiLineWakeup()`、線の名前は `CH32RV_EXTI_<NAME>`（internal/ch32rv_exti_line.h。device-data に EXTI の線の表が無いので RM と EVT から手で）。RTC アラームの線は setAlarm() と共有。PVD は `setLowVoltageDetect()` / `isLowVoltage()`、段は生成（operating_conditions の V_PVD）。H41x は PVD の割込みが無く、V004 / V007 / M007 は段のデータが無い。AWU の線は休止のもので出さない） | 単発→自動 | 自己（selfexti: 全線の SWIEVR、RTC アラームの線、その線での起床、PVD の上下）、PVD の本当の低下は可変電源（単発） | PS:37, FC:36 |
| EXTI のイベントモード（割込みでなく起床イベント） | 全系列 | 2 | 自動 | プローブ | PS:37 |
| GPIO の速さ・駆動力の設定 | 全系列 | 2 | 実装済み（2026-11-23、`CH32RV.setPinSpeed(pin, LOW / MEDIUM / HIGH / VERY_HIGH)`: MODE の 2・10・50（30）MHz、X305 / X315 は SPEED レジスタ。X033 / X035・M030・V00x は設定が無く false（V006 は MODE の上のビットが残らない、2026-11-25 に実測）。selfsys::test_pin_speed（読み戻し）が V003・V203・X315・H417 で通り、V006 は n/a。立ち上がり時間の測定はしていない） | プローブ（立ち上がり時間。速い取り込み） | EVT GPIO/GPIO_Toggle |
| PWM の remap 先・CHxN の端子 | TIM のある全系列 | 実装済み（2026-11-17、`analogWrite()` が variant の `CH32RV_TIMER_PADS` のどの端子でも） 実機で通った系列（2026-11-19 の集計）: L103・V003・V006・V103・X035。 | 自動 | プローブ。signals::test_pwm_route、test_pwm_complementary | cores/arduino/wiring_pwm.c, PS:48, FC:70 |
| TIM8〜10 の PWM の実機 | V30x、V4x7、H41x | 2 | H41x・V4x7 は確認済み（2026-11-23、signals::test_pwm_timers: CH32RVPwmTimer の begin() に timer を足し、ラベル付きの線から届く全タイマーを 1 本ずつ 20 kHz・1/4 で WireSkein 判定。H417 は TIM1〜5・8〜12（TIM11・12 はこの日コアの表に追加）、V407 は TIM1〜5・8）。V30x の TIM9・10 は未確認（V30x のベンチなし） | 自動 | プローブ | PS:48 |
| 既定以外の route の実機（X305/X315 の Wire など） | X305/X315 ほか | 2 | 自動 | プローブ＋プルアップ | TODO:498 |
| SD_MMC の V4x7 の remap、H41x の AF の端子 | V4x7、H41x | 実装済み（2026-11-17、ビルドのみ。variant の `CH32RV_SDIO_PADS` から `setPins()` が選ぶ。H41x は端子ごとの AF、V4x7 は PCFR2 の SDIO_RM） | 単発 | SD カードの口のある板 | libraries/SD_MMC/README.ja.md:52 |

## タイマー・PWM

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| 相補PWM（CHxN）・デッドタイム・ブレーキ | 全 12 family | 実装済み（2026-11-17、CH32RVTimerOutput の `CH32RVComplementaryPwm`） 実機で通った系列（2026-11-19 の集計）: L103・V006・V205・X035。 | 自動 | プローブ 2〜3 本（CHx と CHxN の重なり）。ブレーキはプローブが BKIN を動かす。signals::test_complementary | libraries/CH32RVTimerOutput, PS:59, PM:280 |
| 非対称デッドタイム | M030、H417 | 実装済み（2026-11-19、`CH32RVComplementaryPwm::setDeadTime(risingNs, fallingNs)`。2 つ目のデッドタイムの位置は生成の `CH32RV_TIM_DT2_*`（registers.csv）。H41x と M030（AUX2 0x54）。ベンチ未確認: H417 の台に CHx と CHxN の組の線が無く、M030 はモーター基板で端子を出力にしない。試験は signals::test_asymmetric_dead_time（WireSkein 0.0.32 の向きごとの dead_time）） | 自動 | プローブ（CHx と CHxN、向きごとの隙間） | UNUSED:85, EVT TIM/Dead_Asymmetry |
| ワンパルス | 全系列 | 実装済み（2026-11-17、`CH32RVOnePulse`。`fire()` と CH1/CH2 のエッジでの開始。試験は `fire()` だけ） 実機で通った系列（2026-11-19 の集計）: H417・L103・V006・V103・V203・V205・X035。 | 自動 | プローブ（幅を測る）。signals::test_one_pulse | libraries/CH32RVTimerOutput, PS:59, EVT TIM/One_Pulse |
| 出力比較（Output Compare） | 全系列 | 実装済み（2026-11-17、`CH32RVOutputCompare`） 実機で通った系列（2026-11-19 の集計）: H417・L103・V006・V103・V203・V205・X035。 | 自動 | プローブ。signals::test_output_compare | libraries/CH32RVTimerOutput, PS:59, EVT TIM/Output_Compare_Mode |
| 6 ステップ PWM、位相シフト PWM、中央揃え、独立出力 | V003、V103、V20x、V205、V30x、V407、M030 | 実装済み（2026-11-19、CH32RVSixStep・CH32RVPhaseShift・CH32RVPwmTimer（EDGE / CENTER、チャネルごとの write）。signals::test_pwm_timer・test_phase_shift を V203・X035 で確認。6 ステップは 6 本の線のある台が無く、V203 で DUT の自己読みで確認） | 自動 | プローブ | libraries/CH32RVTimerOutput |
| タイマーの同期・連結（マスター／スレーブ、外部トリガで開始） | 全系列 | 実装済み（2026-11-19、CH32RVPwmTimer の `startWith()`・`startOn()`。ITR の表は device-data の timer_itr.csv → variant の CH32RV_TIMER_ITR → `ch32rv_timer_trigger_from()`。signals::test_timer_sync・test_timer_trigger を V203・X035 で確認。外部クロック・ゲートモード・ETR の端子は未） | 自動 | プローブ | libraries/CH32RVTimerOutput |
| ETR（外部クロック）・外部パルスの計数 | 全系列 | 実装済み（2026-11-18、`CH32RVPulseCounter`: CH1 / CH2 の端子で外部クロックモード 1、64 ビット。V203・V205・H417 で signals::test_pulse_counter。2026-11-23 に ETR も: 端子の表（`CH32RV_TIMER_PADS`）に役割 ETR を足し、チャネル 1・2 でない ETR の端子は外部クロックモード 2 で数える。H417（PD5、TIM11）・X035（PA2、TIM2）で signals::test_pulse_counter_etr） | 自動 | プローブ（クロックを入れる） | PS:48, FC:69 |
| タイマーの DMA バースト | 全系列 | 更新の DMA で比較値を流す形は実装済み（2026-11-23、`CH32RVPwmSequence`、variant の `CH32RV_TIMn_DMA_UP`。WS2812 を V203・V205・X035・H417 で WireSkein が判定）。複数のレジスタへの DMA バースト（DMACFGR）は 2 | 自動 | プローブ | PS:48, EVT TIM/TIM_DMA |
| 入力捕捉: エッジごとの時刻・通知 | 全系列 | 実装済み（2026-11-17、CH32RVTimerInput の `CH32RVInputCapture`、キューか callback） 実機で通った系列（2026-11-19 の集計）: H417・L103・V006・V103・V203・V205・X035。 | 自動 | プローブ。signals::test_edge_capture | libraries/CH32RVTimerInput, PS:57, FC:68 |
| 両エッジの捕捉・CAPLVL（捕捉時のレベル） | M030、H417、V003、V00x、X035、V205、L103、X315 | 済み（2026-11-24、測って判断）: 両エッジは `CH32RVInputCapture` の CHANGE（チャネルの対）が全系列で取る。WCH の仕組みを実機で測った（自分の出力を同じ端子で捕捉）: EVT の CCxP + CCxNP は効かない、チャネル 1 の TRC + TI1F_ED は全部で両エッジとレベル（CAPLVL）、H417 の AUX CAP_ED はレベル無し。1 チャネルにまとめる得はチャネル 1 つで、TRC はタイマー全体の SMCFGR を使うので採らない（docs/reference/chip-caveats.ja.md） | 自動 | 自己（同じ端子の出力を捕捉） | UNUSED:42,85, EVT TIM/Bothedge_Capture |
| 入力捕捉・エンコーダの CH1/CH2 以外の端子 | 全系列 | 実装済み（2026-11-17、`CH32RVInputCapture` はどのチャネル・経路でも、PulseCapture とエンコーダは remap 先も。PWM 入力モードとエンコーダモードはハードが CH1/CH2 だけ） 実機で通った系列（2026-11-19 の集計）: H417・L103・V006・V103・V203・V205・X035。 | 自動 | プローブ。signals::test_edge_capture | libraries/CH32RVTimerInput, PS:57-58, FC:69 |
| `pulseIn()` のハード化 | 全系列 | 実装済み（2026-11-17、選んで使う `timerPulseIn()`（CH32RVTimerInput）。`pulseIn()` は全端子で software のまま（ユーザー 2026-11-17: 大きさを増やさない）） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・X035。 | 自動 | プローブ。signals::test_timer_pulse_in | libraries/CH32RVTimerInput, PS:57 |
| 利用者向けタイマー API（周期・単発・時間単位） | 全系列 | 実装済み（2026-11-17、arduino-esp32 3.x の `timerBegin()`・`timerAlarm()` など、`CH32RVHwTimer.h`） 実機で通った系列（2026-11-19 の集計）: H417・L103・V006・V103・V203・V205・X035。 | 自動 | プローブ（線を取り込む）。signals::test_hw_timer | cores/arduino/ch32rv_hw_timer.c, FC:66 |
| Ticker 相当 | 全系列 | 実装済み（2026-11-17、Ticker ライブラリ、arduino-esp32 の API） 実機で通った系列（2026-11-19 の集計）: H417・L103・V006・V103・V203・V205・X035。 | 自動 | プローブ（線を取り込む）。signals::test_ticker | libraries/Ticker, FC:67 |
| ADC をタイマーで捕捉（TIM/ADC_Capture） | M030 | 2 | 自動 | プローブ | EVT CH32M030 TIM/ADC_Capture |
| 32 bit の TIM4 | V205、X315、L103 | 2 | 実装済み（timers.csv の counter_width_bits からコアの表の counter_bits。analogWrite()・tone()・ADC のトリガ・CH32RVTimerInput / CH32RVTimerOutput が 32 bit で書く。selfcheck の pwm で L103 の TIM4・H417 の TIM9 / TIM10 を確認、8676c905） | 自己 | UNUSED:85 |
| LPTIM（休止中の計時・起床、PWM・ワンパルス） | L103、H417 | 2 | 実装済み（2026-11-23、ライブラリ CH32RVLowPowerTimer: PCLK1・HSI・LSE・LSI と分周、周期・比較のコールバック、OUT の PWM・ワンパルス、CH1 の縁の数え（標本化・非同期）、エンコーダー、`wakeLine()` で lightSleep() から起きる。H417 で periph::test_lptim が通る。L103 はビルドのみ、出力・エンコーダーは端子の線が無く未確認） | プローブ（起床・波形） | PS:49, PM:200 |
| SLTIM（V006 の小さいタイマー）と ADC トリガ | V006（V00x） | 2 | 自動 | プローブ | EVT CH32V006 TIM/SLTIM_DMA, ADC/SLTIM_Trigger |
| SoftPWM | 全系列 | 実装済み（2026-11-19、SoftPWM ライブラリ、AVR の SoftPWM と同じ API。signals::test_soft_pwm が V203・X035 で通った） | 自動 | プローブ | docs/dev/software-peripherals.ja.md:20, FC:73 |

## アナログ

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| ADC のタイマー・外部トリガ | 全系列 | 実装済み（2026-11-17。CH32RVAdcStream の `beginTimer()`・`beginExternal()`・`conversions()`、arduino-esp32 の `analogContinuous()`。トリガ源の表は EVT から core に（internal/ch32rv_adc_trigger.h）、device-data に EXTSEL の意味の表が無い） 実機で通った系列（2026-11-19 の集計）: H417・L103・V006・V103・V203・V205・X035。 | 自動 | プローブ（方形波を入れて間隔を見る）。periph::test_adc_timer_trigger・test_adc_external_trigger（トリガの端子のラベルが要る）・test_analog_continuous | libraries/CH32RVAdcStream, PS:80, PM:282 |
| ADC の注入変換・不連続モード | 全系列 | 注入変換は実装済み（2026-11-19、CH32RVAdcInjected: ソフトの開始とタイマーでの開始、ADC の割り込みのコールバック。トリガ源は device-data から variant に。periph::test_adc_injected を V203・X035 で確認）。自動注入・不連続モードは未 | 自動 | プローブ | libraries/CH32RVAdcStream |
| ADC アナログウォッチドッグ | 全 12 family | 実装済み（2026-11-18、`CH32RVAdcStream.setWatchdog()` / `watchdogTripped()`、旗を読む形。V203・V003・H417 で periph::test_adc_watchdog） | 自動 | プローブ（電圧を動かす）。自己なら DAC の系列 | PS:81, PM:284 |
| ADC デュアル（同時・交互） | V20x、V30x、V4x7、X3x5、H41x | 2 | 実装済み（2026-11-19、`CH32RVAdcStream.simultaneous()` / `beginInterleaved()`。V407・H417 で analog::test_adc_dual。V203 は ADC が 2 つの部品を選んだビルドだけで、V203 の実機は未確認）。注入の同時も `CH32RVAdcInjected::simultaneous()`（V407・H417 で analog::test_adc_injected_dual）。残り: 交互トリガ・遅い交互 | 自己（DAC の 2 本を読む） | PS:82, PM:286 |
| ADC の PGA（入力増幅） | L103、V205、H417 | 2 | 単発 | 外部の電圧源（精度はマニュアル試験） | UNUSED:74, EVT ADC/ADC_PGA |
| ADC の平均（ADC_AVG）・高速変換 | M030、L103 | 2 | 自動 | プローブ | EVT CH32M030 ADC/ADC_AVG, CH32L103 ADC/ADC_FastConvent |
| X315 の ADC の縦続・走査出力・注入の交互 | X305/X315 | 2 | 自動 | プローブ | EVT CH32X315 ADC/ADC_Cascade・ADC_ScanOut・ADC_InjeAlter |
| 外付け CH448 で 384 チャネル | X305/X315 | 2 | 単発 | CH448 の板 | UNUSED:75 |
| mV を返す `analogReadMilliVolts()` | 全系列 | 実装済み（2026-11-17。直前に Vrefint で測った電源電圧で換算。精度は未測定） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・V307・V407・X035・X315。 | 単発（精度）。自動は広い幅だけ（selfapi::test_millivolts） | 外部の電圧源（マニュアル） | libraries/CH32RV/README.ja.md |
| ADC の工場校正値（Get_CalibrationValue） | V20x、V30x | 2 | 単発 | 外部の電圧計（マニュアル） | TODO:499 |
| 外部の温度チャネル | V103、V20x、V30x | 2 | 単発 | 温度センサの板 | EVT ADC/Temperature_External_channel |
| DAC の DMA 波形・タイマートリガ・三角波・ノイズ・2 ch 同時 | V30x、V4x7、H41x | 2 | 実装済み（2026-11-19、`CH32RVDac` の triangle / noise / play、タイマーの TRGO。V407・H417 で analog::test_dac_waves）。2 ch を同じトリガで同時に更新する `playBoth()`（RD12BDHR）も、analog::test_dac_both で V407・H417 に確認 | 自己（ADC で読み戻す） | libraries/CH32RVDac |
| M030 の OPA（モーター段の電流検出。ほかの系列は CH32RVOpamp で実装済み） | M030 | 2 | 自動 | 自己（+ / - を GPIO で駆動、出力を ADC） | libraries/CH32RVOpamp |
| コンパレータの残り（CH32RVComparator で端子・read()・ヒステリシス・H41x の内部基準は実装済み）: ブレーキ・起床・TIM 入力・V205 の DAC、M030 | V007、V205、L103、M030、X035、H41x | 2 | 自動 | プローブ | libraries/CH32RVComparator |
| TouchKey の残り | L103、V205、H41x、V103 | 実装済み（2026-12-17、`touchRead()`。L103 / M103 は同じ TKey で充電を ADCCLK に合わせて 200 ns（以前の 0 / 4095 は 8 MHz で ADCCLK 4 MHz のため）、H41x は同じ TKey で HCLK の 500 ns、V205 は TKEY ブロックの電流源の充電で 500 ns、V103 は TKEY_V の 500 µs の数え。l103c8t6-pico（96/72/48/8 MHz）、3-1 の V103（72/48/8）、v205rct6-pico（160/40）、h417qeu6-pico（V5F）で何もつながない端子が中ほど、`analogRead()` も前後で変わらない。指の向きは未確認） | 単発→自動 | 自己（何もつながない端子の値）。指の向きは手作業 | PS:76, EVT TKEY/TKEY（V205 |
| TouchKey のしきい値・イベント | TouchKey の系列 | 2 | 単発→自動 | 手作業（指）か、プローブで容量を切り替える治具 | FC:79 |
| HSADC の残り | H41x | 2 | 自動 | プローブ（常駐ベンチに線が無い、TODO:148） | PS:77 |
| DFSDM（ΣΔ フィルタ、PDM マイク） | H417 | 2 | 実装済み（2026-11-23、ライブラリ CH32RVDfsdm: CKOUT か CKIN のクロック、DATIN0/1、sinc 1〜5・FastSinc、オーバーサンプリング、積分器、割り込みでリングへ、2 つのフィルター（1 本の線を両エッジでも）。periph::test_dfsdm（プローブの PWM で High・Low・デューティー 1/4・3/4、CKIN の外部クロック、WireSkein で CKOUT）が H417 で通る。I2S ライブラリの `I2S_MODE_PDM_RX`（ESP_I2S の `setPinsPdmRx()`）もこれで動く（periph::test_i2s_pdm_rx、H417）。アナログウォッチドッグ・最大最小・短絡の検出も同日に追加（periph::test_dfsdm_detectors、H417）。クロック断の検出・注入変換・並列入力・DMA は未実装。マイクは未接続） | 単発→自動 | PDM マイクか ΣΔ 変調器、またはプローブが PDM を出す | PS:78, PM:218 |
| M030 の QII・ISP・ISINK・ISOURCE（電流検出・DC-DC 調整） | M030 | 2 | 単発 | モーター基板（M030 は端子を出力にしない約束） | UNUSED:79,98 |

## シリアルバス（UART・I2C・SPI・CAN・I2S など）

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| UART のハードウェアフロー制御（RTS/CTS） | 全系列（CTS/RTS のある USART） | 実装済み（2026-11-17、`setPins(rx, tx, cts, rts)`・`setHwFlowCtrlMode()`） 実機で通った系列（2026-11-19 の集計）: V003・V006・V205。 | 自動 | プローブ（CTS を動かす、RTS を取り込む）。uart::test_uart_flow_control | cores/arduino/HardwareSerialMode.cpp, FC:52 |
| RS485 の方向制御（DE/RE） | 全系列 | 実装済み（2026-11-17、`setMode(UART_MODE_RS485_HALF_DUPLEX)`、DE はコアが TC の割込みで動かす） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・X035。 | 自動 | プローブ（DE の線と TX の重なり）。uart::test_uart_rs485。トランシーバーを挟んだ periph の rs485 は別 | cores/arduino/HardwareSerialMode.cpp, FC:50, COV:242-245（periph::test_planned[rs485]） |
| UART 1 線半二重 | 全系列 | 実装済み（2026-11-17、`setPins(p, p)`。X033/X035 は開放ドレインが無く受信は未確認） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・X035。 | 自動 | プローブ（プルアップ）。uart::test_uart_half_duplex | cores/arduino/HardwareSerialMode.cpp, FC:51, EVT USART/USART_HalfDuplex |
| UART 受信イベント・エラー通知・IDLE | 全系列 | 実装済み（2026-11-17、`onReceive()`・`setRxTimeout()`・`setRxFIFOFull()`、`onReceiveError()` にノイズ） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・X035。 | 自動 | プローブ。uart::test_uart_receive_event | cores/arduino/HardwareSerialMode.cpp, FC:53 |
| UART の DMA 受信・送信 | 全系列 | 実装済み（2026-11-17。`setRxBufferSize()`・`setTxBufferSize()`（ESP32 の名前、begin() の前）のバッファを DMA が運ぶ。受信は循環の DMA、送信は TC の割り込みで次の転送。チャネルは device-data の dma.csv、H41x は生成器が選ぶ。`ch32rv_dma_claim()` で CH32RVAdcStream・CH32RVLogicCapture と取り合う） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・X035。 | 自動 | プローブ。uart-dma::test_uart_dma_receive・test_uart_dma_interrupts_off・test_uart_dma_transmit・test_uart_dma_receive_event | cores/arduino/HardwareSerialDmaRx.cpp, HardwareSerialDmaTx.cpp, EVT USART/USART_DMA |
| UART の IrDA（`setMode(UART_MODE_IRDA)`） | 全系列 | 実装済み（2026-11-18、IREN、ふつうの IrDA（低電力のモードではない）。uart::test_uart_irda（WireSkein の pulses: 0 のビットごとに 3/16 ビットのパルス）が V003・V203・H417 で通る） | 自動 | IrDA のパルスを読める相手（プローブで取り込み） | EVT の USART に例なし、RM の IREN |
| UART の LIN（`setMode(UART_MODE_LIN)`、`sendBreak()`） | 全系列 | 実装済み（2026-11-23、LINEN と SBK: 13 ビットのブレーク、受けたブレークは `onReceiveError()` の UART_BREAK_ERROR。uart::test_uart_lin（WireSkein の lin: 3 フレームの id・データ・sync・パリティ・チェックサム、ブレークと区切り）が V203・X035・V003・H417 で通る。V203 のブレークは 12.875 ビット（ほかは 12.95〜13.0）。スレーブの応答の受け待ちの API は無い） | 自動 | プローブで取り込み | RM の LINEN / SBK |
| UART のマルチプロセッサ（ミュートモード） | 全系列 | 実装済み（2026-11-19、`setAddress()`・`writeAddress()`・`mute()`。アドレスの印は語の 1 ビット（8N1 なら 9 ビットの語）、アドレスは 4 ビット、アイドルでの起床は `mute()`。呼ばないスケッチには入らない） 実機で通った系列（2026-11-19 の集計）: H417・V003・X035。 | 自動 | プローブ（アドレスは 8O1、データは 8E1 で送る）。uart::test_uart_multiprocessor | EVT USART/USART_MultiProcessorCommunication |
| UART 同期モード（クロック出力） | CLKEN のある系列（V00x・M007 以外） | 実装済み（2026-11-19、`UsartSPI`（SPI ライブラリ、`SPIClass` の派生）と、その下の `Serial.beginSynchronous()`・`transferSynchronous()`・`endSynchronous()`。CK の端子は生成の `CH32RV_SERIALn_CK_ROUTES`。MSBFIRST はビットの反転。CTLR2 の CPOL・CPHA・LBCL は TE と RE も落として書く（UE だけでは 0 のまま。V003・X035 で確認、2026-11-19）。X035 で CK の線のある台で試験したが、CS の線が足りずスキップ） 実機で通った系列（2026-11-19 の集計）: X035。 | 自動 | プローブの spi-target（CK の端子に線が要る）。uart-sync::test_uart_synchronous | EVT USART/USART_SynchronousMode |
| UART のスマートカード | V20x、V205、L103、X035 | 2 | 単発 | スマートカードか、その応答を出す相手 | EVT USART/USART_SmartCard |
| SoftwareSerial | 全系列 | 実装済み（2026-11-17、ライブラリ） 実機で通った系列（2026-11-19 の集計）: V003・V203・X035。 | 自動 | プローブ。software-serial::test_software_serial | libraries/SoftwareSerial, FC:54 |
| I2C マルチマスター | 全系列 | 実装済み（2026-11-17、Wire。負けたらバスが空くのを待ってやり直し、3 回まで、毎回負ければ 4。わざと負ける試験はプローブで作れずスキップ） 実機で通った系列（2026-11-19 の集計）: V003・V006・V103・V203・V205・X035。 | 自動 | プローブ（i2c-controller をもう 1 つのマスターに）。wire::test_wire_controller_and_target（起きた衝突を数える）、wire::test_wire_arbitration_lost（スキップ: START を 1 ビット以内にそろえる手段が要る、[oep] への依頼はまだ） | FC:47, libraries/Wire/src/Wire.h |
| I2C のマスターとスレーブの兼用 | 全系列 | 実装済み（2026-11-17、Wire の 1 インスタンス。SoftWire は 1 つずつ） 実機で通った系列（2026-11-19 の集計）: V003・V006・V103・V203・V205・X035。 | 自動 | プローブ（i2c-controller と i2c-target を入れ替え）。wire::test_wire_controller_and_target | FC:48, libraries/Wire/src/Wire.h |
| I2C の 10 bit アドレス・General Call | 全系列 | 実装済み（2026-11-17、`WIRE_10BIT`・`setGeneralCall()`、Wire と SoftWire の controller・target） 実機で通った系列（2026-11-19 の集計）: H417・V003・V006・V103・V203・V205・X035。 | 自動 | プローブ（i2c-controller は 7 bit の欄で 0x78〜0x7B と 0 を送れる。i2c-target は予約アドレスを断るので、controller の 10 bit はヘッダーの NACK まで）。wire::test_wire_10bit・test_wire_general_call | FC:49, libraries/Wire/src/Wire10Bit.cpp |
| I2C の PEC（SMBus）・DMA | 全系列 | PEC は実装済み（2026-11-17、`setPEC()`、ソフトウェアの CRC-8 で Wire・SoftWire 共通）。DMA は 2（未実装。ユーザー: 任意、2026-11-17。転送はバッファの 32 バイトまでなのでポーリングと割り込みで足りている） 実機で通った系列（2026-11-19 の集計）: V003・V006・V103・V203・V205・X035。 | 自動 | プローブ（i2c-target）。wire::test_wire_pec | FC:58, libraries/Wire/src/TwoWirePec.cpp |
| Wire の NACK・timeout・回復・clock stretch の試験 | 全系列 | 試験を追加（2026-11-17）。データの NACK だけはプローブで作れずスキップ 実機で通った系列（2026-11-19 の集計）: V003・V006・V103・V203・V205・X035。 | 自動 | プローブ。wire::test_wire_timeout（gpio で SCL を握る、i2c-target の stretch でタイムアウト超え）・test_wire_clock_stretch・test_wire_bus_recovery（DUT が読みの途中で止めて相手に SDA を握らせる）・test_wire_data_nack（スキップ: i2c-target に指定のバイトから NACK する設定が要る、[oep] への依頼はまだ） | TODO:27, TC:92 |
| SoftWire のスレーブ | 全系列 | 実装済み（2026-11-17、7 台で確認。100 kHz 台まで） | 自動 | プローブ（i2c-controller）。softwire::test_wire_slave | libraries/Wire/README.ja.md, TC:87 |
| SPI ライブラリのスレーブ（`SPI_HAS_PERIPHERAL_MODE`） | 全系列 | 実装済み（2026-11-15、SPI と SoftSPI。V203・V006・V205・V103 で確認） | 自動 | プローブ（spi-controller）。spi・softspi::test_spi_peripheral | libraries/SPI/README.ja.md |
| CH32RVSPISlave の残り（DMA、ハードの NSS、上限クロック、V407。H417 は 2026-11-22 にプローブのマスターで確認） | 全系列 | 2 | 自動 | プローブ（速いマスター） | PS:45, libraries/CH32RVSPISlave/README.ja.md:38,48 |
| SoftSPI のスレーブ | 全系列 | 実装済み（2026-11-15、SoftSPISlave。V203・V006・V205・V103 で確認） | 自動 | プローブ（spi-controller）。softspi::test_spi_slave | libraries/SPI/README.ja.md, TC:90 |
| SPI のハードウェア CS（NSS） | 全系列 | 実装済み（2026-11-18、`SPI.setHwCs()`（arduino-esp32 の名前）。トランザクションの間 NSS が Low。経路の NSS の表を生成。V203 の PA4 で spi::test_spi_hw_cs） | 自動 | プローブ | FC:45, EVT SPI/FullDuplex_HardNSS |
| SPI の半二重・片方向（3 線） | 全系列 | 2 | 実装済み（2026-11-23、`SPI.setThreeWire()` / `receive()`: MOSI の線で送受信、受信は頼んだバイト数でクロックを止める。spi::test_spi_three_wire が V006・V203・X035・H417 で通る。片方向（受信だけの RXONLY）は未実装） | プローブ | FC:46, EVT SPI/1Lines_half-duplex |
| SPI の非同期・DMA 転送 | 全系列 | 実装済み（2026-11-18、`transferAsync()` / `finishedAsync()` / `abortAsync()`（arduino-pico の名前、DMA）。同期のバッファ転送は CPU のループ。V203・H417・V003 で spi::test_spi_block が通る） | 自動 | プローブ | FC:44, EVT SPI/SPI_DMA・SPI_DMA_EXT |
| SPI の CRC | V003、V00x、V20x、V205、V30x、V4x7、L103、M030、X035 | 2 | 実装済み（2026-11-23、`SPI.setCRC()` / `transferCRC()` / `crcSent()` / `crcReceived()`、CRC-8。spi::test_spi_crc が V003・V006・V203・X035・H417 で通る） | プローブ | EVT SPI/SPI_CRC |
| CAN 2.0B（HardwareCAN、フィルタ、ループバック、Listen-only、バスオフ） | V20x、V205、V30x、V4x7、L103/M103、H41x（3 個、TTCAN） | 実装済み（2026-11-18、ライブラリ Arduino_CAN（UNO R4 などと同じ `<Arduino_CAN.h>` / `CAN`、HardwareCAN）。全部を通すフィルタ、ループバック・サイレント、エラーの数・バスオフ。受信は割込み無しで FIFO を読む。V203・V205・H417 で selfapi::test_can_loopback。実バスは未確認） | 自動 | 1 台: 内部ループバックとサイレントで自己。2 台目かプローブの CAN、トランシーバーと終端 | PS:98, PM:236 |
| CAN の時間トリガ（TTCAN）・CAN 起床 | 上と同じ（起床は L103） | 2 | 単発 | 同上 | EVT CAN/Time-triggered, CAN/CAN_Wakeup |
| CAN FD | L103（C8T6、K8U6） | 2 | 単発 | FD 対応トランシーバー、相手 | FC:55, UNUSED:55 |
| CFGCANM（CAN のオプションバイト） | L103、V205 | 2 | 自動 | 自己 | docs/adr/0017-option-byte-menus.ja.md:26 |
| I2S | V30x、V4x7、H41x | 実装済み（2026-11-23、ライブラリ I2S（arduino-esp32 の ESP_I2S の形、`I2SClass`）。マスターの出力・入力、16・24・32 bit、Philips・左詰め・右詰め・PCM、MCK。端子は variant の CH32RV_I2Sn_PADS。H417 で spi::test_i2s（WireSkein の i2s）・spi::test_i2s_input（プローブの PWM を読む）が通る。V30x・V4x7 はビルドのみ。スレーブは未実装） | 自動 | プローブ（BCLK・WS・SD を取り込む）。受信はプローブの PWM を SD に | PS:100, PM:243 |
| SAI（TDM、SPDIF 出力） | H417 | 2 | 一部実装（2026-11-23、I2S ライブラリの経路: 端子が SAI のブロック A / B のものなら SAI。標準モード（Philips・MSB・LSB・PCM）と `I2S_MODE_TDM`（2・4・8 スロット）、出力と入力、FIFO の割り込みで運ぶ。クロックは SAI_CK = SYSCLK / 6、MCLK = SAI_CK / MCKDIV（EVT の式。RM の × 2 では 2 倍になった）。spi::test_sai（SCK の周波数を WireSkein、入力はプローブの PWM）が H417 で通る。FS はベンチの線に無く未判定。SPDIF 出力も 2026-11-24 に入れた（`I2S_MODE_SPDIF_TX`。SD の 1 本、チャネル状態つき。SAI の parity は DATAR[23:0] だけで計算されるので U を C と同じにする。WireSkein の decode で 16 / 24 bit・parity 全部合うことを確かめた。spi::test_spdif は WireSkein の runlog.spdif のリリース待ちで skip）。AC'97・同期（2 ブロック連動）は未実装） | 自動 | プローブ（取り込み） | PS:104, PM:247 |
| I3C（controller・target、IBI、Hot-Join） | V4x7、H41x | 2 | 自動 | I3C の相手（2 台目の H417 か V407）、プローブで取り込み | PS:110, PM:255 |
| SWPMI（SWP master） | H417 | 2 | 自動 | SWP のカードか 2 台目 | PS:105, PM:248 |
| QSPI（Flash、メモリマップ、dual-flash） | V205、H41x（V203CCT6 も） | 2 | 実装済み（2026-11-23、ライブラリ CH32RVQspi: 命令・アドレス・代替バイト・ダミー・データの段ごとに 1・2・4 線、2 つ目のフラッシュ（SCSXN・SIOX）、mode 0 / 3、H41x の QSPI1 のメモリマップ（0x90000000）。periph::test_qspi（消去・書き込み・2 線の書き込み・高速読み出し・2 線の読み出し、WireSkein の qspi）が V205 で通る。4 線・実際のフラッシュ・メモリマップ・dual-flash は未確認） | 単発→自動 | QSPI Flash の板（EVT 板）。プローブで取り込み |
| ARGB（WS2812 のハードウェア） | V4x7、X3x5 | 実装済み（2026-11-17。同じ `rgbLedWrite()` / `ch32rv_rgb_led_write()` が ARGB の端子（V4x7 は PA15、X3x5 は PA15・PD3・PD4。variant の `CH32RV_ARGB_PIN_TO_AF`）ではブロックと DMA で送り、割り込みを止めない。ほかの端子はソフトのまま。終わりまで待つ（同期）。`ch32rv_rgb_led_is_hardware()` で分かる） 実機で通った系列（2026-11-19 の集計）: V407・X315。 | 自動 | プローブ（60 MS/s、WireSkein の rgb_led）。signals::test_rgb_led_hardware（ARGB の端子に `<口>.argb@<端子>` か `<口>@<端子>` の線）。割り込みが止まらないことは selfsys::test_rgb_led_irq（配線なし） | PS:114, PM:259 |

## USB デバイス

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| ファームウェア更新のクラス（DFU の download、MSC の UF2 = MscFirmwareDisk） | 全 USB 系列 | 実装済み（2026-11-17、ビルドのみ。`CH32RVUsbDeviceDfu`、`CH32RVUsbDeviceMscFirmwareDisk`、Update ライブラリ。スケッチの後ろの flash に置き、確かめて再起動でコピー） | 自動 | ピアのホスト（usb-peer-firmware の case: Pico か ESP32-S3 / P4 がイメージを DFU とドライブで渡す。CH32RV_BOOT_HOLD_MS 付き） | docs/guide/usb.ja.md「ファームウェア更新」, cores/arduino/ch32rv_update.h |
| ソフトウェア USB デバイス（rv003usb） | V003（V00x） | 2 | 自動 | USB 端子の配線（D+/D- を GPIO に）＋PC | FC:116, TODO:479 |
| 工場 ISP への入口（enterBootloader） | H41x | 2 | 自動 | PC（ch32rv isp） | docs/guide/usb.ja.md:371, FC:115 |
| 工場 ISP への入口（BOOT_MODE の無い系列） | V20x、V30x、V103、L103、V205、M030、V4x7 | 2 | 自動 | PC | docs/guide/usb.ja.md:372-373, docs/guide/upload-routes.ja.md:174 |
| USBSS のバルクストリーム（UAS。デバイスもホストも） | H417/H416、X315 | ハードの限界（2026-11-14 の実験） | — | デバイスが MaxStreams 2 を名乗ると PC の xHCI はストリームを割り当てるが、ストリーム 1 の転送は OUT・IN とも時間切れで、カーネルは「Transfer event for unknown stream ring」。RM 27 章と EVT のヘッダーに Stream ID の欄が無い。ホストの側にも欄が無い（HCD の下書きで確認） | TODO:136-137 |
| USBSS デバイスの等時の Mult>0（1 間隔に複数 burst） | H417/H416、X315 | 実装済み（2026-11-17、ビルドのみ）。ハードに Mult の欄は無いが要らない: ホストが burst ごとに ACK TP で求め、DCD は 1 間隔を 1 つの chain（EXP_NUMP / MAX_NUMP は 8 bit、最大 48 パケット）で出し入れし、最後のパケットに LPF（TX CHAIN_ST.EOB_LPF）。EVT の SS カメラ（UVC-DVP）も bMaxBurst 15・Mult 2 で 1 間隔 32 パケットを 1 chain で送る。記述子は `CH32RVUsbDescriptorWriter::superSpeedBurst(maxBurst, mult, bytesPerInterval)` | 自動 | PC（libusb の等時）: usb-ss-iso（Mult 0/1/2、IN・OUT、1 間隔のバイト数と抜け）。6-2 で未実行 | libraries/CH32RVUsbDevice/src/CH32RVUsbDcdUsbss.cpp, tests/instrumented/usb/test_usb_ss_iso.py |
| USBSS の U1/U2/U3 | H417/H416、X315 | 2 | 自動 | PC（Linux の LPM） | libraries/CH32RVUsbDevice/src/CH32RVUsbDcdUsbss.cpp:26,207,263 |
| V20x の USBD と USBFS を同時に使う（2 つのデバイス） | V203/V208 | 2 | 自動 | PC の口 2 つ | libraries/CH32RVUsbDevice/src/CH32RVUsbDevice.h:44-45 |
| V407 の 2 つのデバイス・デバイスとホストの同時 | V407/V467 | 2 | 自動 | PC＋周辺機器 | docs/guide/usb.ja.md:347, EVT CH32V407 USBHS/Dual_device・Device_Host |
| USBSS の口の USB 2.0 側（同じコネクタの HS への切り替え） | H417/H416 | 2 | 自動 | PC、SWD を外す部品 | libraries/CH32RVUsbDevice/src/CH32RVUsbDcdUsbss.cpp:29-33, TODO:135-136 |
| EspUsbDevice との差（複数リスナー、キュー、Info の例、例 30 本ほど） | 全 USB 系列 | 2（2026-12-17 に見直し: CCID の公開関数は EspUsbDevice b544557 と同じ並びで差は無い。64 bit LBA は EspUsbDevice の MSC も 32 bit（`begin(uint32_t blockCount, ...)`、read10 / write10）で、合わせる元が無い） | 自動 | PC、ESP32-S3 | TODO:468 |
| USB デバイスのコールバックが関数ポインタ 1 枠（`std::function`・複数登録なし） | 全 | 2 | 済み（デバイスもホストもコールバックは `CH32RVCallback` で、取り込みのあるラムダを受ける。ホストの README とヘッダーの「関数ポインタ」の記述は古かったので直した、2026-11-19）。2026-11-24: USB ホストに EspUsbHost 2.6 の `add*Listener()` / `removeListener()`（キーボード・マウス・コンシューマー・システム・ゲームパッド・MIDI・接続・切断、1 つの出来事に 4 つまで、足さなければ費用 0）。usb-peer-host-input の test_usb_peer_host_listeners が H417・X035・V205 で通る。デバイス側は EspUsbDevice と同じく 1 枠のまま | 自動 | 自己 | libraries/CH32RVUsbHost/README.ja.md |
| デバイスの suspend / resume・リモートウェイクアップの試験 | 全 USB 系列 | 1（デバイスの側は実装済み、2026-11-17、ビルドのみ。ホストの側は 2026-11-18 に usb-peer-host-power で確かめた） | 自動 | 眠らせるピアのホストが要る: CH32RVUsbHost の `suspend()`（USBFS・USBHS2 は実機で確かめた）で、CH32RV どうしの対向の配線を待つ。Pico（TinyUSB）と EspUsbHost にはホストの suspend が無い。PC 相手はやめた（実転送以外はピア） | libraries/CH32RVUsbDevice/src/CH32RVUsbDevice.h:123-125 |

## USB ホスト

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| V103 の USB（旧 IP）のホスト | V103 | 実装済み（2026-11-17、ビルドのみ。USBFS の HCD の 3 つ目の配置） | 自動 | Pico か ESP32-S3（usb-peer-host）。V103 の台の USB の口（PA11 / PA12）から Pico への配線待ち（TEST_PLAN） | COV:179-188,196,204,212, TODO:473 |
| 第 1 世代 USBHS のホスト | V305/V307/V317 | 実装済み（2026-11-17、ビルドのみ。CH32RVUsbHcdUsbhs1.cpp、`HIGH_SPEED`。この IP の split は SPLIT の欄の説明が無く未対応） | 単発→自動 | ESP32-P4（HS のデバイス）、HSE の板。V307 の USBHS（PB6 / PB7）から P4 への配線待ち | libraries/CH32RVUsbHost/src/CH32RVUsbHostPort.h:17, libraries/CH32RVUsbHost/README.ja.md:47-48 |
| USBSS のホスト（リンク・制御・バルク・ERDY・burst・割込み・等時の Mult・SS ハブ・warm reset・U1〜U3 の許可） | H417/H416（X315 はシリコンがデバイスのみ） | 実装済み（2026-11-14、ビルドのみ。ストリームはハードの限界: 上の USBSS のバルクストリームの行） | 単発→自動 | H417 どうしの直結（片方 DCD）、USB 3.0 メモリ（手作業）。TEST_PLAN の「USB の網羅の軸」の 3 台の H417 の配線待ち | libraries/CH32RVUsbHost/src/CH32RVUsbHcdUsbss.cpp |
| HS ハブの先の FS・LS（split トランザクション） | 第 2 世代 USBHS のホスト（V205、V4x7、X3x5、H41x） | 実装済み（2026-11-17、ビルドのみ。SPLIT のトークンはハード、開始と完了の split はドライバ。CLEAR_TT_BUFFER と 188 バイトを超える等時の OUT は無し） | 自動 | HS ハブ＋FS の Pico。V407 の USBHS1 → USB2 の PPPS ハブ（マルチ TT）→ Pico の配線待ち（記録の `hub: hs-mtt`） | libraries/CH32RVUsbHost/README.ja.md:66, docs/guide/usb.ja.md:344 |
| ハブ越しの LS 機器（PRE PID）の確認 | USBFS のホスト | 2 | 単発 | FS ハブ＋LS の機器 | TODO:472-473 |
| ホストのアイソクロナス（オーディオ・ビデオ） | 全ホスト | オーディオは実装済み（2026-11-22、UAC1 / UAC2 の PCM の入出力、`getAudioStreams` / `audioInputStart` / `audioOutputStart` / `audioSend`。usb-peer-host-media が V407 と P4 で 3 回通った。ドライバの等時の転送がサービス間隔を待たずに出ていたのを直した）。2026-11-23 にフィードバックの端点と Feature Unit のミュート・音量も入れた（フィードバックは相手が無く未確認）。ビデオ（UVC、YUY2 / NV12 / MJPEG、等時とバルク）も入れた（V407 と P4 のカメラで 2 秒 30 フレーム、3 回通った）。カメラの制御と静止画は 2 | 自動 | ESP32-S3 / P4 の UAC・UVC デバイス | libraries/CH32RVUsbHost/README.ja.md:99, libraries/CH32RVUsbHost/src/CH32RVUsbHost.h:31 |
| ホストの USB ネットワーク（NCM / ECM） | 全ホスト | 実装済み（2026-11-22。生のフレーム `networkOpen` / `networkWriteFrame` / `onNetworkFrame`、IP のつなぎ込み `networkAttachNetif()`（Network ライブラリの系列）、例 UsbHostNetwork。usb-peer-host-net が V407 と P4 の NCM で、フレーム・DHCP・TCP とも 3 回通った） | 自動 | ESP32-S3 / P4 の NCM か USB の LAN アダプタ（ECM は相手が無く未確認） | FC:113, TODO:472 |
| ホストの MSC のファイルシステム（マウント） | 全ホスト | 実装済み（2026-11-18、`CH32RVUsbHostMscFS`（EspUsbHostMscFS の形）と `mscSynchronizeCache()`。usb-peer-host-fs） | 自動 | USB メモリか、MSC デバイスの対向（ESP32-S3・Pico・CH32RV） | libraries/CH32RVUsbHost/README.ja.md、libraries/FS/README.ja.md:38、docs/dev/filesystem.ja.md:286、FC:93 |
| ホストの USB シリアルの `setRxBufferSize()` | 全ホスト | 実装済み（2026-11-19。EspUsbHost と同じ名前、ヒープから。usb-peer-host の cdcrx で V205 確認） | 自動 | Pico | libraries/CH32RVUsbHost/README.ja.md |
| H41x の USBHS ホスト（SWD と兼用、口の 2.0 側） | H41x | 実装済み（2026-11-17、ビルドのみ。DMA の届く範囲の確かめが 17 ビットのままで H41x では `begin()` が必ず Busy だったのを直した: H41x・X3x5 は 24 ビット） | 単発 | ESP32-P4、SWD を外す部品。`begin()` の後はデバッガがつながらない（起動待ちのイメージで試す） | docs/guide/usb.ja.md:341, TODO:457 |
| ホストの Audio / Video / Network クラス（EspUsbHost との差） | 全ホスト | 実装済み（2026-11-22〜23。オーディオ（UAC1 / UAC2、フィードバック、Feature Unit）、ビデオ（UVC）、ネットワーク（NCM / ECM、`networkAttachNetif()`）。usb-peer-host-media / usb-peer-host-net が V407 と P4 で通った。残りはカメラの制御と静止画） | 自動 | ESP32-S3 / P4 | TODO:468 |

## USB PD

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| M030 の USBPD1（PA2/PA3） | M030 | 2 | 単発→自動 | PD の相手（2 台目の CH32RV か充電器）。M030 はモーター基板（端子を出力にしない） | PS:92, libraries/CH32RVUsbPd/README.ja.md:47 |
| DRP・Power Role / Data Role / VCONN Swap | PD の全系列 | 2 | 自動 | 2 台の CC どうしの配線（TODO:150） | FC:118 |
| EPR / AVS、Battery / Variable の要求 | PD の全系列 | 2 | 単発→自動 | EPR の充電器（手作業）、2 台 | FC:119 |
| 外付け CH211（I2C の PD） | X035、L103 | 2 | 単発 | CH211 の板 | docs/dev/wch-evt-binary-libraries.ja.md:32, EVT USBPD/USBPD_CH211 |
| 実装していない PD メッセージ（Not_Supported / Reject で答えるもの） | PD の全系列 | 2 | 自動 | 2 台 | libraries/CH32RVUsbPd/README.ja.md:148 |
| 実際の電圧の出力（ソースの VBUS の切り替え） | ソース | 2 | 単発 | 電源の切り替えのある板 | TODO:492 |

## ネットワーク

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| 外付け PHY（100M/1G、RMII/RGMII）・ギガビット MAC | V307/V317、H417 | 2 | 単発 | 外付け PHY の板、スイッチ | docs/dev/network-stack.ja.md:12, UNUSED:51-52 |
| V407 の 2 ポート（内蔵 MAC と CH390D） | V407/V467 | 2 | 単発 | CH390D の板 | docs/dev/wch-evt-binary-libraries.ja.md:26, EVT CH32V407 ETH/DualNetPorts |
| 外付け SPI Ethernet | 全系列 | 2 | 単発 | W5500 などの板 | FC:94 |
| MAC の無い系列の IP（USB NCM の上） | X035 ほか | 2 | 実装済み（2026-11-23、lwipopts.h の NETWORK_LWIP_TINY。64 KB / 20 KB の石に入る。usb-peer-net の test_usb_peer_net_ip（ARP・ping・UDP）が V205・X315・H417 で通り、X035 は一度だけ。TCP は MAC の無い系列で未試験） | PC（NCM） | docs/dev/network-stack.ja.md:15,18 |
| V208 の TLS | V208 | 2 | 自動 | スイッチ＋PC | PS:99, libraries/Network/README.ja.md:8 |
| HTTP クライアント・サーバー、MQTT | Network の系列 | 実装済み（2026-11-18、外部のライブラリで: PubSubClient・ArduinoMqttClient・ArduinoHttpClient・aWOT を eth-libs で、HTTP / HTTPS のクライアントを eth で試験） | 自動 | PC（eth の case） | FC:96, TODO:247,464 |
| mDNS の問い合わせ（`queryHost()`） | Network の系列 | `queryHost()` は実装済み（2026-11-23、lwIP の `LWIP_DNS_SUPPORT_MDNS_QUERIES`。`hostByName("x.local")` も。eth で試験側の応答役の名前を H417・V407 が引けた）。`queryService()` も（2026-11-23、lwIP の mdns_search_service、試験側の `_ch32test._tcp` を H417・V407 が見つけた） | 自動 | PC | libraries/Network/README.ja.md:67 |
| PTP（IEEE 1588）・MDIX の設定 | V317、V4x7、H417 | 2 | 単発 | PTP の相手 | UNUSED:51 |
| IoCHub | H417、V407、V307 | 3（範囲の判断） | — | — | docs/dev/wch-evt-binary-libraries.ja.md:27 |
| ETH の IAP（ネットワーク越しの書き換え） | V20x、V307、V407、H417 | 2 | 自動 | PC | EVT ETH/ETH_IAP |
| V307 のリビジョン 0x20 の回避、V208 の USB と Ethernet の同時 | V307、V208 | 2 | 単発 | スイッチ | TODO:464, docs/guide/usb.ja.md:364-365 |
| BLE・無線（V208 の BLE、BLE Mesh、LWNS） | V208 | 除外 | — | （除外） | PS:116, PM:262 |

## ストレージ・メモリ

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| SDIO（SD_MMC）の残り: DMA、high speed、ハードのフロー制御、H41x の AF・V4x7 の remap、MMC 4/8 bit | V30x、V4x7、H41x | 実装済み（2026-11-17、ビルドのみ。ブロックは DMA2 の 4 番（H41x は DMAMUX で同じ channel）を `ch32rv_dma_claim()` で取って、取れないときと 4 バイト境界でない buffer は CPU。SD の high speed は CMD6、MMC は CMD1・EXT_CSD・BUS_WIDTH 4/8・HS_TIMING。端子は variant の `CH32RV_SDIO_PADS`（生成、internal/ch32rv_sdio.h）。フロー制御は既定で on、`card().setFlowControl(false)` で比べる。V30x の ETHMACEN で D0/D1 が PB14/PB15 に移る道は使わない） | 自動 | SD カードの口の板（V307 評価板） | libraries/SD_MMC/README.ja.md:40,50-53, PS:101 |
| SDMMC（eMMC、HS200/HS400、SDIO slave） | H417 | 2 | 単発 | eMMC の板 | PS:103, PM:246 |
| FSMC / FMC（SRAM、NOR、NAND、LCD、SDRAM） | V205、V30x、V4x7、H417 | 2 | 単発 | 外部メモリの板 | PS:102, PM:245 |
| PSRAM（チップ内 4〜8 MB） | V467 | 2 | 単発→自動 | V467 の石（自己） | PS:109, PM:254 |
| キーと値の保存（Preferences 相当）・EEPROM.h | 全系列 | 決定済み: 作らない（SYS-01、推奨は外部の SD・I2C の EEPROM） | — | 自己 | FC:29, TODO:228 |
| 内蔵 Flash 上のファイルシステム（littlefs）、FAT を NOR に、SPIFFS | 全系列（大きい系列） | 決定済み: 作らない（STO-04、2026-11-04） | — | 自己（電源断の試験は uhubctl） | FC:92, docs/dev/filesystem.ja.md:255-258 |
| eMMC・USB ホストの MSC のブロックデバイス（FS の下） | H417、ホスト | USB ホストは実装済み（2026-11-18、`CH32RVUsbHostMscBlockDevice`）。eMMC は 2 | 単発→自動 | eMMC の板、Pico の MSC | libraries/FS/README.ja.md:38, docs/dev/filesystem.ja.md:286 |
| フラッシュの書き換え（UPD-01 自己更新、Update API） | 全系列 | 実装済み（v0.9.0 まで。Update ライブラリ、arduino-esp32 の `Update` と同じ名前、staging と再起動での入れ替え。DFU・UF2 も同じ仕組み） | 自動 | 自己 | FC:97 |
| ITCM / DTCM の配置の仕組み | H41x | 実装済み（2026-11-22。V5F の .data・.bss・スタックを DTCM、ヒープと `CH32RV_DMA_MEM` を共有 SRAM に。コードは前から ITCM が先、`CH32RV_RAMFUNC` が ITCM の先頭） | 自動 | 自己 | TODO:172,176 |

## 特殊な周辺

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| DMA の公開 API（メモリ間、ダブルバッファ、周辺へ） | 全系列 | メモリ間は実装済み（2026-11-20、CH32RVDma: copy / fill、待つ形と裏で動かす形とコールバック、65535 を超える分割。selfapi::test_dma）。周辺への公開の転送とダブルバッファは 2 | 自動 | 自己 | PS:50, PM:201 |
| CRC の公開 API | V103、V20x、V205、V30x、V4x7、L103、X3x5、H41x | 実装済み（2026-11-17。`CH32RV.crc32()`、ほかの系列はソフトで同じ値） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・V307・V407・X035・X315。 | 自動 | 自己（既知のデータ）。selfapi::test_crc | libraries/CH32RV/README.ja.md |
| RNG の公開 API（`esp_random()`、`randomSeed()` の種） | V30x、V4x7、H41x | 実装済み（2026-11-17。`ch32rv_random()` / `ch32rv_fill_random()`、ほかの系列は暗号に使えないソフトの値。`random()` は Arduino のとおり） 実機で通った系列（2026-11-19 の集計）: H417・L103・V003・V006・V103・V203・V205・V307・V407・X035・X315。 | 自動 | 自己。selfapi::test_rng | libraries/CH32RV/README.ja.md |
| ECDC（AES-128/192/256、SM4、ECB・CTR） | H417 | 2 | 実装済み（2026-11-19、`CH32RVEcdc`。H417 で selfapi::test_ecdc、規格のベクトル 14 件） | 自己（既知のベクトル） | libraries/CH32RVEcdc |
| PIOC（RISC8B の 8 bit コア） | X035、V205、H41x | 試作中（2026-11-19、ユーザー: 試作して基本は入れる方向。保留を解除）。`cores/arduino/ch32rv_pioc.inc`（全命令のマクロ、WCH の名前、分岐の範囲・語の幅・4 KiB の検査）と `CH32RVPioc`（ローダー。X035 / X033 は PCFR1 の remap と RAM の上端 4 KiB、V205 は下端 4 KiB を、使うスケッチでだけリンカが空ける）。完了は待ち合わせ（`waitDone()`）か割込み（`onDone()`）。pioc::test_pioc_pulses が H417（PA0）・X035（PC7）・V205（PB10）で通る。EVT の 15 本（X035・V205・H417 の各 5 本）を移した .S の出力がベンダーの .BIN とバイト単位で一致（リポジトリの外で突き合わせ。EVT のバイナリも Rust の pioc の出力も内蔵しない、ユーザーの方針）。残り: エミュレータと pytest の sim は後で検討（ユーザー、2026-11-19） | 自動 | プローブ（1-Wire・IR・UART の波形） | PS:79, PM:215 |
| ARGB の `rgbLedWrite()`（ソフト、どの端子でも） | 全系列 | 実装済み（2026-11-17。LED 1 個は 7 系列でベンチ確認。チェーンは `ch32rv_rgb_led_write()` で 1 つのフレーム。72 MHz 以上は SysTick、それ未満は RAM の命令の数で時間を作る） | 自動 | プローブ（60 MS/s、WireSkein の rgb_led）。signals::test_rgb_led | libraries/CH32RV/README.ja.md |
| DVP（カメラ入力） | V30x（100 ピン）、V4x7、H417 | 2 | 単発→自動 | カメラ、またはプローブが PCLK・データを出す | PS:111, PM:256 |
| LTDC（RGB の LCD 出力） | V4x7、H417 | 2 | H41x は実装済み（2026-11-23、ライブラリ CH32RVLtdc: 信号と色の端子、タイミングと極性、2 枚のレイヤー（8 形式、位置・大きさ・α）、背景色。periph::test_ltdc（HSYNC・VSYNC の周期とデューティー、DE と色の線、もう一方の色が Low、WireSkein）が H417 で通る。パネルは未接続）。V4x7 はビルドのみ（2026-11-23、レイヤー 1 枚、ピクセルクロックは Ethernet の PLL / 1〜63。HSYNC・VSYNC がベンチの線に無い） | 単発→自動 | プローブ（取り込み）か LCD | PS:112, PM:257 |
| GPHA（2D DMA） | H417 | 2 | 実装済み（2026-11-19、`CH32RVGpha` の fill / copy / blend。・setPalette（CLUT）。・setLayerColor。H417 で selfapi::test_gpha 8 件。残り: 割込み・ウォーターマーク、待たない呼び出し） | 自己（メモリ間） | libraries/CH32RVGpha |
| SerDes（1.5 Gbps） | H417 | 2 | 自動 | 2 台目の H417 と差動の線 | PS:107, PM:252 |
| UHSIF の残り（スレーブのモード、出力、外部クロック、24 bit、制御線の出力） | H41x | 2 | 単発→自動 | 外のマスター（FPGA）か 2 台目、プローブ | PS:106, libraries/CH32RVUhsif/README.ja.md:19 |
| CH32RVLogicCapture の残り（深いリング、外部クロック、8/32 bit、出力） | 全系列 | 2 | 自動 | プローブ | TODO:147,424 |
| LVDS | V205 | 2 | 単発 | 未定（用途の確認から） | PS:117, PM:306 |
| ベクトル拡張（RVV 1.0、Zve64x） | V407/V467 | 2 | 自動 | 自己 | UNUSED:15,97 |
| 高耐圧の電源とゲートドライバ | M030（ハーフブリッジ 4 組）、M007（3 相） | 2 | 単発 | モーター基板（壊す恐れ。専用チップで、事前に聞く） | UNUSED:98 |
| モーター制御（FOC、SVPWM）・IQmath | L103、M030、V006、V20x | 3（範囲の判断） | 単発 | モーター | docs/dev/wch-evt-binary-libraries.ja.md:35-36 |
| 小型 LCD の GUI（WUI）、音声認識、JPEG のデコード | L103、V205、V20x、V006、V307、V407、H417 | 3（範囲の判断） | 単発 | LCD、マイク | docs/dev/wch-evt-binary-libraries.ja.md:37-38, EVT APPLICATION/JPEG_decode_LTDC |

## マルチコア

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| HSEM・IPC の公開 API | H417/H416 | 実装済み（2026-11-17。`CH32RV.hsemTake/TryTake/Release()`・`ipcSend/Receive/OnReceive()`、C は ch32rv_multicore.h。CPU Core = V3F では IPC は false） 実機で通った系列（2026-11-19 の集計）: H417。 | 自動 | 自己（selfapi::test_cores_hsem・test_cores_ipc） | PS:66, PM:269-271 |
| V3F から使える周辺（Serial など） | H41x | 実装済み（2026-11-17。V3F の関数は割り込み有効で動き、V3F で始めた周辺の割り込みは V3F へ。共有のレジスタ（RCC・GPIO の設定・AFIO・EXTI）はコアのロック。約束は internal/ch32rv_v3f.h と CH32RV の README。V3F のヒープは未対応） 実機で通った系列（2026-11-19 の集計）: H417。 | 自動 | 自己（selfapi::test_cores_v3f_serial） | libraries/CH32RV/src/CH32RVSystem.h:201-202 |
| CPU Core = V3F のときに V5F を 2 つ目のコアにする（V3F が主の形の `setup1()` / `loop1()`・`startV5F()`。今は V5F が眠ったままで IPC は false） | H41x | 2（案） | 自動 | 自己（selfapi の cores を CPU Core = V3F でも 2 コアで） | docs/dev/h417-cores-design.ja.md（C7）、ch32rv_multicore.h |
| V3F のヒープ（malloc・new・String を 2 つのコアから。picolibc の malloc にロックが無い） | H41x | 実装済み（2026-11-20、CPU Core = V5F のビルドで malloc の入口を HSEM のチャネル 30 のロックで包む（ch32rv_heap_lock.c）。V3F を起こさなければ消える。h417qeu6-pico で両コアから壊れ 0） | 自動 | 自己（2 つのコアで割り当てと解放を繰り返し、壊れないこと） | internal/ch32rv_v3f.h、libraries/CH32RV/README.ja.md |
| V3F を外から止める・起動し直す（arduino-pico の `restartCore1()` / `idleOtherCore()` に当たるもの） | H41x | 2（案） | 自動 | 自己（止めて、もう一度 `startV3F()` が通ること） | docs/dev/h417-cores-design.ja.md:153 |
| V5F で休止・restart・WDT・フラッシュ、DFU の BOOT 域からの V5F | H41x | 2 | 自動 | 自己＋PC（DFU） | TODO:165-166 |
| H41x の休止で V5F・V3F を分けて止める | H41x | 2 | 単発 | 電流計 | libraries/CH32RV/README.ja.md:71 |

## ソフトウェアのライブラリ・範囲

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| RTOS の port（FreeRTOS、RT-Thread、HarmonyOS、TencentOS） | 9 family（EVT のある系列） | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 自動 | 自己 | PS:132-135, PM:272-275 |
| WCH EVT / SPL 互換 API | 全系列 | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 自動 | 自己（EVT の例をビルド） | docs/dev/project-scope.ja.md:28, FC:149 |
| ベンダ IDE とのバイナリ互換 | 全系列 | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | MounRiver のプロジェクト | docs/dev/project-scope.ja.md:30, FC:151 |
| センサ・表示器・ファイルシステム等の汎用ドライバの同梱 | — | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | 部品ごと | docs/dev/project-scope.ja.md:31, FC:148 |
| Arm 系の CH32F | CH32F | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | CH32F の石 | docs/dev/project-scope.ja.md:26, FC:150 |
| 無線 SoC（CH32V208W の無線、CH58x、CH59x） | — | 対象外（今は足さない。要望や必要が出たら個別に見直す） | 単発 | （除外の可能性） | docs/dev/project-scope.ja.md:27, FC:146 |
| software 実装の方針（hardware を隠す・割込みを長く止めるものは入れない） | — | 3（範囲の判断） | — | — | docs/dev/software-peripherals.ja.md:25-28 |

## 道具・書き込み・デバッグ

| 機能 | 系列 | 優先 | 試験 | 要るもの | 根拠 |
|---|---|---|---|---|---|
| 工場 UART ISP での書き込み | 全系列 | 2 | 単発 | USB-UART 変換、BOOT の端子（手作業） | docs/guide/upload-routes.ja.md:19 |
| 独自 bootloader（UF2 / UART） | 全系列 | 2 | 自動 | PC | docs/guide/upload-routes.ja.md:21 |
| user flash に置く自前の DFU bootloader（BOOT0 だけの系列向け） | V20x、V30x、V103、L103、V205、M030、V4x7 | 2 | 自動 | PC | docs/guide/upload-routes.ja.md:174 |
| 書き込み経路の未確認（参考。実装はある） | V002/V004/V005/V007/M007/V208/V303/V305/V317/M103/X033/X305/V467/H415/H416 | 2 | 単発 | 各石 | docs/guide/upload-routes.ja.md:58-76 |
| Windows の ch32rv-toolchain の大きさ | Windows | 実装済み（2026-11-22、23.1.6-1。呼ばない 6 つの複製を外し、zip 267 → 125 MB、展開 706 → 351 MB。CI の Windows の install-test で確かめた） | 単発 | Windows | TODO:211 |

計 184 行（BLE の除外を含む）。
