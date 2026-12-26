# SD — SPI でつなぐ SD カード（ESP32 の SD の API）

[English](README.md)

`SD` は、SPI モードの SD カードの上の `FatFS`（[FS ライブラリ](../FS/README.ja.md)）です。`SD.open()` や
`File` などは FS ライブラリのものです。

```cpp
#include <SD.h>

void setup() {
    SPI.begin();                          // ほかの SPI のデバイスと同じくバスを始める
    if (!SD.begin(PA4)) {                 // カードのチップセレクト
        return;                           // カードが無い、FAT のボリュームが無い、配線
    }
    File f = SD.open("/log.txt", FILE_APPEND);
    f.println(millis());
}
void loop() { }
```

`SD` は `fs::SDFS` 型（`fs::FS` を継いだもの）のオブジェクトで、ライブラリが 1 つだけ用意します（自分では作りません）。

## API

| | |
|---|---|
| `begin(ssPin = SS, spi = SPI, frequency = 4000000, mountpoint, max_files, format_if_empty = false)` | カードを識別してボリュームをマウントする。バスはスケッチが始める。`frequency` は 400 kHz の識別のあとのクロック（SPI モードの SD カードは 25 MHz まで。実際は配線で決まる）。`mountpoint` と `max_files` は ESP32 の引数で、使わない。`format_if_empty` は FAT のボリュームが無いカードをフォーマットする |
| `end()` | 外す |
| `cardType()` | `CARD_SD`（SDSC）、`CARD_SDHC`（SDHC / SDXC）、`CARD_MMC`、`CARD_NONE` |
| `cardSize()`、`numSectors()`、`sectorSize()` | カードの CSD から |
| `readRAW(buffer, sector)`、`writeRAW(buffer, sector)` | ファイルシステムを通さず 512 バイトのブロックを 1 つ |
| `card()` | `SDSPIBlockDevice` そのもの |

`SDSPIBlockDevice` は単独の `fs::BlockDevice` としても使えます（別の `FatFS`、または
`CH32RVUsbDeviceMscBlockStorage` でカードを PC に見せる）。`SD.h` が読み込みます（`<SDSPIBlockDevice.h>`）。`configure(ssPin, spi, frequency)` の後に
`begin()`（バスはスケッチが始める）。`cardType()`、`blocks()`（`blockCount()` と同じ）、`end()` もあります。

## ドライバ

- SDSC（v1・v2）、SDHC、SDXC、MMC。コマンドとデータのブロックはすべて CRC 付き（CMD59）。`build_opt.h` の
  `-DSD_SPI_CRC=0` で外せる。
- 複数のブロックを CMD18 / CMD25 でまとめて読み書きする。書き込みは、カードの書き込みの完了を待ってから状態を
  聞く（CMD13）。カードが受け取ったが書けなかった書き込みは失敗になる。
- どの `SPIClass` でも動く（ハードウェアの SPI、SoftSPI）。

## 例

- [SdLogger](examples/SdLogger/README.ja.md): 1 秒ごとにログのファイルへ 1 行書き足し、起動時にファイルの終わりを表示します。
- [CardInfo](examples/CardInfo/README.ja.md): カードの種類と大きさ、ファイルの書き込みと読み戻し、ルートの一覧、256 KB の書き込みと読み出しの時間。
