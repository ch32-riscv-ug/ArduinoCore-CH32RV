# UIAPduino Pro Micro CH32V003 V1.4 の HID 書き込み

[English](uiapduino-hid-upload.md)

対象 board の FQBN は `ch32-riscv-ug:ch32rv:UIAPDUINO_V003_V14`、bootloader の USB ID は
`1209:b803` です。

## 通常の書き込み

1. RESET を押したまま USB へ接続し、**接続したらすぐ RESET を離す**
2. `1209:b803` が現れたら、Arduino IDE で UIAPduino board とその port を選ぶ
3. Upload を実行する

RESET を押し続けると bootloader に入らず、application が起動します。`1209:b803` が現れないときは、
USB を抜いて 1 からやり直します。USB に接続したまま RESET を押しても bootloader には入りません。

理由:

- bootloader は、RESET ピンによる reset の履歴（`RCC_RSTSCKR.PINRSTF`）があるときだけ留まります。
  電源投入だけではこの flag が立たないので、接続時に RESET を押します。
- RESET を離して bootloader が起動した後、短い時間内に host から USB の通信が来ないと application へ移ります。
  source の設定では約 525 ms です（`BOOTLOADER_TIMEOUT_PWR = 7`）。
- この board は D- を 3.3 V へ固定で pull-up しているので、host は接続した瞬間から列挙を始めます。
  RESET を押している間は応答できないので、押し続けると host が列挙をあきらめ、bootloader の待ち時間内に通信が来ません。

CLI から直接書く場合:

```sh
ch32rv boot hid flash MySketch.ino.elf --usb-id 1209:b803
```

IDE も Arduino build が生成した `.elf` を渡します（`.bin` も書けます）。石の flash を超える image と、ELF のときは石の RAM より
大きくリンクされた image は、書く前に拒否されます。書き込み後は read-back verify を行います。成功後は application が起動するため、HID device が USB から
消えるのが正常です。

## RESET なしで書く（自動の書き込み）

出荷時の bootloader は RESET pin による reset の後にしか留まらないので、そのままでは毎回上の手順が要ります。IDE の Upload だけで
書くには、次の 2 つがそろう必要があります。

1. **bootloader をこのコアのもの（softreboot）に更新する。** 例の
   [UIAPduinoProMicroBootloader](../../libraries/CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBootloader/README.ja.md)
   を 1 回書き込みます（このときは上の通常の手順）。debug probe があれば、ツール > ブートローダを
   書き込むでも入ります（[bootloaders/uiapduino](../../bootloaders/uiapduino/README.ja.md)）。書き込みの約束事（`1209:b803`、
   HID の報告）は出荷時と同じで、RESET の手順もそのまま使えます。
2. **動いている sketch が SerialSoftUSB を動かしているか、DFU runtime を宣言している
   （[CH32RVSoftUsbDevice](../../libraries/CH32RVSoftUsbDevice/README.ja.md)）。** IDE の port に出る `ch32rv-hid://<USB の位置>` を選んで Upload を
   押すと、ch32rv が sketch に頼み（DFU runtime があれば DFU_DETACH、無ければ SerialSoftUSB の CMD `B`）、sketch が bootloader へ software reset し、bootloader が
   それを見て留まり、そのまま書きます。

USB を動かさない sketch（[UIAPduinoProMicroBasic](../../libraries/CH32RV/examples/08.Boards/UIAPduinoProMicro/UIAPduinoProMicroBasic/README.ja.md) の点滅
など）が動いている間は、softreboot でも RESET の手順が要ります。

## Application 実行中の USB 表示

この board は USB D- に固定 pull-up を持ちます。USB stack を使わない application が D- を解放すると、host には
descriptor に応答しない device として見えます。専用 variant の `initVariant()` は PD4 を output low にして切断状態を
作ります。

USB library は開始時に PD3 / PD4 を自分で設定します。sketch が独自の `initVariant()` を定義した場合は、その sketch が
PD4 の初期状態にも責任を持ちます。

## Bootloader に戻れない場合

bootloader は外部 reset の履歴 (`RCC_RSTSCKR.PINRSTF`) と boot 条件を確認します。application が reset flags を消した後は、
software reset だけで bootloader に留まれません。RESET pin を使ってから boot entry を行います。

OEP probe と SWIO/RESET を配線した fixture では、`oep_client.v1.uiapduino` の helper を使えます。

```python
from oep_client.v1 import link, riscv, core, uiapduino

host = link.open_host("<probe-port>")
host.open()
wire = riscv.Wire(host, "oep.wire.swio")
gpio = core.find(host, "oep.fixture.gpio")

uiapduino.enter_bootloader(host, wire, gpio, <reset-gpio>)
```

SWIO は UIAPduino の PD1、RESET は PD7、logic level は 3.3 V です。GND を共通にし、別 probe が同じ SWIO を保持して
いないことを確認します。

## 復旧時の原則

- HID が見えないだけで bootloader 領域を上書きしない
- まず cable、USB enumeration、RESET、SWIO 応答を切り分ける
- user flash の復旧と bootloader の復旧を別操作として扱う
- read protection の解除は user flash を消去し得るため、backup なしで実行しない
- failure capture には firmware 内容が含まれるため、共有前に内容を確認する

HID transfer が途中で失敗した場合は、bootloader へ入り直して同じ command を再実行できます。page ごとの事前照合により、
一致している page は再書き込みされません。

```sh
ch32rv --capture hid-failure.ndjson \
  boot hid flash MySketch.ino.elf --usb-id 1209:b803
```

純正 UIAP core 互換の `pinV32_DisconnectDebug(PD_1)` も専用 variant が提供します。この呼び出しは reset まで SWIO を
無効化するため、PD1 を GPIO として使う application だけが明示的に呼びます。
