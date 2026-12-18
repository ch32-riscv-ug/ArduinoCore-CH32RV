# ADR-0017: option bytes のメニュー

- Status: Accepted

## 決定

option bytes の USER の項目のうち、スケッチの動きを決めるものをボードメニューにする。

1. **メニューの先頭は「チップの設定のまま」（`keep`）で、何も組み込まない。** 費用は 0。値の項目（工場出荷の値も含めて）を選ぶと、起動時にコアが USER を比べ、違えば一度だけ書き換えてリセットする（`ch32rv_option_user.c`）。ほかのスケッチや ch32rv で変えたチップも、その項目で作ったスケッチが動けば戻る。（2026-11-06 に改めた。前は先頭が工場出荷の値で何もしなかったため、一度変えたチップをメニューから工場出荷の値に戻せなかった。ベンチの V003 で PD7 が GPIO のまま残り、NRST が効かなかった。Flash / RAM Split はリンカーの配置が値ごとに違うので、`keep` を持たず、どの項目も起動時に合わせる。）
2. **保護はメニューにしない。** RDPR（読み出し保護）と WRPR（書き込み保護）は、解くとフラッシュが消えるか、書き込みの道具が届かなくなる。ch32rv の `target option` で扱う。
3. **DATA0 / DATA1 はメニューにしない。** 利用者のデータで、版や板ごとに決める値ではない。
4. **起動の経路（ブートローダーに入る条件）はメニューにしない。** ch32rv の書き込みと ISP が扱う。
5. **コアの機能が工場出荷の値に頼る項目は、メニューにしない。** 変えるとコアの API の約束が崩れる。

## 項目ごとの扱い（ch32-device-data の option_byte_fields.csv、12 家系）

| USER の項目 | 家系 | 扱い | 理由 |
|---|---|---|---|
| RST_MODE、CFGRSTEN | V00x、M030、X035（X033）、X315（X305） | **メニュー（Reset Pin、済み）** | 規則 1 |
| RAM_CODE_MOD | V20x、V30x、V407 | **メニュー（Flash / RAM Split）**。済みは V303、V305、V307、V317、V407 / V467。V20x（V208）は、ベンチに石が無いので候補 | 規則 1。リンカーの配置も一緒に変わる |
| IWDGSW、IWDG_SW | M030 以外の 11 家系 | **メニュー（Watchdog Auto Start、`wdtautostart`）**。済みは書き換えを実機で通した家系（V00x、M007、X03x、X3x5、V30x、V20x、V205、L103 / M103、V407 / V467、H41x、V103）。H41x は 2026-11-20 に足した（LOADCODE の経路で RAM から書き換え、V5F のために書き込みごとに fence。h417qeu6-pico の V5F・V3F の両方で hw にして戻し、オプションバイトが元と 1 バイトも違わないことを確かめた）。V103 は 2026-12-17 に足した（v103r8t6 で on にして USER が FE、off で元に戻る） | 規則 1。電源投入直後から止まらない WDT は、製品の暴走対策で使う（V307、V203、L103、V205、V407 で、書き換えと戻しを確かめた） |
| RST_PIN_SEL | M030 | **メニューの候補**（どの端子をリセットにするか） | 規則 1 |
| OV_CFG | M030 | **調べてから決める** | 過電圧の扱い。RM の記述を確かめていない |
| PORCTR | V103 | **調べてから決める** | 電源投入のリセットの時間 |
| STANDYRST、STOPRST | 10 家系 | **扱わない** | 規則 5。`CH32RV.deepSleep()` と `lightSleep()` は、休止に入ってもリセットしない工場出荷の値に頼る |
| CFGCANM | L103、V205 | **未実装** | CAN のライブラリが未実装（[未実装の一覧](../reference/unimplemented.ja.md)）。できたら、そのライブラリの設定にする |
| START_MODE、START_MD | V003、V006、X315 | **メニューにしない**。ソフトウェアの USB のブートローダーを入れる例（`<板>Bootloader`、SoftUsbBootloader）が、BOOT 領域を確かめた後に `boot` にする（`ch32rv_option_user_set()`） | 規則 4。`user` ではブートローダーがアプリの頼みでしか動かず、USB を動かさないスケッチを書くとプローブなしで戻れない |
| USARTDLEN、USBFSDLEN、USBHSDLEN | H417、X315 | **扱わない（ch32rv）** | 規則 4 |
| RDPR、WRPR | 全家系 | **扱わない（ch32rv）** | 規則 2 |
| Data0 / Data1 | 全家系 | **扱わない** | 規則 3 |

## 理由

- 先頭を `keep` にすると、メニューに触れない利用者は何も払わず、チップも変わらない。値を選んだ利用者だけが、起動の比べと 1 回の書き換えを払う（Reset Pin では V003 で 276 B、Watchdog と両方で 336 B）。工場出荷の値も値の項目にするので、変えたチップをメニューから戻せる。全部の項目で常に比べる案（既定でも 336 B）は、16K の V006 で KeyboardMouse の例が溢れるので採らない。
- 試験のビルドは、Reset Pin（`resetpin`）を `reset`、Watchdog Auto Start（`wdtautostart`）を `off` と明示する（tests/harness/place.py の BENCH_MENUS）。チップに前の試験やツールの設定が残っていても、起動時に合わさる。
- メニューは自動生成なので、項目を足す費用は小さい。後から減らすのも楽なので、選べる形を先に用意する。

## 実装

- 起動時の比べと書き換え: `cores/arduino/ch32rv_option_user.c`（crt0 から呼ぶ）。
- メニューの生成: `tools/generate/generate.py`（`RSTPIN`、`RAMSPLIT_MENU`）。
