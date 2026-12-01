// en: Give a slow timer interrupt a less urgent priority so a fast one keeps running while it runs.
// ja: 遅いタイマー割り込みの優先度を下げ、その処理中も速いタイマー割り込みが動くようにする。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

#include <CH32RVTimer.h>
#include <ch32rv_priority.h>

static uint8_t ownerIdentity;
static CH32RVTimerLease slowLease, fastLease;
static uint32_t slowIrq;
static volatile uint32_t fastCount;  // en: the fast timer's interrupts so far / ja: 速いタイマーの割り込みの回数
static volatile uint32_t during;     // en: how many came during the last slow handler / ja: 直前の遅い処理の間に来た数
static volatile bool fired;

// en: The fast one: 5 kHz, at the most urgent level (0), as the core's own interrupts.
// ja: 速い方: 5 kHz、コアの割り込みと同じ一番急ぎのレベル（0）。
static void onFast(void *)
{
    fastCount = fastCount + 1;
}

// en: A deliberately slow handler: a busy loop of a few milliseconds.
// ja: わざと遅い割り込み処理: 数ミリ秒の空回り。
static void onSlow(void *)
{
    const uint32_t before = fastCount;
    for (volatile uint32_t i = 0; i < F_CPU / 2000u; i++) {
    }
    during = fastCount - before;
    fired = true;
}

static void onQuiesce(void *, uint8_t, uint8_t)
{
}

static const CH32RVTimerOwner owner = {&ownerIdentity, onQuiesce, nullptr};

// en: A free timer counting at 10 kHz, updating every period + 1 counts, with its handler attached.
// ja: 空いているタイマーを 10 kHz で数え、period + 1 カウントごとに更新し、処理をつなぐ。
static bool startTimer(CH32RVTimerLease &lease, uint16_t period, void (*fn)(void *), uint32_t *irq)
{
    for (size_t i = 0; i < ch32rv_timer_count(); i++) {
        const CH32RVTimerCapability *cap = ch32rv_timer_capability(i);
        const CH32RVTimerRequest request = {
            cap->number, CH32RV_TIMER_WHOLE,
            {(uint16_t)(ch32rv_timer_clock_hz(cap->number) / 10000u - 1u), period, 0u}};
        lease = ch32rv_timer_try_acquire(&request, &owner);
        if (ch32rv_timer_lease_valid(&lease)) {
            if (irq) {
                *irq = cap->update_irq;
            }
            return ch32rv_timer_apply_base(&lease) && ch32rv_timer_attach_update_interrupt(&lease, fn, nullptr) &&
                   ch32rv_timer_start(&lease);
        }
    }
    return false;
}

void setup()
{
    Serial.begin(115200, SERIAL_8N1, RX, TX);
    while (!Serial) {
    }
    // en: The slow one every 0.5 s, the fast one every 0.2 ms.
    // ja: 遅い方は 0.5 秒ごと、速い方は 0.2 ms ごと。
    if (!startTimer(slowLease, 4999u, onSlow, &slowIrq) || !startTimer(fastLease, 1u, onFast, nullptr)) {
        Serial.println("no two timers free");
    }
    Serial.print("preemption levels: ");
    Serial.println(CH32RV_IRQ_PREEMPT_LEVELS);
}

void loop()
{
    static uint32_t round;
    // en: Every 4 handlers, switch the slow one between the fast one's level (0: the fast one waits for it) and
    //     the next one down (1: the fast one interrupts it).
    // ja: 4回ごとに、遅い方を速い方と同じレベル（0: 速い方は処理の終わりを待つ）と1つ下のレベル
    //     （1: 速い方が処理に割り込む）で切り替える。
    if (fired) {
        fired = false;
        const unsigned level = (round++ / 4u) % 2u;
        Serial.print("level ");
        Serial.print(ch32rv_irq_get_priority(slowIrq) >> (8 - CH32RV_IRQ_PREEMPT_BITS));
        Serial.print(": the fast timer came ");
        Serial.print(during);
        Serial.println(" times during the slow handler");
        ch32rv_irq_set_priority(slowIrq, CH32RV_IRQ_PRIORITY(level));
    }
}
