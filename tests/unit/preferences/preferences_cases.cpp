/* libraries/Preferences against a model, on a flash in memory (tests/unit/test_preferences.py): the real
 * ch32rv_flash.h with the unit and page sizes of the series the build names, its functions below. Linked without PIE:
 * a store's address has to fit 32 bits below CH32RV_FLASH_CODE_START, as on the chip.
 *
 *   preferences_cases random <units> <operations> <seed>   puts, removes and clears over two namespaces, the power cut
 *                                                          at any step of any of them, a boot now and then: what is
 *                                                          read back is the values after the operation, or - cut -
 *                                                          before it
 *   preferences_cases resize <units> <rounds> <seed>       the area made larger keeps the values; made smaller again it
 *                                                          starts empty, or with values it held at that size before
 *   preferences_cases api                                  every call, and what each refuses */
#include <map>
#include <random>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "../../../libraries/Preferences/src/Preferences.cpp"

extern "C" void set_area(void *unit, uint32_t units);

#define MOST 48u
alignas(UNIT) static uint8_t flash[MOST * UNIT];
static uint32_t erases[MOST];
static long cut = -1; /* the operations before the power goes */
static bool is_protected;
static std::mt19937 rng;
struct Cut {};

static uint8_t *at_address(uint32_t a, uint32_t align, uint32_t n)
{
    uint8_t *p = (uint8_t *)(uintptr_t)(a - CH32RV_FLASH_CODE_START);
    if (a % align || p < (uint8_t *)ch32rv_preferences_area.unit || p + n > flash + sizeof flash) {
        printf("outside the area: %x\n", (unsigned)a);
        exit(1);
    }
    return p;
}

/* An erase or a page program that was cut: nothing yet, some of it, or anything. */
static void power(uint8_t *p, uint32_t n)
{
    if (cut < 0 || cut-- > 0) return;
    const int kind = rng() % 5;
    for (uint32_t i = 0; i < n; i++) {
        if (kind == 1) p[i] = 0;
        if (kind == 2 || (kind == 3 && rng() % 2) || (kind == 4 && i > n / 2)) p[i] = rng();
    }
    throw Cut();
}

bool ch32rv_flash_erase_unit(uint32_t a)
{
    uint8_t *p = at_address(a, UNIT, UNIT);
    if (is_protected) return false;
    power(p, UNIT);
    erases[(p - flash) / UNIT]++;
    for (uint32_t i = 0; i < UNIT / 4u; i++) ((uint32_t *)p)[i] = CH32RV_FLASH_ERASED_WORD;
    return true;
}

bool ch32rv_flash_program_page(uint32_t a, const uint32_t *data)
{
    uint8_t *p = at_address(a, PAGE, PAGE);
    if (is_protected) return false;
    for (uint32_t i = 0; i < PAGE / 4u; i++) {
        if (((uint32_t *)p)[i] != CH32RV_FLASH_ERASED_WORD) {
            printf("a page programmed without an erase\n");
            exit(1);
        }
    }
    power(p, PAGE);
    memcpy(p, data, PAGE);
    return true;
}

/* The end stays where it is, as in the linker script. */
static void area_of(uint32_t units)
{
    set_area(flash + sizeof flash - units * UNIT, units);
}

/* Another sketch's. */
static void fill()
{
    for (uint32_t i = 0; i < sizeof flash / 4u; i++) ((uint32_t *)(void *)flash)[i] = rng();
}

static void boot()
{
    newest = nullptr;
    gen = 0;
    mounted = false;
}

typedef std::map<std::string, std::vector<uint8_t>> Values; /* "name/key" */
static const char *const names[2] = {"net", "app"};

