// en: DShot from the PIOC: dshot.S sends a motor's ESC its throttle on IO0 and, in bidirectional DShot, reads the
//     motor's speed back on the same line right after each frame. The throttle comes from Serial.
// ja: PIOC で DShot。dshot.S が IO0 からモーターの ESC にスロットルを送り、双方向 DShot では、フレームのすぐ後に同じ線で
//     返ってくるモーターの速さを読む。スロットルは Serial から入れる。
// en: Take the propeller off first. Wiring and operation: README.md.
// ja: 先にプロペラを外す。配線と操作: README.ja.md。

/* requires: CH32RV_PIOC_BASE */

#include <CH32RVPioc.h>

PIOC_IMAGE(dshot);
CH32RVPioc pioc;

static const uint32_t KBITS = 300;          // en: DShot150, 300 or 600 / ja: DShot150、300、600
static const bool BIDIRECTIONAL = true;     // en: false: plain DShot, no speed back / ja: false は普通の DShot で、速さは返らない
static const uint8_t MOTOR_POLES = 14;      // en: the motor's magnets / ja: モーターの磁石の数

// en: IO0's pad: PA0 on CH32H417, PC7 on CH32X035, PC18 on CH32X033 (SWD's too), PB10 on CH32V205. For bidirectional DShot a pull-up of 4.7 to 10 kOhm to 3.3 V on it.
// ja: IO0 の端子。CH32H417 は PA0、CH32X035 は PC7、CH32X033 は PC18（SWD と兼用）、CH32V205 は PB10。双方向 DShot では 3.3 V への 4.7〜10 kΩ のプルアップを付ける。
#if defined(CH32RV_SERIES_CH32X035)
static const int IO0_PIN = PC7;
#elif defined(CH32RV_SERIES_CH32X033)
static const int IO0_PIN = PC18;   // en: its only IO0 pad, SWD's too / ja: 唯一の IO0 の端子で、SWD と兼用
#elif defined(CH32RV_SERIES_CH32V205)
static const int IO0_PIN = PB10;
#else
static const int IO0_PIN = PA0;
#endif

// en: dshot.S's waits (d1 .. d5) from the PIOC's clock; the cycles are in its head comment.
// ja: PIOC のクロックから dshot.S の待ち（d1〜d5）を作る。サイクル数は dshot.S の先頭の説明にある。
static uint8_t waits[5];

static uint8_t turns(int32_t cycles, int32_t each) {
  const int32_t n = (cycles + each / 2) / each;
  return (uint8_t)(n < 1 ? 1 : n > 255 ? 255 : n);
}

static void setWaits() {
  const int32_t clock = (int32_t)CH32RVPioc::clockHz();
  const int32_t bit = clock / (int32_t)(KBITS * 1000);
  const int32_t answerBit = clock / (int32_t)(KBITS * 1250);
  waits[0] = turns(bit * 3 / 8 - 4, 3);                  // en: a 0's pulse, 3/8 of a bit / ja: 0 のパルス。1 ビットの 3/8
  waits[1] = turns(bit - 6 * waits[0] - 16, 3);
  waits[2] = turns(answerBit / 2 - 13, 3);
  waits[3] = turns(answerBit - 8, 5);
  waits[4] = turns(clock / 10000, 1280);                 // en: 100 us for the answer / ja: 返事を待つ 100 µs
}

// en: The frame: 11 bits of throttle, the telemetry request (0) and 4 bits of checksum, upside down in
//     bidirectional DShot.
// ja: フレーム: スロットル 11 ビット、テレメトリの要求（0）、チェックサム 4 ビット。双方向 DShot ではチェックサムを反転する。
static uint16_t frameOf(uint16_t throttle) {
  const uint16_t v = (uint16_t)(throttle << 1);
  uint16_t sum = (uint16_t)(v ^ v >> 4 ^ v >> 8);
  if (BIDIRECTIONAL) {
    sum = (uint16_t)~sum;
  }
  return (uint16_t)(v << 4 | (sum & 0xF));
}

