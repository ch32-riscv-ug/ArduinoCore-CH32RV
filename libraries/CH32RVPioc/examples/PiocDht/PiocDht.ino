// en: A DHT11 / DHT22 temperature and humidity sensor read by the PIOC: dht.S sends the start pulse and takes the 40
//     bits on IO0. The main core neither waits for them nor turns its interrupts off.
// ja: 温湿度センサー DHT11 / DHT22 を PIOC で読む。dht.S が IO0 に開始のパルスを出し、40 ビットを受け取る。メインのコアは
//     その間待たず、割り込みも止めない。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: CH32RV_PIOC_BASE */

#include <CH32RVPioc.h>

PIOC_IMAGE(dht);
CH32RVPioc pioc;

// en: true: a DHT11. false: a DHT22 (AM2302, AM2301).
// ja: true は DHT11。false は DHT22（AM2302、AM2301）。
static const bool IS_DHT11 = false;

// en: IO0's pad: PA0 on CH32H417, PC7 on CH32X035, PC18 on CH32X033 (SWD's too), PB10 on CH32V205. A pull-up of 4.7 to 10 kOhm to 3.3 V on it.
// ja: IO0 の端子。CH32H417 は PA0、CH32X035 は PC7、CH32X033 は PC18（SWD と兼用）、CH32V205 は PB10。3.3 V への 4.7〜10 kΩ のプルアップを付ける。
#if defined(CH32RV_SERIES_CH32X035)
static const int IO0_PIN = PC7;
#elif defined(CH32RV_SERIES_CH32X033)
static const int IO0_PIN = PC18;   // en: its only IO0 pad, SWD's too / ja: 唯一の IO0 の端子で、SWD と兼用
#elif defined(CH32RV_SERIES_CH32V205)
static const int IO0_PIN = PB10;
#else
static const int IO0_PIN = PA0;
#endif

// en: Starts a reading; the PIOC does the rest.
// ja: 読み取りを始める。残りは PIOC がする。
static void startReading() {
  // en: The turns of dht.S's wait that make one microsecond: 3 * turns + 4 cycles.
  // ja: dht.S の待ちで 1 µs になる回数: 3 * 回数 + 4 サイクル。
  const int32_t turns = (int32_t)((CH32RVPioc::clockHz() / 1000000 - 4 + 1) / 3);
  pioc.write(0, IS_DHT11 ? 20 : 2);   // en: the start pulse, ms / ja: 開始のパルス（ms）
  pioc.write(1, (uint8_t)(turns < 1 ? 1 : turns > 255 ? 255 : turns));
  pioc.command(1);
}

static void show(const uint8_t *b) {
  if ((uint8_t)(b[0] + b[1] + b[2] + b[3]) != b[4]) {
    Serial.println("checksum error");
    return;
  }
  float humidity, temperature;
  if (IS_DHT11) {
    humidity = b[0] + b[1] / 10.0f;
    temperature = b[2] + (b[3] & 0x7F) / 10.0f;
    temperature = b[3] & 0x80 ? -temperature : temperature;
  } else {
    humidity = (b[0] << 8 | b[1]) / 10.0f;
    temperature = ((b[2] & 0x7F) << 8 | b[3]) / 10.0f;
    temperature = b[2] & 0x80 ? -temperature : temperature;
  }
  Serial.print(temperature, 1);
  Serial.print(" C  ");
  Serial.print(humidity, 1);
  Serial.println(" %");
}

static uint32_t startedAt;
static bool reading;

void setup() {
  Serial.begin(115200);
  pioc.begin(PIOC_IMAGE_OF(dht), IO0_PIN);
  startedAt = millis();
}

void loop() {
  const uint32_t passed = millis() - startedAt;
  if (!reading) {
    if (passed >= 2500) {   // en: a DHT22 wants 2 s between readings / ja: DHT22 は読み取りの間に 2 秒要る
      startedAt = millis();
      reading = true;
      startReading();
    }
  } else if (pioc.done()) {
    reading = false;
    if (pioc.result() == 0) {
      uint8_t bytes[5];
      pioc.readData(8, bytes, sizeof bytes);
      show(bytes);
    } else {
      Serial.println("broken off");
    }
  } else if (passed >= 100) {
    // en: Still waiting for the sensor's answer: begin again to stop it.
    // ja: まだセンサーの返事を待っている。begin し直して止める。
    reading = false;
    pioc.begin(PIOC_IMAGE_OF(dht), IO0_PIN);
    Serial.println("no sensor");
  }
  // en: The main core is free for other work here.
  // ja: ここでメインのコアは別の仕事ができる。
}
