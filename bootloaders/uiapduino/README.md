# UIAPduino bootloaders

[日本語](README.ja.md)

Images for the BOOT area (0x1FFFF000, 1920 bytes) of the UIAPduino Pro Micro CH32V003 V1.4. All three come from UIAP's
[fork of rv003usb](https://github.com/YuukiUmeta-UIAP/rv003usb) (7ae2940, the factory V1.41's source) and speak the same
protocol (1209:b803, HID report 0xaa); they differ only in when they stay. How they compare, which to use and how to
put one in: [USB bootloaders](../README.md).

| Image | The example SoftUsbBootloader's `IMAGE` | Where it comes from |
|---|---|---|
| `uiapduino-softreboot.bin` | `image_uiapduino_softreboot` | built by this core from the V1.41 source with an entry on the application's request added (below); what the UIAPduinoProMicroBootloader example writes by default |
| `uiapduino-factory-v1.41.bin` | `image_uiapduino_factory` | UIAP's published factory image (https://www.uiap.jp/doc/bootloader-commit-7ae2940676df0e1dcdad906ea7b1c9fff6c0b971.bin, MD5 d1ca5bc3d0b303330d5fe35172694534, sha256 968da9139808dd1916cf2e8e39a1a3aa2faad7b7cdd345b906ed3042bac99f8f) |
| `uiapduino-uiap-anyreset-v1.41.bin` | `image_uiapduino_anyreset` | UIAP's published modified image (https://www.uiap.jp/doc/bootloader-md5sum-2a028642169a94897eb96066520e1411.bin, MD5 2a028642169a94897eb96066520e1411, sha256 fb4bdfb65c5383c0e8532e64cda6bc361d1d59d003eb91c8c6ea648bf5b9252b); it differs from the factory one only in having no startup check of RCC_RSTSCKR.PINRSTF |

## softreboot

It speaks with the factory one's protocol, descriptors and strings, and stays:

- after a RESET-pin reset (RCC_RSTSCKR.PINRSTF), as the factory one;
- when the application asks: the application leaves 0xB007B007 at 0x20000780 and resets into the BOOT area
  (FLASH_STATR.BOOT_MODE). CH32RVSoftUsbDevice does this on SerialSoftUSB's CMD `B` or a DFU_DETACH to its DFU runtime.

Anything else (power-on, the probe's reset, a watchdog) starts the sketch at once. Once it stays, it goes on to the
sketch when the upload ends if a host talks to it, or after about 0.5 s with no host.

### Building

Apply `src/uiapduino-softreboot.patch` to UIAP's 7ae2940 `bootloader/` (GCC 13.2, xPack riscv-none-elf; 1916 / 1916 B,
MD5 ed13b1cd063b8820160cf2b136e66873). UIAP's assembly, descriptors and PID stay; the patch only:

- adds the application's request (0xB007B007 at 0x20000780) to `main()`'s check for staying;
- keeps the RAM cleared at start and the stack below 0x20000780 (`rv003usb_uiap.S` is a copy of UIAP's
  `rv003usb/rv003usb.S`).

## From the command line

Wire a debug probe (WCH-LinkE, an OEP probe) to SWIO (PD1):

```sh
ch32rv read --range 0x1FFFF000+1920 -o boot-orig.bin      # keep the one in place first
ch32rv flash uiapduino-softreboot.bin --format bin --at 0x1FFFF000
```

## License

rv003usb and UIAP's fork are MIT (`LICENSE.rv003usb`, all three images).
