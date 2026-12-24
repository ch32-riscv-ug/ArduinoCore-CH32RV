# ADR-0017: Option byte menus

[日本語](0017-option-byte-menus.ja.md)

- Status: Accepted

## Decision

Of the option bytes' USER fields, those that decide how the sketch behaves become board menus.

1. **The first entry is "as the chip is set" (`keep`) and builds nothing in.** It costs nothing. Choosing a value entry (factory values included) makes the core compare USER at boot and, when it differs, rewrite it once and reset (`ch32rv_option_user.c`). A chip changed by another sketch or by ch32rv comes back once a sketch built with that entry runs. Flash / RAM Split has no `keep`, because the linker layout differs per value: every entry is matched at boot.
2. **Protection is not a menu.** RDPR (read protection) and WRPR (write protection) either erase the flash when lifted or put the chip out of the writing tool's reach. ch32rv's `target option` handles them.
3. **DATA0 / DATA1 are not menus.** They are users' data, not values decided per version or board.
4. **The boot path (the conditions for entering a bootloader) is not a menu.** ch32rv's writing and ISP handle it.
5. **A field whose factory value a core feature relies on is not a menu.** Changing it would break the core API's promise.
6. **The kind of chip is not checked at boot.** The writing tool refuses an image built for another chip before it writes. Comparing the chip's identifier at boot would cost every correct user on every start, cannot tell some pairs apart (V003 and V006), and would only cover mistakes that bypass the tool.

## Field by field (ch32-device-data's option_byte_fields.csv, 12 families)

| USER field | Families | Handling | Reason |
|---|---|---|---|
| RST_MODE, CFGRSTEN | V00x, M030, X035 (X033), X315 (X305) | **Menu (Reset Pin)** | Rule 1 |
| RAM_CODE_MOD | V20x, V30x, V407 | **Menu (Flash / RAM Split)** on V303, V305, V307, V317 and V407 / V467. V20x (V208) is a candidate, with no chip on the bench | Rule 1. The linker layout changes with it |
| IWDGSW, IWDG_SW | The 11 families other than M030 | **Menu (Watchdog Auto Start, `wdtautostart`)**. H41x rewrites from RAM on the LOADCODE path, with a fence after each write for the V5F | Rule 1. A WDT running from power-on is a guard against runaway in products |
| RST_PIN_SEL | M030 | **Menu candidate** (which pin is the reset) | Rule 1 |
| OV_CFG | M030 | **To be decided after study** | Over-voltage handling. The RM's description has not been checked |
| PORCTR | V103 | **To be decided after study** | The power-on reset time |
| STANDYRST, STOPRST | 10 families | **Not handled** | Rule 5. `CH32RV.deepSleep()` and `lightSleep()` rely on the factory value, which does not reset on entering sleep |
| CFGCANM | L103, V205 | **Not implemented** | The CAN library is not implemented ([unimplemented features](../reference/unimplemented.md)). It becomes that library's setting when it exists |
| START_MODE, START_MD | V003, V006, X315 | **Not a menu**. The examples that install a software-USB bootloader (`<board>Bootloader`, SoftUsbBootloader) set it to `boot` after checking the BOOT area (`ch32rv_option_user_set()`) | Rule 4. With `user`, the bootloader runs only at the application's request, and a sketch that does not run USB could not be recovered without a probe |
| USARTDLEN, USBFSDLEN, USBHSDLEN | H417, X315 | **Not handled (ch32rv)** | Rule 4 |
| RDPR, WRPR | All families | **Not handled (ch32rv)** | Rule 2 |
| Data0 / Data1 | All families | **Not handled** | Rule 3 |

## Reasons

- With `keep` first, users who never touch the menus pay nothing and the chip stays as it is. Only users who choose a value pay for the comparison at boot and one rewrite (276 B for Reset Pin on V003, 336 B with Watchdog as well). The factory value is a value entry too, so a changed chip can be put back from the menu. Comparing every field always (336 B even by default) was not taken: KeyboardMouse would overflow on the 16K V006.
- Test builds set Reset Pin (`resetpin`) to `reset` and Watchdog Auto Start (`wdtautostart`) to `off` explicitly (BENCH_MENUS in tests/harness/place.py). Settings left on the chip by an earlier test or tool are matched at boot.
- The menus are generated, so adding an entry costs little. Taking entries away later is easy too, so the choice is offered first.

## Implementation

- Comparing and rewriting at boot: `cores/arduino/ch32rv_option_user.c` (called from crt0).
- Menu generation: `tools/generate/generate.py` (`RSTPIN`, `RAMSPLIT_MENU`).
