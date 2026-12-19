# Writing to and recovering the CH32H417 evaluation board

[日本語](h417-bench.ja.md)

Steps and cautions for running experiments on the CH32H417 evaluation board with its USB3.0-A (SS) plugged into the PC,
gathered from what was found on hardware. The tools are in
[tools/diagnostics/h417-bench](../../tools/diagnostics/h417-bench/README.md).

## Bench setup

The lines of the resident bench's 6-2 (`oep://e8f60ae84dc2/h417qeu6-pico`).

| Line | Connected to | Notes |
|---|---|---|
| SWD (PB8 / PB9) and NRST | OEP probe (ESP32-P4X e8f60ae84dc2) | The probe's GPIO14 = SWIO (PB9), GPIO15 = PB8, GPIO13 = NRST |
| Console UART (USART1, PB14 TX / PB15 RX) | The same probe's fixture UART | `ch32rv monitor --source fixture-uart --probe oep://e8f60ae84dc2/h417qeu6-pico` (115200). The test sketch.yaml's `port_config` says the same |
| USBFS (PA11 / PA12) | The USB of the Pico (rp2040-h417) behind the same probe | Wired directly. The Pico's SWD is on the probe's GPIO17 / GPIO16 |
| USB3.0-A | The USB3 side of a hub on the PC | SS only. The USB 2.0 D+ / D− lines are cut |
| PB6 / PB7 (UART ISP), BOOT | Not connected | |

- On the evaluation board, the USB3.0-A's D+ / D− and the debug header (P3) are wired directly to the same PB8 / PB9.
  - With the USB 2.0 lines connected, the PC tries to enumerate on those lines (repeated low-speed error -71 in the
    kernel log), and SWD is disturbed meanwhile.
  - There is no setting to move the debug pins elsewhere.
  - On 6-2 the USB3.0-A's USB 2.0 lines are cut, so SWD writes with SS plugged in.
- The probe is on port 2 of hub 3-2.2. Ports 1 and 3 of the same hub are other benches (6-1, 6-3), and port 4 is this
  probe's own USB-Serial/JTAG. Before cutting power, look at what is on the ports with `uhubctl` so no other bench goes
  down, and tell the sessions sharing it first.
- The bench is shared with other sessions. Exclusion uses the probe's lease (pytest's `--device-lock`). `bench.lock` is
  used only by the OEP tools and is not taken.

## Ways to write

| Way | With SS plugged in | Conditions |
|---|---|---|
| DFU (FS or SS) | Works | The running application has a DFU runtime (present by default) and USB is alive. `dfu.py`, or `ch32rv boot dfu flash` |
| SWD (`ch32rv flash`) | Works on 6-2 | The USB 2.0 lines are cut, so the probe writes with SS plugged in. On a board with the USB 2.0 lines connected: with SS plugged in, flash writes and long reads fail midway with `reason 0x55` (also with `--speed low`). Short operations (halt, register or RAM reads/writes, `reset`) usually pass. Even with the USB 2.0 lines (PB8 / PB9) removed and only SS connected, ch32rv 0.29.1's `flash` failed all 3 times with `the loader did not read back as written after 3 tries` (`target info` passes). Enumeration disturbing PB8 / PB9 is thought not to be the only reason (not yet compared with SS unplugged under the same conditions) |
| Factory USB ISP | Does not work | Entered only when DP (PA12) is high at power-on. Not by software BOOT_MODE + reset. On 6-2, PA12 goes to the Pico's USB |
| Factory UART ISP | Does not work | PB6 (TX) / PB7 (RX). Entered at power-on (evaluation board manual §5). Not entered by a software reset ("Can UART ISP be entered" below). On 6-2, PB6 / PB7 are not connected |

**Running with SS plugged in assumes "the application is alive and a DFU entry remains".** Writing an image without an
entry (a sketch not using USB) or one that hangs right after start leaves it unrecoverable until SS is unplugged.

## Rules for experimental sketches

