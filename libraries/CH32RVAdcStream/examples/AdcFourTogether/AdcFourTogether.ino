// en: CH32X305 / X315: four pins on the four ADCs converted at the same instant, or one signal at four times the rate.
// ja: CH32X305 / X315: 4 つの ADC の 4 本の端子を同じ瞬間に変換する。または 1 つの信号を 4 倍の速さで取り込む。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: CH32RV_ADC_UNITS */

#include <CH32RVAdcStream.h>

// en: One pin of each ADC. / ja: ADC ごとに 1 本。
static const pin_size_t PINS[4] = {PA2, PB6, PA8, PA0};
// en: 0: the four at one instant. 4: each 4 ADC clocks (a quarter of a conversion) after the one before; wire one
//     signal to all four.
// ja: 0: 4 本を同じ瞬間に。4: 1 つ前の ADC から 4 ADC クロック（変換の 1/4）ずつ遅らせる。1 つの信号を 4 本へつなぐ。
static const uint8_t DELAY = 0;
static const uint16_t SAMPLES = 256;     // per half, each ADC

static CH32RVAdcStream adc[4];
static uint16_t buffer[4][2 * SAMPLES];
static bool begun;

void setup()
{
  Serial.begin(115200, SERIAL_8N1, RX, TX);
  begun = adc[0].begin(PINS[0], 0xFFFFFFFF);         // the fastest
  for (uint8_t k = 1; k < 4; k++)
  {
    // en: Each follows the one before, so the delays add up.
    // ja: 1 つ前に続けるので、遅れは積み上がる。
    begun = begun && adc[k].begin(PINS[k], 0xFFFFFFFF) && adc[k].follow(adc[k - 1], DELAY);
  }
  Serial.printf("ADC_FOUR begin=%d rate=%lu each\r\n", begun ? 1 : 0, (unsigned long)adc[0].sampleRate());
}

void loop()
{
  if (!begun)
  {
    return;
  }
  // en: The followers first, the first ADC last: its start starts all four.
  // ja: 続く側を先に、先頭の ADC を最後に。先頭の開始で 4 つとも始まる。
  for (int8_t k = 3; k >= 0; k--)
  {
    adc[k].startContinuous(buffer[k], SAMPLES);
  }
  while (!adc[3].buffersFilled())
  {
  }
  adc[0].stop();                                     // and the followers with it
  // en: Sample i of the four, in time order. / ja: 4 つの i 番目のサンプル。時刻の順。
  for (uint8_t i = 0; i < 8; i++)
  {
    Serial.printf("ADC_FOUR %u: %u %u %u %u\r\n", i, buffer[0][i], buffer[1][i], buffer[2][i], buffer[3][i]);
  }
  delay(1000);
}
