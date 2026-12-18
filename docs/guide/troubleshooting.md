# Troubleshooting

[日本語](troubleshooting.ja.md)

Common causes when an upload or a connection stops, and how to get past them. Each item links to the full explanation.

## The upload stops with `error[target-protected]` (exit 21)

The chip is read-protected. Some boards ship protected (PPVision CH32X035).

- Set Tools > Remove Read Protection Before Sketch Upload to Enabled (`remove`) and upload again.
- Removing the protection erases all of the code flash (a `CH32RV_FLASH_STORE` too).
- On an unprotected chip it does nothing, so leaving it Enabled does no harm.

See "Remove the read protection before writing?" in [upload routes](upload-routes.md).

## Uploading over USB: entered with the BOOT (DOWNLOAD) key, but the upload fails

- **While in BOOT, the sketch's `ch32rv-app://` port is gone.** The sketch stopped and the bootloader took over, so choose the
  bootloader's port (`ch32rv-isp://`, or UIAPduino's `ch32rv-hid://`), or `ch32rv-bootloader://WAIT_FOR_BOOT`, which is
  always in the list.
- **The factory USB ISP goes back to the application after about 10 seconds.** Entered first with BOOT, it may leave again
  while the sketch builds. Choosing `WAIT_FOR_BOOT`, pressing Upload, and entering with BOOT once ch32rv waits is the sure
  way (it waits 60 seconds or more).
- **From the second upload on, BOOT is not needed.** If the sketch you wrote runs USB (`SerialUSB` and the like), choose its
  `ch32rv-app://` port or its serial port (the upload enters the bootloader by DFU_DETACH or a 1200 bps touch, then writes).

See [upload routes](upload-routes.md) and [USB (device, host, PD)](usb.md).

## On Linux, a WCH-Link or OEP probe is not listed or cannot be opened

The udev rules are not installed. Install them once ([README](../../README.md#installation)).

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<version>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

## After the debug pads were released, the probe cannot connect

A sketch that calls `CH32RV.releaseDebugPins()` uses the debug pads (X035's PC18 / PC19, V003's PD1 and so on) as ordinary
pads until the next reset, so a WCH-Link or OEP probe cannot connect.

- A chip that can be written over USB (X035 and others): write through the `ch32rv-app://` port or the serial port. Unless
  the sketch that releases the pads runs a USB device, the next upload can only go through the board's BOOT / DOWNLOAD key.
- A chip without a USB upload (V00x and others): power it off and on, and write while it waits at start. Building risky
  images with `-DCH32RV_BOOT_HOLD_MS=1000` lets the probe catch the chip right after reset.
- If it still cannot be caught, use `ch32rv recover`. Without arguments it diagnoses what is happening and suggests a way;
  `--method auto` runs it (`power-off`, which erases with the WCH-LinkE's power cut, or `nrst` with an OEP probe wired to
  NRST). The code flash is erased.

See "The debug pads" in [the CH32RV README](../../libraries/CH32RV/README.md).

## UIAPduino Pro Micro CH32V003

- **Press RESET to upload.** The factory HID bootloader stays only after a reset by the RESET pad (not after a software reset
  from the application or a watchdog reset). Choose `WAIT_FOR_BOOT`, press Upload, and press RESET once it waits
  ([UIAPduino Pro Micro CH32V003 V1.4 HID upload](uiapduino-hid-upload.md)).
- **To upload without RESET**, replace it with the bootloader that also stays when the application asks (softreboot). Enter it
  with CMD `B` from a sketch running SerialSoftUSB, or with DFU_DETACH from a sketch declaring the DFU runtime, and write
  ([bootloaders/uiapduino](../../bootloaders/uiapduino/README.md)).
- **Once entered by RESET, every reset goes back to the bootloader.** The RESET flag (RCC_RSTSCKR.PINRSTF) stays set; the
  factory bootloader does the same. Powering off and on clears it.
- **Written through the SWIO probe, a long write can fail midway.** While the board's USB D- is low (the variant holds PD4
  low, or the PC keeps resetting a stopped SerialSoftUSB sketch), writes longer than about 1 second can break. Unplug USB
  from the PC, or first write a short image that stops, then write.
