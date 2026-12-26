# フラッシュへの保存

[English](flash-store.md)

内蔵のコード用フラッシュに、スケッチからデータを書いて残す方法です。

## まず外部への保存を考える

**長く残したいデータは、外部に保存するのが推奨です。**

- SD カード（SPI、SDIO）: [SD ライブラリ](../../libraries/SD/README.ja.md)で FAT のファイルとして残せます。FatFs を選んだ理由は [ファイルシステム](../dev/filesystem.ja.md) にあります。
- I2C の EEPROM: 1 バイト単位で書き換えられ、寿命も長い部品です（例は [I2CEeprom](../../libraries/Wire/examples/I2CEeprom/README.ja.md)）。

内蔵のフラッシュに書くこともできますが、次の制約があるので、**上級者向けの選択肢**とします。

| 制約 | 中身 |
|---|---|
| 寿命 | 消去の回数に限りがあります。1 万回の系列もあります（下の表）。60 秒ごとに書くと、1 万回の系列は約 7 日でだめになります。 |
| 書き込み直し | ツール → Erase All Flash Before Sketch Upload の既定（Disabled）では、WCH-Link と OEP でスケッチを書き込み直しても、保存した中身が残ります。ch32rv が保存の領域を退避して書き戻します（増える時間は V003 の 16 KB で約 0.8 秒、V307 の 96 KB で約 1 秒）。Enabled を選ぶとチップ全体を消します。残るので、保存の形が違う別のスケッチを書くと、そのスケッチは古いデータを読みます。 |
| 消す単位 | 決まった単位（64 B〜8 KB）で丸ごと消します。1 バイトずつは書き換えられません。 |
| 書く単位 | いつも 1 単位を消してから書きます。消したあとの値は系列で違います（0xFF か 0xE339）。 |
| 書いている間 | V003、V00x、M030、V103、L103、X035、V205 では、数 ms の間 CPU と割り込みが止まります。UART の受信が落ちます。`millis()` と `micros()` は、止まった間の分も進みます。 |
| 電源断 | 書いている途中で電源が切れると、その単位の中身は壊れます。前の値を残したいときは、2 か所に交互に書きます（`CH32RV_FLASH_STORE_DUAL`）。 |

## 何を使うか

| したいこと | 使うもの |
|---|---|
| 設定を名前で残す（電源断でも前の値を残す。ESP32 の `Preferences` と同じ API） | [Preferences ライブラリ](../../libraries/Preferences/README.ja.md) |
| 数個の設定を残す（電源断で既定値に戻ってよい） | 例 [FlashSettings](../../libraries/CH32RV/examples/06.System/FlashSettings/README.ja.md) |
| 数個の設定を残す（電源断でも前の値を残す） | 例 [FlashSettingsTwoBanks](../../libraries/CH32RV/examples/06.System/FlashSettingsTwoBanks/README.ja.md) |
| 構造体を 1 つ残す | 下の `CH32RV_FLASH_STORE` と `CH32RV_FLASH_READ` / `CH32RV_FLASH_WRITE` |
| 構造体を 1 つ残す（電源断でも前の値を残す） | 下の `CH32RV_FLASH_STORE_DUAL` と同じ `CH32RV_FLASH_READ` / `CH32RV_FLASH_WRITE` |
| 単位ごとに自分で扱う（ブートローダーなど） | 下の単位の関数を直接使う |

`EEPROM.h` は用意しません。Arduino の EEPROM の API は 1 バイトずつ書き換えられる前提ですが、フラッシュでは単位ごとに消すので、同じ使い方をすると寿命と時間を大きく使います。

## API

`#include <ch32rv_flash.h>` で使います。どの系列でも同じ名前で使えます。**どれも、使わなければ大きさは 0 です。**

### 構造体を保存する

```cpp
struct Settings {
  uint16_t version;
  uint16_t interval;
  float gain;
};
CH32RV_FLASH_STORE(Settings, settings);   // 型と名前。フラッシュの末尾に、Settings が入るだけの単位を取る

Settings s;
CH32RV_FLASH_READ(settings, &s);          // フラッシュから RAM へ写す（この形ではいつも true）
if (s.version != 1) s = {1, 500, 1.0f};   // 保存が無い・形が違うときの扱いはスケッチで決める
s.interval = 1000;
CH32RV_FLASH_WRITE(settings, &s);         // 書いて読み直す。合わなければ false
```

