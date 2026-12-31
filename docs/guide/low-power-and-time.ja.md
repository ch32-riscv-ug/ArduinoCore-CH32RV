# 休止と時刻

[English](low-power-and-time.md)

電気を減らして待つ方法、時刻を保つ方法、止まったときに自分で立ち直る方法（ウォッチドッグ）をまとめます。
関数の名前は `CH32RV.` で始まり、`#include <CH32RV.h>` で使います。

## どれで待つか

| 待ち方 | 止まるもの | 戻り方 | 使いどころ |
|---|---|---|---|
| `delay(ms)` | 何も止まらない | 続きから | 短い待ち |
| `CH32RV.idle(ms)` | CPU だけ | 続きから | UART、USB、PWM、DMA を動かしたまま電気を減らす |
| `CH32RV.waitForPin(pin, FALLING, ms)` | CPU だけ | 続きから | 端子の変化を待つ |
| `CH32RV.lightSleep()` | ほとんどのクロック。UART の受信、PWM、USB も止まる | **続きから**。変数と端子の状態は残る | 数秒〜数時間おきに測る |
| `CH32RV.deepSleep()` | 上に加えて RAM も（スタンバイのある系列） | **`setup()` から**。変数は消える（一部を残せます。下） | いちばん電気を減らしたい |

コアが勝手に眠ることはありません。呼んだときだけ眠ります。

```cpp
#include <CH32RV.h>

void setup() {
  Serial.begin(115200);
  pinMode(PA1, INPUT_PULLUP);
}

void loop() {
  Serial.println(analogRead(A0));

  CH32RV.enableTimerWakeup(10 * 1000000ULL);   // 10 秒後（単位は µs）
  CH32RV.enablePinWakeup(PA1, LOW);            // または PA1 が Low になったら
  CH32RV.lightSleep();                         // 送信中の Serial は送り終えてから眠る
  if (CH32RV.getWakeupCause() == CH32RVWakeupCause::Pin) {
    Serial.println("ボタンで起きた");
  }
}
```

ESP32 の `esp_sleep_enable_timer_wakeup()` と `esp_light_sleep_start()` に当たります。

### `deepSleep()` の間も値を残す

`deepSleep()` から起きると `setup()` から始まり、普通の変数は初期値に戻ります。次へ渡したい値は、`CH32RV_NOINIT` を付けた変数に置き、眠る前に `CH32RV.keepRamInDeepSleep()` を呼びます。

```cpp
static uint32_t marker CH32RV_NOINIT;   // 起動時に初期化されない変数。初期値は書けない
static uint32_t wakes CH32RV_NOINIT;

void setup() {
  if (marker != 0x5EC0BD01) {           // 電源を入れた直後は中身が決まっていない
    marker = 0x5EC0BD01;
    wakes = 0;
  }
  wakes++;

  CH32RV.keepRamInDeepSleep();          // 次の 1 回だけに効く。残せない石では false
  CH32RV.enableTimerWakeup(10 * 1000000ULL);
  CH32RV.deepSleep();
}
```

- **目印の変数で、自分が書いた値かを必ず確かめてください。** 電源を入れた直後は、何が入っているか分かりません。
- `keepRamInDeepSleep()` は眠るたびに呼びます。起きると切れた状態に戻ります。`keepRamInDeepSleep(false)` で取り消せます。
- 残す間は休止の電流が増えます。データシートの代表値では、L103 で 0.37 → 2.8 µA、V203（64 KB 品）で 0.5 → 1.1 µA、V407 で 1.5 → 2.9 µA、V205 で 3.5 → 24 µA です。
- V103 と、V30x の一部の石では残せず、`false` が返ります。数個の値なら、どちらでも `CH32RV.setBackupRegister()` に置けます。
- スタンバイの無い系列（V003、V00x、M030、X033 / X035、X305 / X315、H41x）では RAM が消えないので、呼ばなくても残ります。呼んでも `true` が返るだけです。
- `CH32RV_NOINIT` の変数は、`CH32RV.restart()`、ウォッチドッグ、NRST のリセットでも残ります。ただし、ツール → Remote Update で更新した直後と、前のスケッチに戻った直後の起動では残りません（ローダーが入れ替えに RAM を使うため）。

動く例は [DeepSleepRecord](../../libraries/CH32RV/examples/06.System/DeepSleepRecord/README.ja.md) です。

### 眠るときの注意