static bool holds(const Values &want)
{
    unsigned have = 0;
    for (const char *name : names) {
        Preferences p;
        if (!p.begin(name)) return false;
        for (int k = 0; k < 12; k++) have += p.isKey(("k" + std::to_string(k)).c_str());
        for (auto &e : want) {
            if (e.first.substr(0, 4) != std::string(name) + "/") continue;
            std::vector<uint8_t> b(e.second.size());
            if (p.getBytes(e.first.c_str() + 4, b.data(), b.size()) != b.size() || b != e.second) return false;
        }
    }
    return have == want.size();
}

struct Tally {
    long cuts, kept, refused;
};

/* One random operation on `now`; false: values lost. */
static bool operation(Values &now, bool may_cut, Tally &t)
{
    const std::string name = names[rng() % 2], key = "k" + std::to_string(rng() % 12), id = name + "/" + key;
    const int what = rng() % 20;
    Values next = now;
    std::vector<uint8_t> value(1 + rng() % (rng() % 10 ? 24 : UNIT / 2));
    for (auto &b : value) b = rng();
    if (what == 0) {
        for (auto it = next.begin(); it != next.end();) it = it->first.substr(0, 4) == name + "/" ? next.erase(it) : ++it;
    } else if (what < 5) {
        next.erase(id);
    } else {
        next[id] = value;
    }
    cut = may_cut && rng() % 3 == 0 ? (long)(rng() % 8) : -1;
    bool was_cut = false;
    try {
        Preferences p;
        if (!p.begin(name.c_str())) return false;
        const bool ok = what == 0  ? p.clear()
                        : what < 5 ? p.remove(key.c_str()) == (now.count(id) != 0)
                                   : p.putBytes(key.c_str(), value.data(), value.size()) == value.size();
        if (!ok) {
            t.refused++;
            next = now;
        }
    } catch (Cut &) {
        t.cuts++;
        was_cut = true;
    }
    cut = -1;
    if (was_cut || rng() % 4 == 0) boot();
    if (holds(next)) {
        now = next;
        return true;
    }
    if (!was_cut || !holds(now)) return false;
    t.kept++;
    return true;
}

static int random_operations(uint32_t units, long operations)
{
    area_of(units);
    fill();
    Values now;
    Tally t = {};
    for (long i = 0; i < operations; i++) {
        if (!operation(now, true, t)) {
            printf("operation %ld: values lost\n", i);
            return 1;
        }
    }
    uint32_t least = ~0u, most = 0;
    for (uint32_t u = MOST - units; u < MOST; u++) {
        least = erases[u] < least ? erases[u] : least;
        most = erases[u] > most ? erases[u] : most;
    }
    printf("operations %ld cuts %ld kept %ld refused %ld erases %u %u\n", operations, t.cuts, t.kept, t.refused, least,
           most);
    return 0;
}

static int resize(uint32_t units, int rounds)
{
    int larger = 0, emptied = 0;
    long refused = 0;
    for (int round = 0; round < rounds; round++) {
        fill();
        area_of(units);
        boot();
        Values now;
        std::vector<Values> then;
        Tally t = {};
        for (int i = rng() % 60 + 1; i; i--) {
            if (!operation(now, false, t)) return printf("round %d: values lost\n", round), 1;
            then.push_back(now);
        }
        /* Twice and more: every operation works on; less: at worst refused, with the values kept. */
        const uint32_t to = rng() % 2 ? units * (2 + rng() % 2) : units + 2;
        area_of(to);
        boot();
        if (!holds(now)) return printf("round %d: %u to %u units: values lost\n", round, units, to), 1;
        larger++;
        const long before = t.refused;
        for (int i = 0; i < 40; i++) {
            if (!operation(now, true, t)) return printf("round %d: %u to %u units: values lost later\n", round, units, to), 1;
        }
        if (to < 2 * units) continue;
        refused += t.refused - before;
        area_of(units);
        boot();
        now.clear();
        if (holds(now)) emptied++;
        else while (!then.empty() && !holds(now)) now = then.back(), then.pop_back();
        if (!holds(now)) return printf("round %d: %u to %u units: other values\n", round, to, units), 1;
        for (int i = 0; i < 20; i++) {
            if (!operation(now, true, t)) return printf("round %d: %u to %u units: values lost later\n", round, to, units), 1;
        }
    }
    printf("larger %d refused %ld emptied %d\n", larger, refused, emptied);
    return 0;
}

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)