1. **Include `UsbFallback.h`.**
   - If SS is not configured within 5 s it moves to FS, and if FS fails too it goes back to SS.
   - Over UART and CDC it accepts `p` (report status), `f` (to FS) and `s` (to SS), each sent as a line with only that
     character.
   - Do not mark the state "set" with `millis() | 1` (it becomes a value 1 ms in the future, and the timeout fires at
     once).
2. **Do not write sketches without USB.** Test copies get `CH32RVUsbDevice` and CDC added and `begin()` called. The DFU
   runtime is present by default.
3. **Code for peripherals run for the first time is built not to hang.**
   - Every wait loop has a timeout.
   - DMA uses a mode whose write range is bounded. HSADC's DMA without ping-pong kept writing past DMA_LEN and destroyed
     other variables.
4. **Do not touch the resets and clocks of USBHS / USBSS / OTG**, especially while halted ("Things not to do" below).
5. **Mind the VIO18 pins (PB0-1, PB10-14, PC0-3, PC6-12, PD0-7, PD9-15, PE0-1, PE7-15, PF0-5, PF11-14).**
   - The evaluation board's VIO18 starts at 1.2 V, and inputs are rated up to VIO18 + 0.3 V.
   - For 3.3 V signals, set 3.3 V with the VIO18 Supply menu or `CH32RV.setVio18Millivolts(3300)`.
6. On QingKe V3F, `csrr mcycle` is an illegal instruction. Measure time with `micros()`.

## Recovery steps (lightest first)

Try these in order before asking anyone to touch the equipment.

1. **UART commands:** send `p` on the console to check it is alive, and switch FS / SS with `f` / `s`. On 6-2, type
   them in `ch32rv monitor --source fixture-uart --probe oep://e8f60ae84dc2/h417qeu6-pico`. Where the UART is a tty (a
   LinkE and the like), `python3 uart.py <tty> p` sends them too.
