# 時間・休止・クロックの仕組み

[English](time-sleep-clock.md)

休止と起床、時計（RTC と BKP）、タイマーの入力、HSE、TouchKey が、機能をまたいで共有する決まりです。
系列ごとの癖（休止の印、RTC のレジスタの違いなど）は [系列ごとの注意点](../reference/chip-caveats.ja.md)、
フラッシュの書き込みは [フラッシュへの保存](../guide/flash-store.ja.md)、TIM の貸し借りは
[Timer resource の契約](timer-design.ja.md) が正本です。

## 1. すべてに当てる規則

[ADR-0016](../adr/0016-execution-model.ja.md) と [スケッチの組み立て方](../guide/sketch-guide.ja.md) の規則を、ここの機能にも当てます。

- **照会は観測だけ。** `read()`、`getCount()`、`available()` は、裏で何かを進めない。
- **待たない。** 受け付けは try、結果はオブジェクトが持ち、利用者が取りに来る。
- **利用者の関数は `deliverEvents()` の中で動く。** 例外は、`attachInterrupt()` と同じく利用者が割り込みの関数として渡したもの
  （`timerAttachInterrupt()`、`CH32RV.setAlarm()` のコールバック）だけ。
- **裏の仕事は `begin()` で登録する**（`ch32rv_service`）。利用者に `maintain()` を書かせない。
- **使わなければ 0 B。** 登録の表や予約の RAM を常に置かない。休止と端子の起床は別のファイルに分け、計算は 32 ビットにする
  （V003 では 64 ビットの割り算だけで 2.4 KB 増えた）。
- **名前は ESP32 と意味が同じときだけ同じにする。** ESP の名前のヘッダー（`esp_sleep.h` など）は作らない。
- **能力の無い系列でもビルドは通す。** 実行時に `begin()` などが false を返す。

## 2. 時間の段

時間に関わる処理は次の段で考え、上の段で足りるなら下の段を使いません。下の段ほど正確ですが、資源（TIM、割り込み）を使い、
書ける処理が狭くなります。

| 段 | 仕組み | 正確さ | 動く文脈 |
|---|---|---|---|
| 1 | SyncKit の `Deadline` / `Period` を `loop()` で確かめる | `loop()` の戻りしだい（ms）。遅れたら 1 回にまとめ、`missed()` で数が分かる | 通常 |
| 2 | TaskKit の `Work` を `wakeOn(Deadline)` / `wakeEvery(Period)` で起こす | 段 1 と同じ | 通常（`runOnce()` の中） |
| 3 | `timerBegin()`（arduino-esp32 3.x の形、`CH32RVHwTimer.h`）と Ticker | µs（割り込みの遅れの分ずれる） | 割り込み |
| 4 | ハードが直接やる: PWM、`tone()`、Servo、`CH32RVTimerInput`、ADC のトリガ | クロック単位 | なし |
| 休止中 | AWU、RTC のアラーム、LPTIM | 低速のクロックしだい | 起床の要因になるだけ |

## 3. クロック（HSE）

- HSE は Clock Source のメニュー（`clocksrc`: `internal` / `crystal`）で選ぶ。CPU Clock の各項目は、HSE の行（device-data の
  clock_configs.csv の `_HSE`）の PLL の値を持つ。HSE の周波数の正本はこのメニューで、USB HS の `hseHz` と Ethernet の HSE の
  既定もこの値を使う。
- `SystemInit()` は水晶の立ち上がりを約 10 ms 待つ。立たなければ、同じ項目の HSI の値で動く。どちらで動いているかは
  `CH32RV.getClockSource()` で分かる。
- コアの SysTick は、クロックが選んだ構成と違うとすぐに `SystemInit()` で戻す（デバッガ対策、`ch32rv_clock_is_ours()`）。
  休止から起きて HSI に戻ったクロックも、これで戻る。
- 動いている間にクロックを切り替える API は作らない。

ベンチの基板で測った HSE の立ち上がり（HSEON から HSERDY まで）は 0.9〜2.5 ms で、ストップからの起床にこの時間が加わります。
水晶の周波数は基板で違います（V307・V203・L103・V103・V205 は 8 MHz、V003・V006 は 24 MHz、H417 は 25 MHz）。X035 に HSE は
ありません。

