# UIAPduino bootloader with a software-reset entry (experimental)

[日本語](README.ja.md)

`uiapduino-softreboot.bin` replaces the HID bootloader in the BOOT area (0x1FFFF000, 1920 bytes) of the UIAPduino
Pro Micro CH32V003 V1.4. It speaks the factory bootloader's protocol (1209:b803, HID report 0xaa, the same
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

In the IDE: Tools > Programmer > WCH-Link, then Tools > Burn Bootloader (`arduino-cli burn-bootloader -P wch-link`,
with `--upload-property upload.probe_args="--probe <address>"` for another probe; checked with an OEP probe). To go back, write the kept factory image
the same way.

## How it was built

From [rv003usb](https://github.com/cnlohr/rv003usb) 7f78d7b5 (ch32fun a8242046), its `bootloader/`, with
`src/rv003usb-uiapduino.patch` (GCC 14.3, xPack riscv-none-elf, 1904 of 1916 bytes):

- the entry check above in `main()`; the startup clears RAM only below 0x20000780 (`rv003usb_uiap.S`, a copy of
  `rv003usb/rv003usb.S`, sets the stack there);
- D+ PD3, D- PD4 with the fixed pull-up (no USB_PIN_DPU); PID b803; HID report 0xaa only; no manufacturer or serial
  string (their bytes went to staying once the host talks, `BOOTLOADER_TIMEOUT_USB 0`).

Checked on the bench's UIAPduino (2026-12-02): an upload after `B` 11 times out of 11 (the bootloader came up in
0.3-0.6 s), the RESET-pin entry (the hid case), plain resets go to the application, and writing it and the factory
image back with ch32rv. rv003usb is MIT licensed: `LICENSE.rv003usb`.
