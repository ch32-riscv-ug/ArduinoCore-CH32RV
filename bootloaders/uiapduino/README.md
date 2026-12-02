# UIAPduino bootloaders

[日本語](README.ja.md)

Four images for the BOOT area (0x1FFFF000, 1920 bytes) of the UIAPduino Pro Micro CH32V003 V1.4. Swap them from the board
alone, without a debug probe, with the [UIAPduinoBootloader](../../libraries/CH32RV/examples/08.Boards/UIAPduinoBootloader/README.md)
example, or with a probe through `ch32rv flash` ("Writing it" below). The IDE's Tools > Burn Bootloader writes this
core's (softreboot). All four speak the same
writing protocol (HID report 0xaa; the VID:PID is 1209:b003 for rv003usb's own, 1209:b803 for the others), so
sketches upload the same with any of them (ch32rv finds both IDs, and by the descriptor); they differ in when they stay.

| Image | The example's `IMAGE` | Stays |
|---|---|---|
| `uiapduino-softreboot.bin` | `image_softreboot` | after a RESET-pin reset and when the application asks (below); otherwise the application at once |
| `uiapduino-factory-v1.41.bin` | `image_factory` | after a RESET-pin reset only (the factory one) |
| `uiapduino-uiap-anyreset-v1.41.bin` | `image_anyreset` | a while after any reset (power-on too: without a host, the application after the wait) |
| `rv003usb-7f78d7b5.bin` | `image_rv003usb` | about 5 s after any reset (power-on too); once a host starts writing, until it is done |

- **Factory V1.41**: UIAP's published image (https://www.uiap.jp/doc/bootloader-commit-7ae2940676df0e1dcdad906ea7b1c9fff6c0b971.bin,
  MD5 d1ca5bc3d0b303330d5fe35172694534, sha256 968da9139808dd1916cf2e8e39a1a3aa2faad7b7cdd345b906ed3042bac99f8f), the same
  bytes as read from the bench's board. Source: [YuukiUmeta-UIAP/rv003usb](https://github.com/YuukiUmeta-UIAP/rv003usb) at
  7ae2940, `bootloader/`.
- **UIAP modified V1.41**: UIAP's published image (https://www.uiap.jp/doc/bootloader-md5sum-2a028642169a94897eb96066520e1411.bin,
  MD5 2a028642169a94897eb96066520e1411, sha256 fb4bdfb65c5383c0e8532e64cda6bc361d1d59d003eb91c8c6ea648bf5b9252b). Disassembled
  against the factory image, the one difference is that the startup check of RCC_RSTSCKR.PINRSTF is gone (it waits
  after any reset). Power cycled on the bench, the modified one stayed b803 for 45 s without starting the application (it
  stays while the host has it enumerated); the factory one and softreboot ran the application about 2 s after power-on
  (2026-12-02).
- **rv003usb as it is**: [cnlohr/rv003usb](https://github.com/cnlohr/rv003usb) 7f78d7b5 (ch32fun a8242046) `bootloader/`, built
  with its settings unchanged (GCC 14.3, xPack riscv-none-elf, `make bootloader.bin`; 1900 of 1920 B, MD5
  51880c68303404761377c8df4e86e561). D+ PD3, D- PD4, the D- pull-up driven from PD5; rv003usb's PID 1209:b003; reports
  0xa8, 0xaa and 0xab. It stays about 5 s after any reset (counted in loop turns); once a host starts writing (runs code
  in its scratchpad) the timeout stops and it stays until done. Checked on the bench's UIAPduino (2026-12-02): power
  cycled, b003 for about 5.6 s and then the application; SerialSoftUSB's CMD `B` brought b003 up in about 0.3 s and
  ch32rv 0.46.0's `boot hid flash` wrote 7 times of 7 (rewriting 14.6 KB took about 14 s, no timeout, verified). Every
  power-on starts the sketch about 5 s late.
- **Soft reset entry**: made here (below).


## The software-reset entry (experimental)

`uiapduino-softreboot.bin` replaces the factory HID bootloader. It speaks the factory bootloader's protocol (1209:b803, HID report 0xaa, the same
descriptors and product string), so uploads go as before (`ch32rv boot hid flash`, the IDE's ch32rv-hid port). It
stays in the bootloader:

- after a RESET-pin reset (RCC_RSTSCKR.PINRSTF), as the factory one: press RESET to upload;
- when the application asks for it: 0xB007B007 at 0x20000780, then a software reset into the BOOT area
  (FLASH_STATR.BOOT_MODE). SerialSoftUSB does this when the host sends its CMD frame `B`, so the IDE can upload to a
  running sketch without RESET (ch32rv sends it first, when it supports it).

Anything else (power-on, the probe's reset, a watchdog) starts the application at once. Once the host has talked to
it, it stays until the upload ends; with no host it leaves after about 5 s.

## Writing it

A debug probe on SWIO. The bundled ch32rv 0.46.0 wrote it through an OEP probe (and the factory image back, read back
equal, 2026-12-02); through a WCH-LinkE, a later ch32rv (BOOT-area writing, not yet released) is needed:

```sh
ch32rv read --range 0x1FFFF000+1920 -o factory-bootloader.bin      # keep the factory one first
ch32rv flash uiapduino-softreboot.bin --format bin --at 0x1FFFF000
```

The other images go the same way, `ch32rv flash <image> --format bin --at 0x1FFFF000` (back to the factory one with
`uiapduino-factory-v1.41.bin`, or the kept image). In the IDE, Tools > Programmer > WCH-Link, then Tools > Burn
Bootloader writes softreboot (`arduino-cli burn-bootloader -P wch-link`, with
`--upload-property upload.probe_args="--probe <address>"` for another probe; checked with an OEP probe).

## How it was built

From [rv003usb](https://github.com/cnlohr/rv003usb) 7f78d7b5 (ch32fun a8242046), its `bootloader/`, with
`src/rv003usb-uiapduino.patch` (GCC 14.3, xPack riscv-none-elf, 1904 of 1916 bytes):

- the entry check above in `main()`; the startup clears RAM only below 0x20000780 (`rv003usb_uiap.S`, a copy of
  `rv003usb/rv003usb.S`, sets the stack there);
- D+ PD3, D- PD4 with the fixed pull-up (no USB_PIN_DPU); PID b803; HID report 0xaa only; no manufacturer or serial
  string (their bytes went to staying once the host talks, `BOOTLOADER_TIMEOUT_USB 0`).

Checked on the bench's UIAPduino (2026-12-02): an upload after `B` 11 times out of 11 (the bootloader came up in
0.3-0.6 s), the RESET-pin entry (the hid case), plain resets go to the application, and writing it and the factory
image back with ch32rv. rv003usb and UIAP's fork are MIT licensed: `LICENSE.rv003usb` (all four images).