## 4. 時刻源

- `millis()` は SysTick の 1 ms ごとの割り込みで数え、`micros()` はそれに SysTick のカウンタを足す。SyncKit の `Deadline` /
  `Period` は `millis()` を使う。
- **RTC のある系列では、`time()` / `gettimeofday()` を RTC から読み**、`settimeofday()` は RTC に書く。時刻はリセットと
  スタンバイをまたいで残る（電源か VBAT がある間）。RTC の無い系列では、`millis()` を 64 ビットに広げ、`settimeofday()` の
  ずれを足す。SNTP（NetworkTime）は `settimeofday()` で合わせる。
- RTC のカウンタは UNIX 秒。LSI のときは、最初の起動で LSI を 50 ms 測って 1 Hz にし、分周の値と印を BKP に残す。1 秒未満は
  分周のカウンタから出し、`settimeofday()` の 1 秒未満は BKP に覚えるずれで合わせる（分周のカウンタは書けない）。
  クロック源は RTC Clock のメニュー（LSI / LSE）。LSI は数 % ずれるので、時刻を保つ用途には LSE を勧める。

**休止の間の `millis()`。** 経過が測れた分だけ `millis()` を進めます。RTC のある系列は RTC で、AWU の系列は入る前に AWU の速さを
HSI で測っておきます。経過が分からない起床（端子で起き、時計が無いとき）では進めず、時刻の世代（`CH32RV.getTimeDomain()`）を
1 つ進めます。利用者とライブラリは、世代の変化で「期限の判断ができない」と知ります。未知の経過を推定で埋めません。

## 5. 休止

| 段 | API | RAM | 起きたあと | ESP32 で近いもの |
|---|---|---|---|---|
| idle | （WFI。クロックは全部動く） | 残る | 次の割り込みで続きから | 自動の CPU 待ち |
| 浅い休止 | `CH32RV.lightSleep()` | 残る | 呼んだ関数から戻る | light sleep |
| 深い休止 | `CH32RV.deepSleep()` | 消える（`keepRamInDeepSleep()` で一部を残す） | `setup()` から | deep sleep |

- **段は、モードの名前でなく、RAM が残るかで決める。** `lightSleep()` は RAM が残る中でいちばん深いモード（V003・X035 は
  スタンバイ、V307 はストップ）。
- **`deepSleep()` はどの系列でも「起きたら `setup()` から」。** リセットから戻るモードが無い系列（V003、X035、X3x5、H41x）では、
  いちばん深い休止で眠り、起きたらソフトで再起動する。起床の理由は `.noinit` の記録で再起動の向こうへ渡す。
- **スタンバイで RAM を残すのは、頼まれた 1 回だけ。** `keepRamInDeepSleep()` は PWR_CTLR の bit 16 / 17 を書いて読み戻し、
  立たなければ `false` を返す（V103 には無く、V30x には受け付けない石がある。型番では決めない）。残るのは 0x20000000 から
  最大 32 KB で、`.noinit` はその先頭に置いてある。ビットはスタンバイから起きた後も立ったままなので、`deepSleep()` が、
  頼まれていなければスタンバイの前に消す。普通の変数は起動時に初期化されるので、残すものは `CH32RV_NOINIT` で選ぶ。
  RAM の低電圧の形（RAMLV）は使わない。LPDS と一緒でないと効かず、LPDS を立てたスタンバイは V203 で起きなかった。
- **自動では休止しない。** `loop()` が空いたことを休止してよいことと同じにしない。利用者が呼ぶ前に自分の仕事を片付け、
  `Deadline` の残りで休止の長さを決める（`enableTimerWakeup(deadline.remaining() * 1000)`）。
- **起床の手段。** `enableTimerWakeup()`、`enablePinWakeup()`、`enableExtiLineWakeup()`、`enableAlarmWakeup()`。理由は
  `getWakeupCause()`。WFI は、決めた起床の要因が来るまで繰り返す（休止の直前に入った別の割り込みで、最初の WFI がすぐ戻るため）。
- **1 秒未満の端数**は、SysTick が動く普通の WFI で待つ（V103 だけは起きたまま待つ。chip-caveats）。

起床の手段と系列:

