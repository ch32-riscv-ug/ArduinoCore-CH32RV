# Bundled libraries

[日本語](libraries.ja.md)

The libraries that come with the core, by what you want to do. None needs installing: `#include` it and use it.
Each name links to the library's own page (API, pins, limits). The examples are in the IDE under File → Examples, and listed in [Examples](../guide/examples.md).

- On a series that is not in the "Series" column a sketch still includes the library; `begin()` then returns false, or the build stops with an error that says why.
- Series names: V00x = V002 to V007, V20x = V203 / V208, V30x = V303 / V305 / V307 / V317, V4x7 = V407 / V467, X03x = X033 / X035, H41x = H415 / H416 / H417.
- Some part numbers have too few pins or too little memory. See [Choosing a chip](../guide/choosing-a-chip.md), and [Support and limits by series](support-status.md) for each series' limits.
- What works without including a library (`Serial`, `analogWrite()`, `tone()` and so on) is in [Public API](public-api.md).

## Basic buses

| Library | What it does | Series |
|---|---|---|
| [Wire](../../libraries/Wire/README.md) | I2C controller and target. `SoftWire` works on any pins | All |
| [SPI](../../libraries/SPI/README.md) | SPI controller, with DMA transfers and `SoftSPI` | All |
| [SoftwareSerial](../../libraries/SoftwareSerial/README.md) | A UART on any pins | All |
| [CH32RVSPISlave](../../libraries/CH32RVSPISlave/README.md) | SPI peripheral (slave) mode | All |
| [Arduino_CAN](../../libraries/Arduino_CAN/README.md) | CAN 2.0B | V20x, V205, V30x, V4x7, L103 / M103, H41x |
| [I2S](../../libraries/I2S/README.md) | Audio in and out over I2S, TDM, PDM microphones | V30x, V4x7, H41x |
| [CH32RVQspi](../../libraries/CH32RVQspi/README.md) | Serial flash on one, two or four lines | V205, H416 / H417 |

## Output to a PC or a probe

