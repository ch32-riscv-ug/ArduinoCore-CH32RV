# UIAPduino bootloaders

[日本語](README.ja.md)

Three images of the UIAPduino's own for the BOOT area (0x1FFFF000, 1920 bytes) of the UIAPduino Pro Micro CH32V003 V1.4. Swap them from the board
alone, without a debug probe, with the [SoftUsbBootloader](../../libraries/CH32RVSoftUsbDevice/examples/SoftUsbBootloader/README.md)
example, or with a probe through `ch32rv flash` ("Writing it" below). The IDE's Tools > Burn Bootloader writes this
core's (softreboot). All three speak the same
writing protocol (HID report 0xaa, 1209:b803), so sketches upload the same with any of them (ch32rv finds them by the
ID and the descriptor); they differ in when they stay. rv003usb's own image (1209:b003, about 5 s after any reset) is in
[bootloaders/rv003usb](../rv003usb/README.md); the example's `image_rv003usb` writes it to this board too.

| Image | The example's `IMAGE` | Stays |
|---|---|---|
| `uiapduino-softreboot.bin` | `image_uiapduino_softreboot` | after a RESET-pin reset and when the application asks (below); otherwise the application at once |
| `uiapduino-factory-v1.41.bin` | `image_factory` | after a RESET-pin reset only (the factory one) |
| `uiapduino-uiap-anyreset-v1.41.bin` | `image_anyreset` | a while after any reset (power-on too: without a host, the application after the wait) |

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
- **Soft reset entry**: made here (below).


## The software-reset entry (experimental)

`uiapduino-softreboot.bin` is UIAP's V1.41 source with an entry on the application's request added. It speaks the
factory bootloader's protocol (1209:b803, HID report 0xaa, the same descriptors and strings), so uploads go as before
(`ch32rv boot hid flash`, the IDE's ch32rv-hid port). It stays in the bootloader:

- after a RESET-pin reset (RCC_RSTSCKR.PINRSTF), as the factory one: press RESET to upload;
- when the application asks for it: 0xB007B007 at 0x20000780, then a software reset into the BOOT area
  (FLASH_STATR.BOOT_MODE). CH32RVSoftUsbDevice does this when the host sends DFU_DETACH to its DFU runtime interface
  (`CH32RV`), so the IDE uploads to a sketch running the software USB without RESET.

Anything else (power-on, the probe's reset, a watchdog) starts the application at once. Once the host has talked to
it, it stays until the upload ends; with no host it leaves after about 0.5 s.

## Writing it

A debug probe on SWIO (a WCH-LinkE, an OEP probe):

```sh
ch32rv read --range 0x1FFFF000+1920 -o factory-bootloader.bin      # keep the factory one first
ch32rv flash uiapduino-softreboot.bin --format bin --at 0x1FFFF000
```

The other images go the same way, `ch32rv flash <image> --format bin --at 0x1FFFF000` (back to the factory one with
`uiapduino-factory-v1.41.bin`, or the kept image). In the IDE, Tools > Programmer > WCH-Link, then Tools > Burn
Bootloader writes softreboot (`arduino-cli burn-bootloader -P wch-link`, with
`--upload-property upload.probe_args="--probe <address>"` for another probe).

## How it was built

From UIAP's [YuukiUmeta-UIAP/rv003usb](https://github.com/YuukiUmeta-UIAP/rv003usb) 7ae2940 (the factory V1.41's
source), its `bootloader/`, with `src/uiapduino-softreboot.patch` (GCC 13.2, xPack riscv-none-elf, 1916 of 1916 B, MD5
ed13b1cd063b8820160cf2b136e66873). The assembly, the descriptors and the PID are UIAP's; only these change:

- `main()`'s check for staying also takes the application's request (0xB007B007 at 0x20000780);
- the startup clears RAM and puts the stack below 0x20000780 (`rv003usb_uiap.S`, a copy of UIAP's
  `rv003usb/rv003usb.S`).

rv003usb and UIAP's fork are MIT licensed: `LICENSE.rv003usb` (all three images).
