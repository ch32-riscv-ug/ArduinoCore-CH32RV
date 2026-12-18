# Unimplemented features

[日本語](unimplemented.ja.md)

A list of features not there yet. What is implemented is in [Support by series](support-status.md) and the
[peripheral support table (by family)](peripheral-support.md).

Basically every feature is built. Only special ones are not (currently just BLE). Not being implemented, or having no
hardware or peer to test with, is not a reason to leave a feature out. Features without equipment to check them are
implemented first, with tests (sketch and pytest) and a wiring plan prepared, and wait for wiring ("Test stages and
roles" in the [test plan](../../tests/TEST_PLAN.md)).

- **Priority**: 1 = APIs Arduino users use often, and holes in the current implementation (missing series, a library
  with only one side). 2 = other peripherals and features. 3 = needs a scope decision. "Decided: not built" stays as
  decided. Things that widen the scope (RTOS ports, compatibility layers, other architectures and so on) are "out of
  scope (not added for now)", and are reviewed individually when a request or need appears.
- **Test**: auto = runnable on the resident bench or in CI (DUT self-check, OEP probe, peers among PC, Pico, ESP32 and
  CH32RV). One-off = measured by a person with instruments or dedicated equipment. One-off→auto = bring-up is one-off,
  then automated once it passes.
- **Starting point**: EVT examples or libraries to look at when building it.

## Clock, power, system

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| Choosing the HSE frequency (crystals other than the EVT's assumption) | Every series with HSE | 2 | One-off→auto | A board with a crystal of another frequency. Self | — |
| Changing the clock while running | Every series | Decided: not built (SYS-05) | — | Self (selfcheck of millis, Serial and PWM before and after the change) | — |
| Standby RAM retention and the low-voltage form | V20x, V205, V30x, V407, L103 | 2 | One-off→auto | Probe (wake) + ammeter | EVT PWR/Standby_RAM_Mode, Standby_RAM_LV_Mode, Standby_RAM_Application |
| Stop mode 3 (LPDS=1, FLASH_LP) | L103/M103, V205 | 2 | One-off→auto | Ammeter, probe | — |
| External VDD12 supply and low-power Stop | H417, X315 | 2 | One-off | A board with an external 1.2 V supply (manual) | EVT PWR/VDD12_ExternPower, VDD12_ExternPowerInStopLP |
| Over-voltage protection (OVP) settings | M030 | 2 | One-off | Variable supply (close to a destructive test; a dedicated chip) | EVT CH32M030 PWR/PWR_OVP |
| V103's VTF (a separate fast interrupt entry) | Every series | 2 | Auto | Self (measure latency with SysTick) | EVT INT/Interrupt_VTF, INT/VectorInRAM |
| Option bytes (read protection, write protection, DATA0/1, START_MODE, STANDYRST/STOPRST, USARTDLEN and others, PORCTR, RST_PIN_SEL, CFGCANM) | All 12 families | 2 | Auto | Self (read back). Protection erases flash when removed, so a dedicated chip | — |
| PMP (memory protection) | V20x, V30x, V4x7, L103, X035, H41x | 2 | Auto | Self (touch a forbidden region and take the exception) | — |
| Flash ECC diagnostics | M030 | 2 | Auto | Self | EVT CH32M030 FLASH/FLASH_ECC |
| BootAsUser (giving the BOOT area to the user) | V003, V006, X035 | Not built. It adds only 1920 bytes (about 12 % on V003), and removes the factory bootloader (USB / UART ISP, UIAPduino's HID): writing only through a debugger, no data in the BOOT area, and on V003 calls to and from the BOOT area cost about 1 µs each. When 16 KB is tight, use a larger chip such as V006 | — | — | EVT FLASH/BootAsUser |
| ADC and I2C clock ranges (series that cannot divide the bus) | X315, H417, M030 | 2 | Auto | Probe (I2C's SCL) | — |

## GPIO, interrupts

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| EXTI event mode (a wake event instead of an interrupt) | Every series | 2 | Auto | Probe | — |
| Hardware checks of non-default routes (Wire on X305/X315 and others) | X305/X315 and others | 2 | Auto | Probe + pull-ups | — |

## Timers, PWM

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| Timer DMA bursts (to several registers, DMACFGR) | Every series | 2 | Auto | Probe | EVT TIM/TIM_DMA |
| Capturing the ADC with a timer (TIM/ADC_Capture) | M030 | 2 | Auto | Probe | EVT CH32M030 TIM/ADC_Capture |
| SLTIM (V006's small timer) and ADC trigger | V006 (V00x) | 2 | Auto | Probe | EVT CH32V006 TIM/SLTIM_DMA, ADC/SLTIM_Trigger |

## Analog

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| ADC auto-injection and discontinuous mode | Every series | 2 | Auto | Probe | libraries/CH32RVAdcStream |
| ADC dual alternate trigger and slow interleave | V20x, V30x, V4x7, X3x5, H41x | 2 | Auto | Self (read the two DAC outputs) | — |
| ADC PGA (input amplifier) | L103, V205, H417 | 2 | One-off | External voltage source (accuracy is a manual test) | EVT ADC/ADC_PGA |
| ADC averaging (ADC_AVG) and fast conversion | M030, L103 | 2 | Auto | Probe | EVT CH32M030 ADC/ADC_AVG, CH32L103 ADC/ADC_FastConvent |
| X315's ADC cascade, scan output and injected alternation | X305/X315 | 2 | Auto | Probe | EVT CH32X315 ADC/ADC_Cascade, ADC_ScanOut, ADC_InjeAlter |
| 384 channels with an external CH448 | X305/X315 | 2 | One-off | A CH448 board | — |
| ADC factory calibration values (Get_CalibrationValue) | V20x, V30x | 2 | One-off | External voltmeter (manual) | — |
| External temperature channel | V103, V20x, V30x | 2 | One-off | A temperature sensor board | EVT ADC/Temperature_External_channel |
| M030's OPA (current sensing for the motor stage; the other series are implemented in CH32RVOpamp) | M030 | 2 | Auto | Self (drive + / - with GPIO, read the output with the ADC) | libraries/CH32RVOpamp |
| The rest of the comparator (CH32RVComparator implements pins, read(), hysteresis and H41x's internal reference): break, wake, TIM input, V205's DAC, M030 | V007, V205, L103, M030, X035, H41x | 2 | Auto | Probe | libraries/CH32RVComparator |
| TouchKey thresholds and events | TouchKey series | 2 | One-off→auto | Manual (a finger), or a fixture where the probe switches a capacitance | — |
| The rest of HSADC | H41x | 2 | Auto | Probe (the resident bench has no line; TODO) | — |
| DFSDM clock-loss detection, injected conversion, parallel input, DMA | H417 | 2 | One-off→auto | A PDM microphone or ΣΔ modulator, or the probe outputting PDM | — |
| M030's QII, ISP, ISINK, ISOURCE (current sensing, DC-DC adjustment) | M030 | 2 | One-off | Motor board (M030 pins are never driven as outputs) | — |

## Serial buses (UART, I2C, SPI, CAN, I2S and others)

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| UART smart card | V20x, V205, L103, X035 | 2 | One-off | A smart card, or a peer giving its responses | EVT USART/USART_SmartCard |
| I2C DMA | Every series | 2 (optional; transfers are up to the 32-byte buffer, so polling and interrupts suffice) | Auto | Probe (i2c-target). wire::test_wire_pec | libraries/Wire/src/TwoWirePec.cpp |
| The rest of CH32RVSPISlave (DMA, hardware NSS, top clock, V407; H417 confirmed with the probe as master) | Every series | 2 | Auto | Probe (a fast master) | — |
| SPI receive only (RXONLY) | Every series | 2 | Auto | Probe | EVT SPI/1Lines_half-duplex |
| CAN time-triggered (TTCAN) and CAN wake-up (CAN 2.0B is implemented in Arduino_CAN) | V20x, V205, V30x, V4x7, L103/M103, H41x (wake-up on L103) | 2 | One-off | Transceiver, peer | EVT CAN/Time-triggered, CAN/CAN_Wakeup |
| CAN FD | L103 (C8T6, K8U6) | 2 | One-off | An FD-capable transceiver, peer | — |
| CFGCANM (CAN's option byte) | L103, V205 | 2 | Auto | Self | — |
| SAI AC'97 and synchronisation (two blocks linked; standard, TDM and SPDIF output are implemented in the I2S library) | H417 | 2 | Auto | Probe (capture) | — |
| I3C (controller, target, IBI, Hot-Join) | V4x7, H41x | 2 | Auto | An I3C peer (a second H417 or a V407), capture with the probe | ch32-rs/ch32-hal's src/i3c (with DMA; the hal_i3c example is V467) |
| SWPMI (SWP master) | H417 | 2 | Auto | An SWP card or a second unit | — |

## USB device

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| The rest of soft USB (other V00x boards, ports not through a hub; CH32RVSoftUsbDevice is implemented) | V003, V00x, M007 | 2 | Auto | USB connector wiring (D+/D- to GPIO) + PC | rv003usb |
| Entry to factory ISP (enterBootloader) | H41x | 2 | Auto | PC (ch32rv isp) | — |
| Entry to factory ISP (series without BOOT_MODE) | V20x, V30x, V103, L103, V205, M030, V4x7 | 2 | Auto | PC | — |
| USBSS bulk streams (UAS; device and host) | H417/H416, X315 | Hardware limit (experiment) | — | When the device announces MaxStreams 2, the PC's xHCI allocates streams, but stream 1 transfers time out both OUT and IN, and the kernel says "Transfer event for unknown stream ring". RM chapter 27 and the EVT headers have no Stream ID field. The host side has none either (confirmed in the HCD draft) | — |
| USBSS U1/U2/U3 | H417/H416, X315 | 2 | Auto | PC (Linux LPM) | — |
| Using V20x's USBD and USBFS at once (two devices) | V203/V208 | 2 | Auto | Two PC ports | — |
| V407's two devices, device and host at once | V407/V467 | 2 | Auto | PC + peripherals | EVT CH32V407 USBHS/Dual_device, Device_Host |
| The USB 2.0 side of the USBSS port (switching to HS on the same connector) | H417/H416 | 2 | Auto | PC, parts to free SWD | — |
| Differences from EspUsbDevice (queues, the Info example, about 30 examples) | Every USB series | 2 | Auto | PC, ESP32-S3 | — |
| Testing device suspend / resume and remote wakeup | Every USB series | 1 (the device side is implemented, build only) | Auto | A peer host that suspends: CH32RV to CH32RV using CH32RVUsbHost's `suspend()` (Pico's TinyUSB and EspUsbHost have no host suspend) | — |

## USB host

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| Checking LS devices through a hub (PRE PID) | USBFS host | 2 | One-off | FS hub + LS device | — |
| Camera control and still images for UVC on the USB host | Every host | 2 | Auto | ESP32-S3 / P4 UAC and UVC devices | — |

## USB PD

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| M030's USBPD1 (PA2/PA3) | M030 | 2 | One-off→auto | A PD peer (a second CH32RV or a charger). The M030 is a motor board (pins are never outputs) | — |
| DRP, Power Role / Data Role / VCONN Swap | Every PD series | 2 | Auto | CC-to-CC wiring between two units (TODO) | — |
| EPR / AVS, Battery / Variable requests | Every PD series | 2 | One-off→auto | An EPR charger (manual), two units | — |
| External CH211 (PD over I2C) | X035, L103 | 2 | One-off | A CH211 board | EVT USBPD/USBPD_CH211 |
| PD messages not implemented (answered with Not_Supported / Reject) | Every PD series | 2 | Auto | Two units | — |
| Real voltage output (switching the source's VBUS) | Source | 2 | One-off | A board with power switching | — |

## Networking

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| External PHY (100M/1G, RMII/RGMII), gigabit MAC | V307/V317, H417 | 2 | One-off | An external PHY board, a switch | — |
| V407's two ports (internal MAC and CH390D) | V407/V467 | 2 | One-off | A CH390D board | EVT CH32V407 ETH/DualNetPorts |
| External SPI Ethernet | Every series | 2 | One-off | A W5500 or similar board | — |
| TLS on V208 | V208 | 2 | Auto | Switch + PC | — |
| PTP (IEEE 1588), MDIX settings | V317, V4x7, H417 | 2 | One-off | A PTP peer | — |
| IoCHub | H417, V407, V307 | 3 (scope decision) | — | — | — |
| ETH IAP (rewriting over the network) | V20x, V307, V407, H417 | 2 | Auto | PC | EVT ETH/ETH_IAP |
| V307 revision 0x20 workaround, USB and Ethernet at once on V208 | V307, V208 | 2 | One-off | Switch | — |
| BLE and radio (V208's BLE, BLE Mesh, LWNS) | V208 | Excluded | — | (excluded) | When reviewed, ch32-rs/wchble's `rf::family::ch32v208` (a radio implementation not using WCH's .a) is the starting point |

## Storage, memory

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| SDMMC (eMMC, HS200/HS400, SDIO slave) | H417 | 2 | One-off | An eMMC board | — |
| FSMC / FMC (SRAM, NOR, NAND, LCD, SDRAM) | V205, V30x, V4x7, H417 | 2 | One-off | An external memory board | — |
| PSRAM (4-8 MB on chip) | V467 | 2 | One-off→auto | A V467 chip (self) | — |
| Key-value storage (like Preferences), EEPROM.h | Every series | Decided: not built (SYS-01; recommended: external SD or I2C EEPROM) | — | Self | — |
| File systems on internal flash (littlefs), FAT on NOR, SPIFFS | Every series (the larger ones) | Decided: not built (STO-04) | — | Self (power-cut tests with uhubctl) | — |
| eMMC block device (under FS) | H417, host | 2 | One-off→auto | An eMMC board, Pico's MSC | — |

## Special peripherals

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| The rest of the public DMA API (transfers to peripherals, double buffering) | Every series | 2 | Auto | Self | — |
| DVP (camera input) | V30x (100 pins), V4x7, H417 | 2 | One-off→auto | A camera, or the probe outputting PCLK and data | — |
| GPHA interrupts and watermarks, non-waiting calls | H417 | 2 | Auto | Self (memory to memory) | libraries/CH32RVGpha |
| SerDes (1.5 Gbps) | H417 | 2 | Auto | A second H417 and differential lines | — |
| The rest of UHSIF (slave mode, output, external clock, 24 bit, control line output) | H41x | 2 | One-off→auto | An external master (FPGA) or a second unit, probe | — |
| The rest of CH32RVLogicCapture (a deep ring for UHSIF, external clock, 8/32 bit, output) | Every series | 2 | Auto | Probe | — |
| LVDS | V205 | 2 | One-off | Undecided (starting from checking its use) | — |
| Vector extension (RVV 1.0, Zve64x) | V407/V467 | 2 | Auto | Self | — |
| High-voltage supply and gate drivers | M030 (4 half bridges), M007 (3-phase) | 2 | One-off | Motor board (risk of damage; a dedicated chip, ask first) | — |
| Motor control (FOC, SVPWM), IQmath | L103, M030, V006, V20x | 3 (scope decision) | One-off | A motor | — |
| GUI for small LCDs (WUI), speech recognition, JPEG decoding | L103, V205, V20x, V006, V307, V407, H417 | 3 (scope decision) | One-off | LCD, microphone | EVT APPLICATION/JPEG_decode_LTDC |

## Multicore

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| With CPU Core = V3F, making the V5F the second core (`setup1()` / `loop1()` and `startV5F()` with the V3F as main; today the V5F stays asleep and IPC is false) | H41x | 2 (proposal) | Auto | Self (selfapi's cores on two cores with CPU Core = V3F too) | ch32rv_multicore.h |
| Stopping and restarting the V3F from outside (like arduino-pico's `restartCore1()` / `idleOtherCore()`) | H41x | 2 (proposal) | Auto | Self (stop it, then `startV3F()` passes again) | — |
| Sleep, restart, WDT and flash on the V5F; the V5F from DFU's BOOT area | H41x | 2 | Auto | Self + PC (DFU) | — |
| Stopping the V5F and V3F separately in H41x's sleep | H41x | 2 | One-off | Ammeter | — |

## Software libraries, scope

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| RTOS ports (FreeRTOS, RT-Thread, HarmonyOS, TencentOS) | 9 families (series with an EVT) | Out of scope (not added for now; reviewed individually when a request or need appears) | Auto | Self | — |
| WCH EVT / SPL compatible API | Every series | Out of scope (not added for now; reviewed individually when a request or need appears) | Auto | Self (build the EVT examples) | — |
| Binary compatibility with the vendor IDE | Every series | Out of scope (not added for now; reviewed individually when a request or need appears) | One-off | A MounRiver project | — |
| Bundling generic drivers for sensors, displays, file systems and so on | — | Out of scope (not added for now; reviewed individually when a request or need appears) | One-off | Per part | — |
| Arm-based CH32F | CH32F | Out of scope (not added for now; reviewed individually when a request or need appears) | One-off | A CH32F chip | — |
| Wireless SoCs (CH32V208W's radio, CH58x, CH59x) | — | Out of scope (not added for now; reviewed individually when a request or need appears) | One-off | (may be excluded) | — |
| Policy for software implementations (nothing that hides hardware or masks interrupts for long) | — | 3 (scope decision) | — | — | — |

## Tools, upload, debugging

| Feature | Series | Priority | Test | Needs | Starting point |
|---|---|---|---|---|---|
| Writing through factory UART ISP | Every series | 2 | One-off | USB-UART adapter, BOOT pin (manual) | — |
| A bootloader of our own (UF2 / UART) | Every series | 2 | Auto | PC | — |
| A DFU bootloader of our own in user flash (for series with only BOOT0) | V20x, V30x, V103, L103, V205, M030, V4x7 | 2 | Auto | PC | — |
| Upload routes not yet checked (for reference; the implementation exists) | V002/V004/V005/V007/M007/V208/V303/V305/V317/M103/X033/X305/V467/H415/H416 | 2 | One-off | Each chip | — |

100 rows in all (including the BLE exclusion).