- **確保:** `CH32RV_FLASH_STORE(T, name)` は、`T` が入るだけの単位（`CH32RV_FLASH_UNIT_SIZE` の倍数）をフラッシュの末尾に取ります。書き込むイメージには入りません。コードと重なればリンクで止まります。`T` が大きくなれば、取る単位の数も合わせて増えます。
- **並び:** 2 つ以上置くと、名前の順（ASCII の順）に並び、最後の名前がフラッシュのいちばん端に来ます。宣言の順やファイルの順には寄りません。同じ名前を 2 か所（別のファイルでも）に置くと、リンクで止まります。
  - Preferences の領域は、何も指定しなければどの名前よりも後ろです。名前を付けて、この並びの中に置くこともできます（[ほかの領域との並び](../../libraries/Preferences/README.ja.md#ほかの領域との並び)）。
- **読む:** `CH32RV_FLASH_READ(name, &t)` で RAM の `T` に写します。`CH32RV_FLASH_STORE` ではいつも true を返します。`name.value` で直接読むこともできます（上級者向け。書くことはできず、書くと例外になります）。
- **書く:** `CH32RV_FLASH_WRITE(name, &t)` は、`T` を単位ごとに分けて、下の `ch32rv_flash_write_unit(addr, data, len)` で書きます。共用の 1 単位の RAM は使いません。どの単位も読み直して合えば true です。途中で失敗すると、それより前の単位は新しく、後ろは古いか消えたままです。
- **型:** `&t` の型が `T` でないと、ビルドが止まります（C と C++ のどちらも）。
- **中身が正しいか:** 書いたことが無い・形が変わった・書いている途中で切れた、を見分けるのはスケッチの役目です。版の値や CRC を `T` に入れます。消したあとの値は系列で違うので、空かどうかでは見分けません。
- **位置が動くとき:** 末尾は、選んだ型番（Part Number）のフラッシュの大きさで決まります。
  - 型番のメニューを変えると、位置が動き、前に保存した中身を見つけられなくなります。たとえば V006 の `ANY` は 16 KB として扱い、実際の部品の 62 KB の末尾とは違います。
  - `T` の大きさが単位をまたいで変わったときや、自分より後ろに並ぶ領域を足した・除いた・大きさを変えたときも、位置が動きます。動いた後の中身は保たず、上の「中身が正しいか」で見分けます。
  - 自分より前に並ぶ領域が変わっても、位置は動きません。後から領域を足すときは、すでにある名前より前に並ぶ名前を付けると、前からある領域の中身が残ります。

### 2 か所に交互に書く

```cpp
CH32RV_FLASH_STORE_DUAL(Settings, settings);   // 2 組。1 組は「世代と CRC の 8 B＋Settings」が入る単位

Settings s;
if (!CH32RV_FLASH_READ(settings, &s)          // false: 2 組とも無いか壊れている
    || s.version != 1) s = {1, 500, 1.0f};
CH32RV_FLASH_WRITE(settings, &s);             // 古いほうの組に書く。新しいほうは書き終わるまで残る
```

- **確保:** `CH32RV_FLASH_STORE_DUAL(T, name)` は、`T` の前に世代（4 B）と CRC-32（4 B、世代と `T` から計算）を置いた組を 2 つ取ります。1 組は単位に切り上げるので、フラッシュは `CH32RV_FLASH_STORE` の 2 倍です。置き場所・並び・同じ名前の扱いは `CH32RV_FLASH_STORE` と同じです。
- **読む:** `CH32RV_FLASH_READ` は、CRC が合う組のうち世代が新しいほうを写して true を返します。どちらも合わなければ（書いたことが無い、2 組とも壊れた）、`t` を変えずに false を返します。世代が一周しても（0xFFFFFFFF の次は 0）新しいほうを選びます。
- **書く:** `CH32RV_FLASH_WRITE` は、古いほうの組（どちらも合わなければ 1 組目）に、次の世代で書いて読み直します。書いている途中で切れると、その組は CRC が合わず、次の `CH32RV_FLASH_READ` はもう一方を使います。
- **RAM:** 書くときにスタックで 1 ページ（64〜256 B）を使います。1 単位分の RAM は要りません。
- **中身が正しいか:** 途中で切れたかどうかはこの形が見分けます。`T` の形が今のスケッチと合うか（版）は、これまでどおりスケッチで見ます。
- **寿命:** 2 組を交互に消すので、1 組あたりの消去の回数は半分になります。

### 単位の関数

```c
CH32RV_FLASH_UNIT_SIZE      // 関数が 1 回に消す・読む・書く大きさ（下の 2 つの大きいほう）
CH32RV_FLASH_ERASE_SIZE     // 石が 1 回に消す大きさ
CH32RV_FLASH_WRITE_SIZE     // 石が 1 回に書く大きさ（ページ）
CH32RV_FLASH_ERASED_WORD    // 消したあとの 1 語の値
CH32RV_FLASH_CODE_START     // コード用フラッシュの番地（0x08000000）
CH32RV_FLASH_BOOT_START     // BOOT 領域の番地（書けない系列は 0）
CH32RV_FLASH_BOOT_SIZE      // BOOT 領域の大きさ（書けない系列は 0）
CH32RV_FLASH_ADDR(p)        // 確保した領域のポインターを、関数に渡す番地にする
ch32rv_flash_unit_t         // RAM の 1 単位（bytes[] と words[]。語の境界にそろう）

bool ch32rv_flash_erase_unit(uint32_t addr);                               // 1 単位を消し、消えたか読み直す
bool ch32rv_flash_read_unit(uint32_t addr, ch32rv_flash_unit_t *unit);     // 1 単位を unit に写す
bool ch32rv_flash_write_unit(uint32_t addr, const ch32rv_flash_unit_t *unit); // 1 単位を消して全部書き、読み直す
bool ch32rv_flash_write_unit(uint32_t addr, const void *data, uint32_t len);  // 1 単位を消して len バイト書き、読み直す
uint32_t ch32rv_flash_size(void);
uint32_t ch32rv_flash_erase_size(void);    // CH32RV_FLASH_ERASE_SIZE
uint32_t ch32rv_flash_far_size(void);      // zero-wait の外の大きさ（無い系列は 0）
```

- **番地:** 関数はフラッシュそのものの番地（0x08000000 から）を受け取ります。確保した領域のポインターはリンクの番地（0 から）なので、`CH32RV_FLASH_ADDR(&settings)` や `CH32RV_FLASH_ADDR(&settings.unit[1])` で変えて渡します。
- **1 単位:** どの関数も 1 単位（`CH32RV_FLASH_UNIT_SIZE`）を扱います。1 単位は、石が 1 回に消す大きさと書く大きさの大きいほうです（今はどの系列も消す大きさ）。関数の中で、消す大きさずつ消し、書く大きさずつ書きます。何単位も扱うときは、呼ぶ側でくり返します。
- `ch32rv_flash_erase_unit(a)` は 1 単位を消し、全部の語が `CH32RV_FLASH_ERASED_WORD` になったかを読み直します。
- `ch32rv_flash_read_unit(a, &unit)` は 1 単位を `unit` に写します。直接読むのと同じです。
- `ch32rv_flash_write_unit(a, &unit)` は、1 単位を消し、`unit` を全部書き、読み直して比べます。
- `ch32rv_flash_write_unit(a, data, len)` は、1 単位を消し、`data` の `len` バイト（1 単位まで。番地のそろいは問わない）を単位の頭から書き、読み直して比べます。`len` が届くページだけを書き（最後のページの残りは 0xFF）、その先のページは消えたままです。`len` が 1 単位より大きいと、何もせずに偽を返します。
- どちらの書き方も、書く前にいつも消すので、前に何が入っていたかは関係ありません。消さずに書き足すことと、ページより小さい単位（2 B など）で書くことはしません。消さずに同じ所を書くと、0xFF の系列では前の値との AND になり、0xE339 の系列と M030 では周りの語まで化けます。V00x、M030、X03x、L103、V205 には 2 B で書く手順が無く、X035 では 2 B ずつ続けて書くと隣の語が化けます。
- **断るもの:** 次の番地では、何もせずに偽を返します。受ける番地と断る番地は、3 つとも同じです。
  - 1 単位（`CH32RV_FLASH_UNIT_SIZE`）にそろっていない
  - コード用フラッシュと BOOT 領域の外（`CH32RV_FLASH_ADDR` を通さないリンクの番地もここに入ります）
  - 動いているプログラム自身の中
- **偽を返すほかの場合:** 書き込み保護のエラーと、時間切れです。このときの中身は決まりません。
- **H415、H416、H417:** プログラムが RAM で動くので、自分自身のイメージも書き換えられます（DFU が使います）。
- **RAM:** `ch32rv_flash_unit_t` は 1 単位の大きさです。4 KB や 8 KB の系列では大きいので、スタックでなく `static` に置きます。`len` を付けた書き方なら、1 単位の RAM は要りません。

### BOOT 領域

工場のブートローダーが入っている領域です。V003、V002・V004〜V007・M007、X035、L103、V103、V205 では、コード用フラッシュと同じ関数で消して書けます。ほかの系列（V20x、V30x、V4x7、X3x5、H41x、M030）では `CH32RV_FLASH_BOOT_SIZE` が 0 で、関数は断ります。

| 系列 | `CH32RV_FLASH_BOOT_START` | `CH32RV_FLASH_BOOT_SIZE` |
|---|---|---|
| V003 | 0x1FFFF000 | 1920 B |
| V103 | 0x1FFFF000 | 2048 B |
| V002、V004〜V007、M007、X035、L103、V205 | 0x1FFF0000 | 3328 B |

- 書き換えると工場のブートローダーが置き換わります。先に `ch32rv read` で写しを取っておきます。
- X033 と M103 は 0 にしています。

### 系列ごとの値

| 系列 | 消す単位 | 書く単位 | 消したあとの値 | 書く間に CPU が止まる | 寿命（25 ℃、最小） |
|---|---|---|---|---|---|
| V003 | 64 B | 64 B | 0xFFFFFFFF | 止まる | 1 万回 |
| V002、V004〜V007、M007 | 256 B | 256 B | 0xFFFFFFFF | 止まる（V006） | 10〜30 万回 |
| M030 | 128 B | 128 B | 0xFFFFFFFF | 止まる | 1 万回 |
| V103 | 128 B | 128 B | 0xFFFFFFFF | 止まる | 1 万回 |
| L103、M103 | 256 B | 256 B | 0xFFFFFFFF | 止まる | 30 万回 |
| X033、X035 | 256 B | 256 B | 0xFFFFFFFF | 止まる | 30 万回 |
| V205 | 256 B | 256 B | 0xFFFFFFFF | 止まる | 30 万回 |
| V203、V208 | 256 B | 256 B | 0xE339E339 | 止まらない（V203） | 1 万回 |
| V303、V305、V307、V317 | 256 B | 256 B | 0xE339E339 | 止まらない | 1 万回 |
| V407、V467 | 4 KB | 256 B | 0xE339E339 | 止まらない（V407） | 5 万回 |
| X305、X315 | 4 KB | 256 B | 0xE339E339 | 止まらない（X315） | 5 万回 |
| H416 | 4 KB | 256 B | 0xE339E339 | 止まらない（RAM で動く） | 5 万回 |
| H415、H417 | 8 KB | 256 B | 0xE339E339 | 止まらない（RAM で動く） | 5 万回 |

- `ch32rv_flash_write_unit` 1 回にかかる時間（既定のクロック、読み直しを含む）: V003 6.1 ms、V006 4.9 ms、X035 5.0 ms、V103 6.0 ms、L103 8.7 ms、V205 8.6 ms、M030 9.7 ms、V203 10.6 ms、V307 18.6 ms、V407 14.5 ms、X315 21.1 ms、H417 26.2 ms。
- 消したあとの値が系列で違うので、保存したかどうかは、版の値や CRC で見分けます。空かどうかでは見分けません。
- H415 と H417 の 8 KB は、960K のモード（`FLASH_CFGR0.DBMODE`）のときの値です。
- 4 KB や 8 KB の系列では、少しのデータでも 1 単位（4 KB、8 KB）を確保します。RAM は、`CH32RV_FLASH_WRITE` と `len` を付けた書き方では書くデータの分だけで、`ch32rv_flash_unit_t` を使うときは 1 単位分要ります。

## 使い分けと費用

何もしないスケッチとの差（バイト、LTO あり（既定）、12 系列の幅）です。関数は RAM を使いません（`len` を付けた書き方で最後のページを詰めるときだけ、スタックに 1 ページ）。渡すデータは、呼ぶ側の RAM です。

| 使い方 | 費用 |
|---|---|
| `CH32RV_FLASH_READ` だけ | +32〜52 |
| `CH32RV_FLASH_READ` と `CH32RV_FLASH_WRITE`（12 B の構造体） | +468〜552 |
| 同じ、`CH32RV_FLASH_STORE_DUAL` | +716〜816 |
| 同じ、1.5 単位の構造体 | +552〜788 |
| `erase_unit` だけ | +188〜252 |
| `read_unit` だけ | +88〜108 |
| `write_unit(addr, &unit)` を 1 か所で呼ぶ | +348〜444 |
| 同じ、番地を実行時に決める | +356〜452 |
| 何単位もくり返す（番地と長さを実行時に決める） | +408〜508 |
| `erase_unit` と `write_unit` | +484〜584 |
| `write_unit(addr, data, len)`（`len` と番地のそろいを実行時に決める） | +556〜668 |

- 大きいほうの端は V103 と M030 です。BOOT 領域を書ける系列（V003、V00x、X035、L103、V103、V205）は、その判定の分だけ 30〜40 B ほど大きくなります。
- Preferences ライブラリで数を 1 つ読んで書くと、+1648〜1696 です（V003・X035・V307。H417 は +2320）。RAM は 28 バイトです。
- **LTO なし**（Optimize のメニューで選ぶ）では、大きくなります。
- 書く間に割り込みを止める処理は要りません。止めても、正しく書けるかは変わりませんでした。

## zero-wait の外のフラッシュ（CH32V203、CH32V30x、CH32V407 / V467、CH32X305 / X315）

CH32V203・CH32V30x・CH32V407 / V467・CH32X305 / X315 のフラッシュは、型番の表の容量（zero-wait の部分）の先にも続いています（データシートの表の注 1: V203RB は
480K − zero-wait、ほかの V203 は 224K − zero-wait。V30x の Flash / RAM Split のある型番は、全体で 480K。V407 / V467 の KEU6 以外は、データシートの
1.4.2 で全体で 992K。X305 / X315 は全体で 480K）。コアのリンクと書き込みは zero-wait の部分だけを使うので、その先を
`CH32RV_FLASH_FAR_STORE` で保存の領域にできます。

| 型番 | zero-wait（リンクする部分） | その先（`CH32RV_FLASH_FAR_SIZE`） |
|---|---|---|
| V203C6 / F6 / G6 / K6（と `ANY`） | 32 KB | 192 KB |
| V203C8 / F8 / G8 / K8 | 64 KB | 160 KB |
| V203RB（Flash / RAM Split のメニュー） | 選んだ flash（既定 128 KB） | 480 KB − それ（既定 352 KB） |
| V303 / V305 / V307 / V317 の RC・VC・WC・SC（Flash / RAM Split のメニュー） | 選んだ flash（既定 256 KB） | 480 KB − それ（既定 224 KB） |
| V407 / V467 の RE・VE・WE（Flash / RAM Split のメニュー） | 選んだ flash（既定 512 KB） | 992 KB − それ（既定 480 KB） |
| X305 / X315（全部の型番） | 192 KB | 288 KB |

```cpp
#include <ch32rv_flash.h>
struct Log { uint8_t bytes[64 * 1024]; };
CH32RV_FLASH_FAR_STORE(Log, history);   // zero-wait の外の先頭に 64 KB
const uint32_t a = CH32RV_FLASH_ADDR(&history) + off;   // 書き方は CH32RV_FLASH_STORE と同じ
ch32rv_flash_write_unit(a, &unit);
```

- **使える関数:** 上の関数と `CH32RV_FLASH_READ` / `CH32RV_FLASH_WRITE` がそのまま使えます（番地の範囲が、zero-wait の外の終わりまで広がる）。2 つ以上置くと、名前の順に並びます。
- **大きさの確かめ:** 型番の大きさより多く取ると、ビルドが止まります（`static_assert`）。外の無い系列では 0 なので、どの大きさでも止まります。
- **読む速さ:** zero-wait の部分より遅いです。V203C8T6 で測ると、データは 1 語 9.3 クロック（zero-wait は 1.5、約 6 倍）、
  そこに置いたコードの実行は約 36 倍遅くなりました。クロックを下げても、クロックの数は同じでした（144・96・48・8 MHz）。
  データ（記録、表、フォントの置き場など）に向き、コードには向きません。
- **書く速さ:** 256 バイトの単位 1 つを消して書くのに約 11 ms（V203C8T6）、約 19 ms（V203RBT6、V307VCT6）。
- **終わり:** V307VCT6 で、0x08077FFF までスケッチから消して書け、0x08078000 への書き込みは例外（アクセス違反）になりました。読み出しは
  その先も消去後の値に見えますが、フラッシュではありません。
- **書き込み直し:** スケッチを書き込み直しても消えません。WCH-Link・OEP の書き込みは zero-wait の部分しか触らないためです。
  Erase All（チップ全体の消去）では消えます。
- **最初の中身:** `CH32RV_FLASH_FAR_STORE` は書き込むイメージに入らないので、中身はスケッチが動いてから書きます。
- **定数を置く:** `static const T table CH32RV_FLASH_FAR_CONST = {...};` と書くと、定数（表、フォント、音など）が zero-wait の外に
  置かれ、書き込むイメージに入ります。スケッチの大きさ（zero-wait の部分の使用量）には数えません。読むのは上と同じく遅く、
  `CH32RV_FLASH_FAR_STORE` はその後ろに置かれます。ほかの部分と一緒に書き込まれます（OEP のプローブは、ファームウェア 0.0.68
  以降が要ります）。外の無い系列ではリンクで止まります。
- **ほかの系列:** V208（全体の大きさがデータシートの注に無い）・V205・V407 の KEU6、V30x の Split の無い型番（V303CB など）では 0 です。