// en: The answer's 20 bits are four groups of 5, each standing for 4 bits: 12 of value and 4 of checksum. Returns
//     the value, -1 for a group that stands for nothing or a wrong checksum.
// ja: 返事の 20 ビットは 5 ビットの組が 4 つで、それぞれ 4 ビットを表す。値が 12 ビット、チェックサムが 4 ビット。値を返す。
//     何も表さない組か、チェックサムの違いは -1。
static int32_t valueOf(uint32_t bits) {
  static const uint8_t groups[16] = {0x19, 0x1B, 0x12, 0x13, 0x1D, 0x15, 0x16, 0x17,
                                     0x1A, 0x09, 0x0A, 0x0B, 0x1E, 0x0D, 0x0E, 0x0F};
  uint32_t v = 0;
  for (int8_t shift = 15; shift >= 0; shift -= 5) {
    uint8_t n = 0;
    while (n < 16 && groups[n] != (bits >> shift & 0x1F)) {
      n++;
    }
    if (n == 16) {
      return -1;
    }
    v = v << 4 | n;
  }
  return ((v ^ v >> 4 ^ v >> 8 ^ v >> 12) & 0xF) == 0xF ? (int32_t)(v >> 4) : -1;
}

// en: The value: 3 bits of exponent and 9 of mantissa, the microseconds of one electrical turn; all ones: stopped.
// ja: 値は指数 3 ビットと仮数 9 ビットで、電気角 1 回転の µs。全部 1 なら止まっている。
static uint32_t rpmOf(int32_t value) {
  const uint32_t us = (uint32_t)(value & 0x1FF) << (value >> 9);
  return value == 0xFFF || us == 0 ? 0 : 60000000u / us / (MOTOR_POLES / 2);
}

static uint16_t throttle;      // en: 0 stop, 48 .. 2047 the power / ja: 0 は停止、48〜2047 が出力
static uint32_t throttleAt, shownAt, answers, misses;
static int32_t lastValue = -1;

static void readThrottle() {
  static uint16_t typed;
  static bool any;
  while (Serial.available()) {
    const int c = Serial.read();
    if (c >= '0' && c <= '9') {
      typed = (uint16_t)(typed > 2047 ? 2048 : typed * 10 + (c - '0'));
      any = true;
    } else if (any) {
      throttle = typed > 2047 ? 2047 : typed < 48 ? 0 : typed;
      throttleAt = millis();
      typed = 0;
      any = false;
    } else if (c != '\r' && c != '\n') {
      throttle = 0;            // en: any other key stops / ja: ほかのキーはどれも停止
    }
  }
  if (throttle && millis() - throttleAt > 5000) {
    throttle = 0;              // en: stops by itself after 5 s / ja: 5 秒で自動的に止まる
    Serial.println("stop");
  }
}

void setup() {
  Serial.begin(115200);
  pioc.begin(PIOC_IMAGE_OF(dshot), IO0_PIN);
  setWaits();
}

void loop() {
  readThrottle();

  const uint16_t frame = frameOf(throttle);
  const uint8_t bytes[2] = {(uint8_t)(frame >> 8), (uint8_t)frame};
  pioc.writeData(1, waits, sizeof waits);
  pioc.writeData(8, bytes, sizeof bytes);
  pioc.command(BIDIRECTIONAL ? 2 : 1);
  const int status = pioc.waitDone(5);
  if (BIDIRECTIONAL) {
    uint8_t g[3];
    pioc.readData(10, g, sizeof g);
    const int32_t value = status == 0 ? valueOf((uint32_t)(g[0] & 0xF) << 16 | (uint32_t)g[1] << 8 | g[2]) : -1;
    if (value < 0) {
      misses++;
    } else {
      lastValue = value;
      answers++;
    }
    if (millis() - shownAt >= 500) {
      shownAt = millis();
      if (answers) {
        Serial.printf("throttle %u  %lu rpm  (%lu answers, %lu missed)\r\n", throttle,
                      (unsigned long)rpmOf(lastValue), (unsigned long)answers, (unsigned long)misses);
      } else {
        Serial.printf("throttle %u  no answer\r\n", throttle);
      }
      answers = misses = 0;
    }
  }
  delay(1);                    // en: an ESC wants frames all the time / ja: ESC にはフレームを送り続ける
}