| Library | What it does | Series |
|---|---|---|
| [SerialDMSeq](../../libraries/SerialDMSeq/README.md) | Two-way serial over the debug wire, with sequence numbers and a CRC | All |
| [SerialDMDATA](../../libraries/SerialDMDATA/README.md) | Two-way serial over the debug wire, in minichlink's framing | All |
| [SerialSDI](../../libraries/SerialSDI/README.md) | Output over the debug wire (WCH-Link's SDI) | All |

## USB

| Library | What it does | Series |
|---|---|---|
| [CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.md) | Be a device on a PC: serial, keyboard, mouse, MIDI, drive, audio, camera, network, DFU | Series with USB |
| [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.md) | Connect USB devices: keyboards, mice, USB sticks, serial adapters, MIDI, hubs | Series with a USB host |
| [CH32RVUsbPd](../../libraries/CH32RVUsbPd/README.md) | Ask a USB PD charger for a voltage, or be the source | X035, L103 / M103, V205, X305 / X315, M030, H41x |
| [CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.md) | A low-speed USB device in software, on chips without USB (experimental) | V003, V00x, M007 |

## Network

| Library | What it does | Series |
|---|---|---|
| [Network](../../libraries/Network/README.md) | TCP / UDP over Ethernet and USB, DHCP, DNS, mDNS, SNTP | Series with Ethernet or USB |
| [NetworkClientSecure](../../libraries/NetworkClientSecure/README.md) | TLS (HTTPS and so on) | V307 / V317, V4x7, H41x |
| [WebServer](../../libraries/WebServer/README.md) | HTTP server | As Network |
| [HTTPClient](../../libraries/HTTPClient/README.md) | HTTP / HTTPS client | As Network |
| [DNSServer](../../libraries/DNSServer/README.md) | A small DNS server (for captive portals) | As Network |

## Storage and files

| Library | What it does | Series |
|---|---|---|
| [Preferences](../../libraries/Preferences/README.md) | Named values kept in the built-in flash | All |
| [SD](../../libraries/SD/README.md) | SD cards over SPI | Parts with 32 KB of flash or more |
| [SD_MMC](../../libraries/SD_MMC/README.md) | SD cards over SDIO (fast) | V30x (parts with SDIO), V4x7, H415 / H417 |
| [FS](../../libraries/FS/README.md) | The `File` API and the FAT file system; RAM disks too | As SD |

## Updating the sketch

| Library | What it does | Series |
|---|---|---|
| [ArduinoOTA](../../libraries/ArduinoOTA/README.md) | Upload over the network from the IDE or `ch32rv` | As Network |
| [HTTPUpdate](../../libraries/HTTPUpdate/README.md) | Fetch a new sketch from an HTTP server | As Network |
| [Update](../../libraries/Update/README.md) | Replace the sketch with an image received any way you like | All |

## Chip functions

| Library | What it does | Series |
|---|---|---|
| [CH32RV](../../libraries/CH32RV/README.md) | The `CH32RV` object: reset, sleep, watchdog, RTC, two cores and more. The basic examples live here | All |
| [CH32RVDma](../../libraries/CH32RVDma/README.md) | Copy and fill memory by DMA | All |
| [CH32RVEcdc](../../libraries/CH32RVEcdc/README.md) | The AES and SM4 encryption hardware | H41x |
| [CH32RVLowPowerTimer](../../libraries/CH32RVLowPowerTimer/README.md) | A timer that counts during sleep | L103 / M103, H41x |
| [CH32RVPioc](../../libraries/CH32RVPioc/README.md) | Run your own program on the small I/O processor (PIOC) | X033 / X035, V205, H41x |

## Timers and motors

| Library | What it does | Series |
|---|---|---|
| [Servo](../../libraries/Servo/README.md) | RC servos | All |
| [Ticker](../../libraries/Ticker/README.md) | Call a function at regular intervals | All |
| [SoftPWM](../../libraries/SoftPWM/README.md) | PWM on any pin | All |
| [CH32RVTimerOutput](../../libraries/CH32RVTimerOutput/README.md) | Complementary PWM with dead time, a break input, one-pulse mode | All |
| [CH32RVTimerInput](../../libraries/CH32RVTimerInput/README.md) | Measure periods and pulse widths, read rotary encoders | All |

## Analog

| Library | What it does | Series |
|---|---|---|
| [CH32RVAdcStream](../../libraries/CH32RVAdcStream/README.md) | Sample the ADC continuously at a steady rate | All |
| [CH32RVHsAdc](../../libraries/CH32RVHsAdc/README.md) | The high-speed ADC (10 bits, up to 20 Msps) | H41x |
| [CH32RVDac](../../libraries/CH32RVDac/README.md) | Waveforms from the DAC | V30x, V4x7, H41x |
| [CH32RVOpamp](../../libraries/CH32RVOpamp/README.md) | The built-in op-amps | V003, V005 to V007 / M007, V20x, V30x, V205, V4x7, L103 / M103, X03x, H41x |
| [CH32RVComparator](../../libraries/CH32RVComparator/README.md) | The built-in comparators | V007 / M007, V205, L103 / M103, X03x, H41x |
| [CH32RVDfsdm](../../libraries/CH32RVDfsdm/README.md) | PDM microphones and sigma-delta modulators | H41x |

## Parallel I/O and pictures

| Library | What it does | Series |
|---|---|---|
| [CH32RVLogicCapture](../../libraries/CH32RVLogicCapture/README.md) | Sample a whole port into RAM at a steady rate (a logic analyzer) | All |
| [CH32RVLogicOutput](../../libraries/CH32RVLogicOutput/README.md) | Put patterns out on a whole port | All |
| [CH32RVUhsif](../../libraries/CH32RVUhsif/README.md) | A clocked 16-bit parallel bus | H41x |
| [CH32RVDvp](../../libraries/CH32RVDvp/README.md) | Camera input (DVP) | V307 / V317, V4x7, H41x |
| [CH32RVLtdc](../../libraries/CH32RVLtdc/README.md) | RGB LCD panels | V4x7, H41x |
| [CH32RVGpha](../../libraries/CH32RVGpha/README.md) | Fill rectangles, convert pixels, blend | H41x |

## Structuring a sketch

| Library | What it does | Series |
|---|---|---|
| [CH32RVSyncKit](../../libraries/CH32RVSyncKit/README.md) | Queues, notifications, buffers, deadlines and periods (without an RTOS) | All |
| [CH32RVTaskKit](../../libraries/CH32RVTaskKit/README.md) | Split the work into functions with start conditions (without an RTOS) | All |
