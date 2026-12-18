# The .a files in WCH's EVT (libraries without source)

[日本語](wch-evt-binary-libraries.ja.md)

A list of the features in WCH's EVT (~/dev_wch/<series>/EVT/EXAM) that are shipped only as binaries (.a). The EVT of
every series at hand was examined (files with the same contents, compared by md5, share one row).

## License

**None of the .a files comes with a license document.** The bundled headers (.h) carry only a copyright line and this
sentence at the top:

> Copyright (c) Nanjing Qinheng Microelectronics Co., Ltd.
> Attention: This software (modified or not) and binary are used for microcontroller manufactured by Nanjing Qinheng Microelectronics.

- It limits the use to WCH microcontrollers, and says nothing about whether redistribution or modification is allowed.
- The EVT as a whole has no LICENSE document either. The only things in the EVT with a LICENSE are the bundled third-party
  works (FatFs, lwIP, LVGL, CoreMark, LiteOS).
- The older header of the USB disk library (CHRV3UFI) says only "Copyright (C) W.ch 1999-2019".
- This core's policy ([Policy for third-party sources](vendor-policy.md)) says files whose terms of use cannot be
  confirmed are not taken in, so as things stand none of them can go into the core. Using one would mean confirming the
  redistribution terms with WCH, or having sketch users bring it from the EVT themselves.

## List

| Library | Contents | Series (location in the EVT) | Equivalent in this core |
|---|---|---|---|
| libUHSIF.a | Setup and transfers for UHSIF (the high-speed parallel interface, up to 125 MHz, 32 bits, 500 MB/s). Its registers are not in the RM | H417 (UHSIF/UHSIF_SLAVE) | CH32RVUhsif (input with the internal clock only; our own setup) |
| libRV3UFI.a | USB disk (USB memory) host and file system (CHRV3UFI). FS, HS, SS, root hub and external hubs | H417, V407, X315, V307, V205, V20x, L103, M030, V103, X035 (Udisk_Lib; the same contents in every series) | CH32RVUsbHost's MSC (block read / write) together with FS (FatFs) |
| libwchnet.a / libwchnet_float.a | A TCP/IP stack (WCHNET). V407's DualNetPorts is a separate build for two ports (the internal MAC and a CH390D) | H417, V407, V307, V20x (ETH/NetLib) | Network (lwIP 2.2.1) |
| libwchiochub.a | IoCHub (transparent communication between MCUs or with a host, switching WAN / LAN automatically) | H417, V407, V307 (ETH/IoCHub) | None |
| libwchble.a | A BLE stack (the ROM part is wchble_rom.hex) | V20x (V208, BLE/LIB) | None |
| libMESH.a / libMESHROM.a | BLE Mesh | V20x (BLE/MESH) | None |
| LIBWCHLWNS.a | LWNS (a light proprietary wireless network on the BLE radio) | V20x (BLE/LWNS) | None |
| libCH32H417_TOUCH.a, libCH32L103_TOUCH.a, libCH32V00X_TOUCH.a, libCH32V205_TOUCH_CS.a / _CT.a | Touch keys (wchtouch.h) | H417, L103, V00x, V205 (TKey / TOUCHKEY) | None |
| libCH32_USBPD.a | The USB PD protocol (an example driving an external CH211 over I2C) | X035, L103 (USBPD/USBPD_CH211) | CH32RVUsbPd (drives the on-chip USBPD with our own code) |
| libPD_CH32M030.a | USB PD (M030's PD application) | M030 (APPLICATION/PD) | CH32RVUsbPd (M030's second block is not supported) |
| libMOTOR_1V1-1.a | Named for motors, but the contents are USB PD (functions such as PD_Init) | L103 (APPLICATION/PD_Electric_Fan) | — |
| libM12013_SV_*_LIB.a, libM12014_SV_00x_*.a, libM12023_SV_*_COMCoreV1.5_Library.a, libvoilent_fan_SRC-Lib.a, libbldc.a | Motor control (sensorless FOC, SVPWM, back-EMF estimation and so on). Application examples for fans, hair dryers and BLDC | L103, M030, V006, V20x (APPLICATION) | None |
| IQmath_RV32.a, libIQmath_RV32.a, libIQMath_RV32EC_ZMMUL_XW.a | Fixed-point maths (the equivalent of TI's IQmath). The V006 build is RV32EC + Zmmul | V006, L103, M030, V20x (bundled with the motor control examples) | None |
| libVoiceRcg.a | Speech recognition (MFCC features and matching) | V307 (VoiceRcgExam) | None |
| libwui_0.2.a, libwui_v006_0.2.a | WUI (a GUI for small LCDs; the function names inside are obfuscated) | L103, V205, V20x, V006 (APPLICATION/WUI) | None |

- Some files share a name but differ in contents: libCH32_USBPD.a differs between X035 and L103, libIQmath_RV32.a differs
  only on M030, and libwchnet.a differs only in V407's DualNetPorts.
- Series without an EVT at hand (such as the V003 family) were not examined.

## Candidates from the core's point of view

- **UHSIF:** H417 needs this for faster capture (WeAct's LogicAnalyzerV2 wires its 16 inputs to UHSIF's PORT16-31 and
  captures 200 MHz × 16 ch). The registers are not public, but the block turned out to be built like the FX3's GPIF II,
  and capture works without the library (CH32RVUhsif, [Analysis of the CH32H417 UHSIF](h417-uhsif.ja.md) (Japanese)).
- **Touch keys:** Before writing our own, check whether each series' TKEY registers are in the RM.
- **BLE (V208):** There is no documentation for the radio part, so writing our own looks hard.
