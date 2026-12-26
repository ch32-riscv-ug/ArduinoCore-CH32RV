# データを残す

[English](storage.md)

設定、記録、ファイルを、電源を切っても残すための置き場所の選び方です。

## どこに置くか

| 残したいもの | 置き場所 | 使うもの | 要る部品 |
|---|---|---|---|
| 設定を数個（Wi-Fi でいう SSID や、しきい値など） | 内蔵フラッシュ | [Preferences](../../libraries/Preferences/README.ja.md) | なし |
| 構造体を 1 つ、できるだけ小さいコードで | 内蔵フラッシュ | [`CH32RV_FLASH_STORE`](flash-store.ja.md#構造体を保存する) | なし |
| 何度も書き換わる値（数秒〜数分ごと） | I2C の EEPROM か FRAM | [Wire](../../libraries/Wire/README.ja.md)、例 [I2CEeprom](../../libraries/Wire/examples/I2CEeprom/README.ja.md) | 8 本足の部品 1 個 |
| 記録、写真、音、設定ファイル | SD カード | [SD](../../libraries/SD/README.ja.md)（SPI）か [SD_MMC](../../libraries/SD_MMC/README.ja.md)（SDIO、速い） | SD カードのソケット |
| PC とファイルを受け渡す | USB メモリ、または PC から見えるドライブ | [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.ja.md) か、例 [MSCFileSystem](../../libraries/CH32RVUsbDevice/examples/MSCFileSystem/README.ja.md) | USB のコネクタ |
| リセットの間だけ残ればよい値 | バックアップレジスタ | [`CH32RV.setBackupRegister()`](low-power-and-time.ja.md#リセットをまたいで残す) | なし |

迷ったら、設定は **Preferences**、記録は **SD カード** です。

## 設定を残す: Preferences

ESP32 と同じ使い方です。

```cpp
#include <Preferences.h>
Preferences prefs;

void setup() {
  prefs.begin("app");                             // 名前空間
  uint32_t interval = prefs.getUInt("interval", 500);   // 保存が無ければ 500
  prefs.putUInt("interval", interval);            // 戻ったときには保存済み
}
void loop() {}
```

- 同じ値をもう一度 `put` しても、フラッシュには書きません。
- `put` の途中で電源が切れても、前の値が残ります。
- スケッチを書き込み直しても残ります（ツール → Erase All Flash Before Sketch Upload が Disabled のとき。既定）。
- 使える大きさは、既定で V003 が 244 バイト、多くの系列が 2 KB ほどです。

### 内蔵フラッシュで気を付けること

- **寿命があります。** 消去の回数は、少ない系列で 1 万回です。`loop()` の中で毎回書かず、値が変わったときだけ書いてください。
- **書く間、CPU が止まる系列があります。** V003、V00x、M030、V103、L103、X035、V205 では、数 ms の間、割り込みも止まります。その間に届いたシリアルのデータは落ちます。
- **製品として配るときは、領域の大きさを先に決めてください。** 後から変えると、中身を読めなくなることがあります（[ほかの領域との並び](../../libraries/Preferences/README.ja.md#ほかの領域との並び)）。

系列ごとの寿命と時間、直接書く方法は [フラッシュへの保存](flash-store.ja.md) にあります。

`EEPROM.h` はありません。1 バイトずつ書き換える API は、単位ごとに消すフラッシュに合わないためです。Preferences か、外付けの EEPROM を使ってください。

## ファイルを残す: SD カード

```cpp
#include <SPI.h>
#include <SD.h>

void setup() {
  Serial.begin(115200);
  SPI.begin();                          // 先にバスを始める
  if (!SD.begin(PA4)) {                 // カードのチップセレクト
    Serial.println("カードが無いか、FAT でない");
    return;
  }
  File log = SD.open("/log.txt", FILE_APPEND);
  log.printf("%lu ms\n", millis());
  log.close();                          // ここまでで書き終わる
}
void loop() {}
```

- `File` の使い方（`open()`、`exists()`、`mkdir()`、`openNextFile()` など）は ESP32 と同じです。
- SDHC / SDXC、FAT32 / exFAT に対応します（小さい系列では exFAT は入りません）。
- 記録の途中で電源が切れるなら、こまめに `flush()` を呼びます。1 行ごとに開いて閉じる書き方は、例 [SdLogger](../../libraries/SD/examples/SdLogger/README.ja.md) にあります。
- 配線が長いと高いクロックで読めません。`SD.begin(cs, SPI, 1000000)` のように遅くして試します。

| | SD（SPI） | SD_MMC（SDIO） |
|---|---|---|
| 使える石 | 全系列（flash に約 17 KB、RAM に約 2 KB の余裕。flash が 16 KB の石には入らない） | V303〜V317、V407 / V467、H415 / H417 |
| 線の数 | 4 本 | 6 本（1 ビットなら 3 本） |
| 端子 | SPI の端子。`SoftSPI` ならどこでも | 決まった端子 |

H41x では、SD_MMC の端子の電源（VIO18）を 3.3 V にします（[高速な端子の電源](../reference/support-status.ja.md#高速な端子の電源vio18)）。

## PC とファイルを受け渡す

- **USB メモリに書く:** USB ホストのある石で、`CH32RVUsbHostMscFS` を使います。`File` の使い方は SD と同じです。
- **ボードを USB のドライブに見せる:** SD カードか RAM のファイルを PC に見せられます。PC が見ている間、スケッチは同じファイルを変えられません。例 [MSCFileSystem](../../libraries/CH32RVUsbDevice/examples/MSCFileSystem/README.ja.md) は、取り外しを合図に受け渡します。
- **ネットワークで渡す:** `WebServer` の `streamFile()` で、SD カードのファイルをブラウザに送れます（[ネットワークの使い方](networking.ja.md)）。