static void boot(Preferences &p, const char *name)
{
    p.end();
    boot();
    p.begin(name);
}

static int api()
{
    int bad = 0;
    area_of(8);
    memset(flash, 0xFF, sizeof flash);
    Preferences p;
    /* Not begun, bad names, read only with nothing there. */
    CHECK(!p.putUInt("n", 1) && p.getUInt("n", 7) == 7 && !p.isKey("n") && !p.clear() && !p.remove("n"));
    CHECK(p.freeEntries() == 0);
    CHECK(!p.begin(nullptr) && !p.begin("") && !p.begin("sixteen-letters."));
    CHECK(!p.begin("types", true));
    CHECK(p.begin("fifteen-letters") && !p.begin("types") && p.putUInt("fifteen-letters", 1) == 4);
    CHECK(p.getUInt("fifteen-letters") == 1);
    CHECK(!p.putUInt("sixteen-letters.", 1) && !p.putUInt("", 1) && !p.putUInt(nullptr, 1));
    CHECK(!p.isKey("sixteen-letters.") && !p.isKey("") && p.isKey("fifteen-letters"));
    CHECK(p.clear() && !p.isKey("fifteen-letters"));
    p.end();

    CHECK(p.begin("types"));
    CHECK(p.putChar("c", -5) == 1 && p.getChar("c") == -5 && p.getType("c") == PT_I8);
    CHECK(p.putUChar("uc", 250) == 1 && p.getUChar("uc") == 250 && p.getType("uc") == PT_U8);
    CHECK(p.putShort("s", -30000) == 2 && p.getShort("s") == -30000 && p.getType("s") == PT_I16);
    CHECK(p.putUShort("us", 65000) == 2 && p.getUShort("us") == 65000 && p.getType("us") == PT_U16);
    CHECK(p.putInt("i", -7) == 4 && p.getInt("i") == -7 && p.getLong("i") == -7 && p.getType("i") == PT_I32);
    CHECK(p.putUInt("u", 0xFFFFFFFFu) == 4 && p.getUInt("u") == 0xFFFFFFFFu && p.getULong("u") == 0xFFFFFFFFu);
    CHECK(p.putLong64("l", -1234567890123LL) == 8 && p.getLong64("l") == -1234567890123LL);
    CHECK(p.putULong64("ul", ~0ull) == 8 && p.getULong64("ul") == ~0ull && p.getType("ul") == PT_U64);
    CHECK(p.putFloat("f", 1.5f) == 4 && p.getFloat("f") == 1.5f && isnan(p.getFloat("none")));
    CHECK(p.putDouble("d", -0.1) == 8 && p.getDouble("d") == -0.1 && isnan(p.getDouble("none")));
    CHECK(p.putBool("b", true) == 1 && p.getBool("b") && !p.getBool("none") && p.getBool("none", true));
    /* Another type's function, and none. */
    CHECK(p.getInt("us", 7) == 7 && p.getUInt("i", 7) == 7 && p.getType("none") == PT_INVALID);

    char text[8];
    CHECK(p.putString("t", "hello") == 5 && p.getString("t") == "hello" && p.getType("t") == PT_STR);
    CHECK(p.getString("t", text, sizeof text) == 6 && !strcmp(text, "hello") && p.getString("t", text, 5) == 0);
    CHECK(p.putString("t", String("bye")) == 3 && p.getString("t") == "bye");
    CHECK(p.putString("e", "") == 0 && p.isKey("e") && p.getString("e", "other") == "");
    CHECK(p.getString("none") == "" && p.getString("none", "other") == "other" && !p.putString("t", (const char *)nullptr));

    uint8_t bytes[5];
    CHECK(p.putBytes("y", "\0\1\2\3\4", 5) == 5 && p.getBytesLength("y") == 5 && p.getBytes("y", bytes, 5) == 5);
    CHECK(!memcmp(bytes, "\0\1\2\3\4", 5) && p.getBytes("y", bytes, 4) == 0 && p.getBytesLength("t") == 0);
    CHECK(!p.putBytes("y", bytes, 0) && !p.putBytes("y", nullptr, 5) && p.isKey("y"));

    /* The same key in another namespace is another value; clear() takes one namespace. */
    Preferences q;
    CHECK(q.begin("other") && q.putInt("i", 1) == 4 && p.getInt("i") == -7);
    CHECK(q.clear() && !q.isKey("i") && p.getInt("i") == -7 && q.clear());
    CHECK(p.remove("i") && !p.isKey("i") && !p.remove("i"));

    /* Unchanged: no erase. */
    memset(erases, 0, sizeof erases);
    CHECK(p.putString("t", "bye") == 3 && p.putUShort("us", 65000) == 2 && p.putString("e", "") == 0);
    for (uint32_t e : erases) CHECK(e == 0);

    /* Another type over it. */
    CHECK(p.putUInt("us", 65000) == 4 && p.getUInt("us") == 65000 && p.getUShort("us", 7) == 7);
    p.end();

    /* Read only. */
    CHECK(p.begin("types", true) && !p.putUInt("u", 1) && !p.putUShort("u", 1) && !p.remove("u") && !p.clear());
    CHECK(!p.putUInt("u", 0xFFFFFFFFu) && p.getUInt("u") == 0xFFFFFFFFu);
    p.end();

    /* Full: half the area, and what was there stays. */
    CHECK(p.begin("types") && p.clear());
    static uint8_t much[4 * UNIT];
    memset(much, 0x5A, sizeof much);
    const uint32_t most = 4 * UNIT - EXTRA - 4 - 5 - 1;
    CHECK(p.putBytes("y", much, most) == most && p.freeEntries() == 0 && !p.putUInt("n", 1) && !p.isKey("n"));
    CHECK(!p.putBytes("y", much, most + 1) && p.getBytesLength("y") == most);
    boot(p, "types");
    CHECK(p.getBytesLength("y") == most && p.putBytes("y", much, 3) == 3 && p.freeEntries() == (4 * UNIT - EXTRA - 13) / 32);

    /* A flash that refuses the write: 0, the values stay, also in units that hold older whole sets. */
    for (int i = 0; i < 20; i++) CHECK(p.putInt("i", i) == 4);
    is_protected = true;
    for (int i = 0; i < 20; i++) CHECK(p.putInt("i", 100 + i) == 0 && p.getInt("i") == 19);
    is_protected = false;
    boot(p, "types");
    CHECK(p.getInt("i") == 19 && p.putInt("i", 20) == 4 && p.getInt("i") == 20);

    /* The generation over its end. */
    ((Head *)newest)->gen = 0xFFFFFFFEu;
    *(uint32_t *)(newest + sizeof(Head) + headOf(newest)->len) = crcAdd(0xFFFFFFFFu, newest, sizeof(Head) + headOf(newest)->len);
    memset(flash, 0xFF, newest - flash);
    uint8_t *const rest = (uint8_t *)newest + unitsFor(headOf(newest)->len);
    memset(rest, 0xFF, flash + sizeof flash - rest);
    for (int i = 0; i < 5; i++) {
        boot(p, "types");
        CHECK(p.getInt("i") == 20 + i && p.putInt("i", 21 + i) == 4 && p.getInt("i") == 21 + i);
    }
    printf("bad %d\n", bad);
    return bad != 0;
}

int main(int argc, char **argv)
{
    const std::string what = argv[1];
    if (what == "api") return api();
    rng.seed(atoi(argv[argc - 1]));
    return what == "random" ? random_operations(atoi(argv[2]), atol(argv[3])) : resize(atoi(argv[2]), atoi(argv[3]));
}