2. **Set the configuration to 0 from the host:** to move to FS while configured on SS, send `SET_CONFIGURATION(0)`
   (pyusb's `ctrl_transfer(0x00, 9, 0, 0)`). After 5 s, UsbFallback moves to FS.
3. **DFU:** `dfu.py <bin>`.
   - When the SS configuration descriptor is broken and the DFU interface is not visible, send DETACH with the number
     given (`dfu.py <bin> 3`).
   - But libusb refuses requests to interfaces not in the parsed configuration with `Entity not found`.
4. **NRST reset:** `ch32rv --probe oep://e8f60ae84dc2/h417qeu6-pico --chip CH32H417 --connect-under-reset reset`.
   - Usually passes even with SS plugged in.
   - It only holds NRST low for 20 ms and reconnects, touching neither flash nor option bytes.
5. **Patch a crashed application in RAM and restart it** (`ram_restart.sh <elf> <function name>`).
   1. Read pc with `dbg regs` and locate it with `llvm-addr2line -f -C -e <elf>`. If it sits in the default interrupt
      handler (the same infinite loop whatever the name), it is an exception or an unhandled interrupt.
   2. Read the cause and location with `dbg reg read csr:834` (mcause) and `csr:833` (mepc). Numbers are written in
      decimal (0x342 = 834).
   3. Rewrite the entry of the offending function to `c.li a0,0; c.jr ra`. Then set `x2` (sp) to `_eusrstack` and pc to
      `ch32rv_loadcode_ram`, and resume.
   4. It restarts from .bss initialisation, skipping the image copy, so the RAM patch survives.
   5. **Always halt in M mode** (inside the exception handler). Doing the same after halting inside `loop()` (U mode)
      makes `csrw 0xbc0` an illegal instruction.
   6. If it is only stuck in a simple wait loop, rewriting that branch to `c.nop` (0x0001) and resuming gets out.
   7. Once the restarted application has USB, DFU can restore a correct image. USB state from the previous run can keep
      USB from coming up, but **do not use the RCC reset bits against that** ("Things not to do" below).
6. **When the WCH-LinkE locks up** (a board connected by a LinkE; 6-2 has none):
   - Symptoms: every command gives `transfer timed out` / `endpoint stalled`, and LinkE disappears from and reappears on
     USB.
   - fw 2.22 locks up after a few failed connections to an unresponsive target. A USB reset does not bring it back.
   - Power-cycle the LinkE's port alone with `uhubctl -l <hub> -p <port> -a cycle -d 2`, then run `--connect-under-reset target info` exactly once
     with no other connection in between. If failures continue, do not keep trying; start again from the power cycle.
   - Each time LinkE reappears, udev starts `board-identify@<tty>.service` (root), which takes LinkE's interface and
     connects to the target. That causes "interface is busy", or pokes a hung target and locks LinkE up.
   - Have it stopped during recovery: `sudo systemctl mask board-identify@<tty>.service`,
     `sudo systemctl stop board-identify@<tty>.service`. `unmask` it afterwards.
7. **Stop the PC's enumeration** (a board with the USB 2.0 lines connected): when enumeration on the USB3.0-A's USB 2.0 side disturbs SWD, stop it with
   `echo 1 | sudo tee /sys/bus/usb/devices/usb3/3-0:1.0/usb3-port3/disable`, and restore with `echo 0` afterwards. Needs
   root.
8. **Last resort:** power-cycle the H417. It is also powered from the USB3 port, so cut both the probe's port and the
   USB3 port without `-e` (`-e` does not drop VBUS). Other benches share the hub: check what is on the ports and tell
   the sessions sharing it before cutting.

## Things not to do

- **Do not use `ch32rv recover` on H417.** ch32rv itself refuses it on H417.
  - Inside it is LinkE's own erase (commands 0x0d 0x08 / 0x0f), whose steps do not suit H417.
  - It left unerased code flash, and rewrote the option bytes to USER = 0x3F with DATA and WRP erased (0xe339).
  - The option bytes can be restored to factory values with `target option reset` (with SS unplugged).
- **Do not write the USB bits of RCC_HBRSTR (0x4002102C) while halted.**
  - The bits hold the reset for as long as 1 is written: USBHS (bit 11), USBSS (bit 12), OTG (bit 17).
  - Right after writing 0x00021800 while halted, SWD stopped responding, and later attempts to connect with NRST made
    LinkE drop every time it drove RST. Software could not recover it; a power cycle was needed.
- Do not keep retrying connections to an unresponsive target (LinkE locks up).
- On a board with the USB 2.0 lines connected, do not count on `ch32rv flash` with SS plugged in (it fails midway,
  sometimes after only the erase went through).

## Recovery after unplugging the SS cable

- On a board connected by a LinkE, after the SS cable is unplugged, LinkE may disconnect and reconnect about every 10 s. Power-cycling LinkE's port with
  `uhubctl` steadies it, and SWD can then connect to the H417 and write with `ch32rv flash`.
- Examples with UsbFallback move to FS in 5 s without SS.
- Scripts that run test examples over SWD build after removing the example's `sketch.yaml`. Otherwise the build uses the
  release core that profile points to.

## Can UART ISP be entered (what was tried)

Whether it entered was judged by sending WCH's ISP Identify (`57 AB A1 12 00 00 00 "MCU ISP & WCH.CN" sum`) repeatedly on
the UART and watching for a reply starting with `55 AA`.

- Option bytes: USER = 0xFF (USARTDLEN=1, USBFSDLEN=1). UART ISP is enabled.
- No reply (the application started as usual every time):
  - While the application runs
  - `ch32rv reset` (debug lines)
  - `ch32rv --connect-under-reset reset` (NRST)
  - PFIC system reset
  - System reset after setting BOOT_MODE in FLASH_STATR. It does pass through the BOOT area (STATR goes from 0x9000 to
    0xF000 after start)
- The same whether Identify is sent every 50 ms or back to back (about 2000 in 5 s).
- Power-cycling (the manual's condition) was not tried. On 6-2 now, PB6 / PB7 are not connected, so trying it needs a
  line.
