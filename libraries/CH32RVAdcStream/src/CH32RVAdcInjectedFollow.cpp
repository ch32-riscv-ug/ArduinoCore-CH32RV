/* CH32RVAdcInjected::follow() and alternate(front) (X305 / X315): the injected
 * groups of up to four ADCs on one ADC's starts. A group with CTLR2.INJECON
 * takes the start of the ADC in CTLR2.CONTS, its pre-stage, the pre-stage's
 * CONCFG.INJEDLY ADC clocks later. CONCFG.INJENUM makes each ADC of a set
 * count the starts, and INJESEQ is the one it converts on: the turns, where
 * every group has the front as its pre-stage. A start passes the pre-stage
 * whether it is its turn or not (measured). Linked only with the two. */
#include "CH32RVAdcInjected.h"

#include "internal/ch32rv_adc_run.h"

#if defined(CH32RV_ADC_MULTI)

#define CTLR2(i)  CH32RV_ADC_CTLR2_AT(CH32RV_ADC_UNIT(i))
#define CONCFG(i) CH32RV_ADC_CONCFG_AT(CH32RV_ADC_UNIT(i))

namespace {
constexpr uint32_t CTLR2_JSWSTART = 1u << 21;
constexpr uint32_t DELAY_SHIFT = 8u, DELAY_MASK = 0x3Fu << DELAY_SHIFT;
constexpr uint32_t TURN_SHIFT = 16u, TURNS_SHIFT = 18u, TURNS_MASK = 0xFu << TURN_SHIFT;
CH32RVAdcInjected *members[CH32RV_ADC_COUNT];   /* those that joined another, by their ADC */
}  // namespace

/* The checks both ways of joining share, and the join. */
bool CH32RVAdcInjected::join(CH32RVAdcInjected &front, uint8_t delay, uint8_t turn)
{
    const uint32_t mine = CTLR2(_adc);
    /* The pre-stage is the ADC's, not the group's: a running CH32RVAdcStream may have one. */
    if ((mine & CH32RV_ADC_CTLR2_REGUCON) &&
        (mine & CH32RV_ADC_CTLR2_CONTS_MASK) != CH32RV_ADC_CTLR2_CONTS(front._adc)) {
        log_e("CH32RVAdcInjected: this ADC's stream follows another ADC");
        return false;
    }
    members[_adc] = this;
    _front = &front;
    _delay = delay;
    _turn = turn;
    CONCFG(front._adc) = (CONCFG(front._adc) & ~DELAY_MASK) | (uint32_t)delay << DELAY_SHIFT;
    CTLR2(_adc) = (mine & ~CH32RV_ADC_CTLR2_CONTS_MASK) | CH32RV_ADC_CTLR2_INJECON |
                  CH32RV_ADC_CTLR2_CONTS(front._adc);
    return true;
}

bool CH32RVAdcInjected::follow(CH32RVAdcInjected &front, uint8_t delay)
{
    bool ok = _begun && front._begun && front._adc != _adc && !_dual && !front._dual && !_auto && !front._auto &&
              !_front && !front._turn && front.joined() <= 1u && joined() <= 1u && delay <= 63u && !_rate && !front._rate;
    for (const CH32RVAdcInjected *g = &front; g; g = g->_front) {
        ok = ok && g != this;
    }
    for (const CH32RVAdcInjected *g : members) {
        ok = ok && !(g && g->_front == &front && g->_delay != delay);
    }
    if (!ok) {
        log_e("CH32RVAdcInjected: follow() needs two groups of different ADCs, begun, with no timer running and not "
              "taking turns, and one delay up to 63 ADC clocks for all that follow one group");
        return false;
    }
    return join(front, delay, 0);
}

bool CH32RVAdcInjected::alternate(CH32RVAdcInjected &front)
{
    const uint8_t starts = front.joined();   /* 0: this is the first to join; 1: groups that follow() */
    if (!_begun || !front._begun || front._adc == _adc || _dual || front._dual || _auto || front._auto || _front ||
        front._front || joined() || starts == 1u || _rate || front._rate) {
        log_e("CH32RVAdcInjected: alternate(front) needs two groups of different ADCs, begun, with no timer running "
              "and no follow() between them");
        return false;
    }
    const uint8_t turn = starts ? starts : 1u;
    if (!join(front, 0, turn)) {
        return false;
    }
    CONCFG(front._adc) = (CONCFG(front._adc) & ~TURNS_MASK) | (uint32_t)turn << TURNS_SHIFT;
    for (const CH32RVAdcInjected *g : members) {
        if (g && g->_front == &front) {
            CONCFG(g->_adc) = (CONCFG(g->_adc) & ~TURNS_MASK) | (uint32_t)turn << TURNS_SHIFT |
                              (uint32_t)g->_turn << TURN_SHIFT;
        }
    }
    return true;
}

/* The starts that give every group on this one's starts a round: 0 when
 * there is none, 1 with followers, the number of groups with turns. */
uint8_t CH32RVAdcInjected::joined()
{
    uint8_t n = 0;
    for (const CH32RVAdcInjected *g : members) {
        if (g && g->_front == this) {
            n = (uint8_t)(g->_turn ? (n ? n + 1u : 2u) : 1u);
        }
    }
    return n;
}

/* convert()'s starts, each waited for: a round of every group with
 * followers, of the group whose turn it is with turns. */
bool CH32RVAdcInjected::convertJoined(uint8_t starts)
{
    uint8_t groups = 1;
    const auto total = [this, &groups]() {
        uint32_t rounds = _rounds;
        groups = 1;
        for (const CH32RVAdcInjected *g : members) {
            const CH32RVAdcInjected *first = g;
            while (first && first->_front) {
                first = first->_front;
            }
            if (g && first == this) {
                rounds += g->_rounds;
                groups++;
            }
        }
        return rounds;
    };
    for (uint8_t start = 0; start < starts; start++) {
        const uint32_t before = total();
        const uint32_t want = starts > 1u ? 1u : groups;
        /* Cleared first: the bit stays set over a start that is not this ADC's turn. */
        CTLR2(_adc) &= ~CTLR2_JSWSTART;
        CTLR2(_adc) |= CTLR2_JSWSTART;
        const uint32_t t0 = micros();
        while (total() - before < want) {
            if (micros() - t0 > 10000u) {
                return false;
            }
        }
    }
    return true;
}

/* end(): this group off its front, and those on this one's starts back on
 * their own. Of a set that takes turns, all: the rest would count one too many. */
void CH32RVAdcInjected::joinEnd()
{
    CH32RVAdcInjected *const front = _turn ? _front : this;
    for (CH32RVAdcInjected *&g : members) {
        if (g && (g == this || g->_front == front)) {
            CTLR2(g->_adc) &= ~CH32RV_ADC_CTLR2_INJECON;
            CONCFG(g->_adc) &= ~TURNS_MASK;
            g->_front = nullptr;
            g->_turn = 0;
            g = nullptr;
        }
    }
    CONCFG(front->_adc) &= ~TURNS_MASK;
}

#else

bool CH32RVAdcInjected::follow(CH32RVAdcInjected &front, uint8_t delay)
{
    (void)front;
    (void)delay;
    log_e("CH32RVAdcInjected: follow() needs the four ADCs of X305 / X315");
    return false;
}

bool CH32RVAdcInjected::alternate(CH32RVAdcInjected &front)
{
    (void)front;
    log_e("CH32RVAdcInjected: alternate(front) needs the four ADCs of X305 / X315");
    return false;
}

#endif