| 手段 | 系列 |
|---|---|
| 端子（EXTI） | 全系列 |
| AWU | V003、V00x、M030、X035 |
| RTC のアラーム | V103、V20x、V205、V30x、V4x7、L103 / M103、X305 / X315、H41x |

**WDT と休止。** 動いている IWDG は止められません（止めるキーが無く、LSI を切っても止まらない。オプションバイトにも休止中に止める
ビットが無い）。そこで `lightSleep()` の間は止まっているように見せます（Zephyr の `WDT_OPT_PAUSE_IN_SLEEP`、STM32 の IWDG_STOP と
同じ意味）。休止の直前に WDT の時間を最大に延ばし、それより長い休止は手前で起きて餌だけやってまた眠ります（コアの数命令だけで、
裏の仕事も利用者の関数も動かない）。起きたら利用者の時間に戻して餌をやります。WDT が有効なときの `deepSleep()` も同じ方法で眠って
から再起動し、無効なら本物のスタンバイを使います。分周と再読み込みを最大にした IWDG の時間は、V307 で 28.8 秒、V003 で 9.2 秒でした。

**休止の長さの正確さ**は時計しだいです。RTC の系列は PC の時計と 0.5 % 以内でした。AWU の系列は、起きている間と休止の間で時計の
速さが違い、V003 は 0.1 % 以内、X035 は 3 % 長く、V006 は 10 % 短く眠りました（休止の間に動く別の時計が無いので、休止の間の速さ
は測れない）。

## 6. RTC のアラームと BKP

- 独自の RTC クラスは作らず、ESP32 と同じく POSIX の時刻関数で扱う。アラームは `CH32RV.setAlarm(time_t | struct tm, callback)`・
  `clearAlarm()`・`getAlarm()`。RTCZero の項目ごとの一致のマスクは、暦を持つ RTC 向けで、ここの RTC（32 ビットの秒のカウンタと
  比較レジスタ 1 つ）には合わない。コールバックは割り込みの中で 1 回（時刻のあと 1 秒以内）。
- 比較レジスタは 1 つなので、休止とスケッチのアラームで分け合う（`ch32rv_rtc_alarm.c`）。休止は自分の終わりとスケッチの
  アラームの早いほうに合わせ、起きたらスケッチのを戻す。戻すときにもう過ぎていれば、割り込みを保留にして同じ割り込みの中で
  コールバックを呼ぶ。`enableAlarmWakeup()` では、アラームが先に来ると起床の理由が `CH32RVWakeupCause::Alarm` になる。
- BKP: DR1〜DR4 はコアが使い、DR5 以降をスケッチに出す（`getBackupRegister()` / `setBackupRegister()` /
  `getBackupRegisterCount()`、STM32duino の名前）。V103・V205・L103 / M103 は RM のとおり 10 本。V20x・V30x・V4x7 は RM が
  「最大 42」としか書かないので、DR42 に模様を書いて読み戻して決める（元の値は戻す）。H41x・X3x5 は `.noinit` の 16 語
  （チェック語つき、電源断で 0）。DR4 の下 10 ビットは `settimeofday()` のずれ、最上位ビットはスタンバイにアラームで入った印。
- RTC の初めての起動では、RTCSEL が LSI 以外を選んでいるときだけバックアップ領域をリセットする（電源投入の後は 0 なので
  リセットしない）。そうしないと、`time()` より前に書いた BKP が消える。

## 7. 資源の所有

| 資源 | 持ち方 |
|---|---|
| TIM | リース（[Timer resource の契約](timer-design.ja.md)）。入力捕捉・エンコーダ・`timerBegin()` は `TryAcquire` で借り、借りられなければ `begin()` が false（`timerBegin()` は NULL）。手放すとき、コアの `stop_hardware()` がスレーブモード（SMCFGR）も消す |
| ADC | `analogRead()` と `touchRead()` は短く使って返す。AdcStream の動作中に呼んではいけない |
| EXTI の線 | 1 本に 1 つの持ち主。端子での起床も同じ線を使う。GPIO 以外の線（RTC のアラーム、PVD、USB の起床）はコアが持つ |
| RTC と BKP | コアが持つ（`time()` の元）。BKP は 6 のとおり分ける |
| フラッシュ | 保存の領域はリンカーで確保する（[フラッシュへの保存](../guide/flash-store.ja.md)） |