- **眠っている間はプローブがつながりにくくなります。** 起きている時間がほとんど無いスケッチを書くと、次の書き込みが難しくなります。作っている間は、`setup()` の先頭に `delay(3000);` を置いて、リセットの直後に書ける時間を作ってください。
- 起きてから次の休止まで、前に設定した起こし方が残ります。`CH32RV.disableWakeup()` で全部外せます。
- 電気の量は、石より基板で決まることが多いです。レギュレーター、LED、プルアップ、つないだモジュール、浮いた入力の端子を先に見てください。使わない端子は `INPUT_PULLUP` か `INPUT_PULLDOWN` にします。
- H41x と X305 / X315 にはスタンバイがありません。`deepSleep()` は、`lightSleep()` と同じ休止の後に再起動します。
- `idle()` と `waitForPin()` で CPU が止まらず、電気が減らないことがあります（待ちの動きは同じです）。V103 ではいつも、V003・V203 / V208・X033 / X035・X305 / X315・V303〜V317 では DMA や USB、ネットワークを使っている間です。
- 起きる時刻は、内蔵の低速クロックの誤差だけずれます。正確に起きたいときは、RTC と 32.768 kHz の水晶を使います（下）。

例: [SleepLogger](../../libraries/CH32RV/examples/06.System/SleepLogger/README.ja.md)、[DeepSleepRecord](../../libraries/CH32RV/examples/06.System/DeepSleepRecord/README.ja.md)、[RtcAlarm](../../libraries/CH32RV/examples/06.System/RtcAlarm/README.ja.md)、[LowPowerTick](../../libraries/CH32RVLowPowerTimer/examples/LowPowerTick/README.ja.md)（L103 / M103、H41x）。

## 時刻

時刻は、PC や ESP32 と同じ `time()`、`localtime_r()`、`strftime()` で読みます。

```cpp
#include <time.h>

time_t now = time(nullptr);
struct tm t;
localtime_r(&now, &t);
char text[32];
strftime(text, sizeof text, "%Y-%m-%d %H:%M:%S", &t);
Serial.println(text);
```

### 時計を合わせる

| やり方 | 書き方 |
|---|---|
| ネットワークから | `configTzTime("JST-9", "pool.ntp.org");`（[ネットワークの使い方](networking.ja.md)） |
| 自分で（PC から送る、GPS、外付けの RTC） | `setenv("TZ", "JST-9", 1); tzset();` の後、`mktime()` で作った値を `settimeofday()` に渡す |

### 電源やリセットのあと

| 系列 | リセットのあと | 電源を切ったあと |
|---|---|---|
| RTC のある系列（V103、V20x、V205、V30x、V4x7、L103 / M103、X305 / X315、H41x） | 続く | 1970 年から。VBAT に電池があれば続く（X305 / X315 を除く） |
| RTC の無い系列（V003、V00x、M007、M030、X033 / X035） | 1970 年から | 1970 年から |

- RTC は、既定では内蔵の低速クロックで動きます。1 日に数分ずれることがあります。基板に 32.768 kHz の水晶があれば、ツール → **RTC Clock** で選ぶと、1 日に数秒以内になります（[RTC Clock](board-menus.ja.md)）。
- RTC の無い石で正確な時刻が要るときは、DS3231 などの外付けの RTC を I2C でつなぎます。

### 決まった時刻に動かす

```cpp
volatile bool rang;
void onAlarm() { rang = true; }            // 割り込みの中。印だけ付ける

CH32RV.setAlarm(time(nullptr) + 60, onAlarm);   // 60 秒後に 1 回
```

`CH32RV.enableAlarmWakeup()` を足すと、その時刻に休止から起きます。RTC のある系列だけです。

一定の間隔で動かすだけなら、時刻は要りません。`loop()` の中で `millis()` の差を見るか（[スケッチの組み立て方](sketch-guide.ja.md)）、[Ticker](../../libraries/Ticker/README.ja.md) を使います。

## リセットをまたいで残す

```cpp
uint16_t boots = CH32RV.getBackupRegister(0) + 1;
CH32RV.setBackupRegister(0, boots);
```

16 ビットの値を、V103 / V205 / L103 / M103 は 6 個、V20x / V30x / V4x7 は 6 個か 38 個、H41x / X305 / X315 は 16 個まで残せます。`CH32RV.getBackupRegisterCount()` で数が分かり、RTC の無い系列では 0 です。電源を切っても残したい値は [データを残す](storage.ja.md) を見てください。

なぜ再起動したのかは `CH32RV.getResetReasonName()` で分かります（`"software"`、`"watchdog"` など）。

## ウォッチドッグ

スケッチが止まったとき、自動で再起動させます。

```cpp
void setup() {
  CH32RV.wdtEnable(2000);     // 2 秒の間 wdtFeed() が無ければリセット
}

void loop() {
  CH32RV.wdtFeed();
  // …
}
```

- 一度始めると止められません。`loop()` の 1 周より、余裕を持って長い時間にします。
- 時間は内蔵の低速クロックで数えるので、石によって大きくずれます。頼んだ時間より短くなることはあっても、長くなることはないように選びます。
- `lightSleep()` の間は、コアが代わりに餌をやります。
- `setup()` の前から見張りたいときは、ツール → [Watchdog Auto Start](board-menus.ja.md) があります。
- M030 には、このウォッチドッグがありません（`wdtEnable()` が false）。

例: [WatchdogRecovery](../../libraries/CH32RV/examples/06.System/WatchdogRecovery/README.ja.md)。