## 8. タイマーの入力（CH32RVTimerInput）

- `CH32RVPulseCapture` は PWM 入力モード（TI1 から IC1 と IC2、スレーブのリセットモード）で、周期と High の時間を割り込み無しで
  取る。`read()` は最新の 1 周期を返す。測れる最も低い周波数を `begin()` で決め、それで分解能が決まる。
- `stalled()` は「桁あふれが起きてから、`read()` が周期を返すまで true」。`minHz` より少しだけ遅い信号では桁あふれと立ち上がりが
  交互に来るので、フラグだけでは止まったのか遅いのか分からないため。
- `CH32RVEncoder` は ESP32Encoder と同じ名前（`attachFullQuad()`、`attachHalfQuad()`、`getCount()`（64 ビット）、`clearCount()`、
  `setCount()`、`pauseCount()`、`resumeCount()`、`setFilter()`）。16 ビットを越える分は更新の割り込みで数える。利用者の
  コールバックは無い。
- `CH32RVInputCapture` はエッジを全部残す。割り込みが列に積むか、エッジごとにコールバックへ渡す。
- 端子は、石が持つどの経路のチャネルでもよい（既定の端子、remap の先、端子ごとの AF。`ch32rv_timer_pad_find`）。
  `CH32RVPulseCapture` とエンコーダは CH1 か CH2（スレーブのリセットとエンコーダのモードがこの 2 本につながる）、
  `CH32RVInputCapture` はどのチャネルでもよい。タイマーの無い端子では `begin()` / `attach*()` が false。
- 後から `analogWrite()`・`tone()`・Servo がタイマーを取ると、オブジェクトは止まる（`read()` が false、`getCount()` は最後の値、
  `isAttached()` が false）。ストップとスタンバイの間はタイマーも止まり、数えた分は失われる。
- 端子を GPIO の出力にしたままでも、タイマーは端子のレベルを読む（端子ごとに AF を選ぶ V205・X315・H417 も同じ）。配線なしで
  自分の出力を測る試験ができる。
- **カウンタを止めたまま UG を出しても、カウンタは 0 に戻らない**（分周の値は入る。STM32 と違う）。`ch32rv_timer_apply_base()`
  はカウンタに 0 を書く。

## 9. TouchKey

`touchRead(pin)` は ESP32 と同じく生の数値を返します（正規化しない）。どの系列でも、指で触ると値が増える向きにそろえます。
`touchSetCycles()` で充電の時間を決めます。測り方は系列で 4 通りです（`wiring_analog.c`）。

| 系列 | 方式 | 既定 |
|---|---|---|
| V006 / V007 / M007、X035、V20x / V30x、L103 / M103、H41x | ADC1 に重なった TKey。CTLR1 の bit 24 で変換が充電と放電になり、値は充電の時間に比例する | 何もつながない端子で範囲の半分前後になる充電の時間（X035 0x30、V006 0xC、V20x / V30x 0x4。L103 は 200 ns、H41x は 500 ns を ADC のクロック・HCLK に直す） |
| V205 | 専用の TKEY ブロック。35 µA の電流源で決まった時間だけ充電して ADC で変換する | 500 ns |
| V103 | TKEY_V。端子の発振を 1 周期（500 µs か 1 ms）数える。触ると数が減るので、16383 から引いて返す | — |
| V002〜V005（TouchKey が無い） | 端子の内部プルで作る RC の傾きを、短いサンプル時間の ADC で途中を取る。上がりと下がりを交互に取って差を返し、端子全体の電圧のずれ（手が GND に触れる、USB のノイズ）を消す | 上がりと下がり 16 回ずつ。1 回 0.2〜0.5 ms |

- TKey で測るときだけ、サンプル時間を最短にし、外部トリガ（EXTTRIG）を下ろす。`analogRead()` の最長のサンプル時間のままでは
  0 か 4095 しか出ない。
- V002〜V005 では、変換の開始を毎回 ADCCLK の同じ位相に合わせる。合わせないと、ばらつきが 10〜20 倍になる。
- L103 を 8 MHz で動かすと、いちばん短い充電（1 クロック、250 ns）で何もつながない端子が上限（4095）になる。
