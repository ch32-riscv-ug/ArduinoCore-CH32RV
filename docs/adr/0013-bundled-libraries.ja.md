# ADR-0013: 同梱 library と examples の範囲を限定する

- Status: Accepted

## 決定

同梱する library は次のいずれかに限定します。

1. Arduino で事実上標準の API を提供する
2. CH32 固有の core 機能を利用者へ公開する
3. timer 等の hardware resource を core と調停する必要がある

一般的な sensor、display、filesystem driver は同梱しません。
（2026-10-20 補足: ファイルシステムと IP スタックは「今はまだ入れない」という扱いで、入れないと決めたものではない。
USB の MSC・NCM がつながる先として、タスク周りの入れ替えのあとに検討する。TODO.ja.md の USB の項。）
（2026-10-29 決定: CH32RVUsbDevice / CH32RVUsbHost / CH32RVUsbPd と Network / NetworkClientSecure はボードマネージャーに同梱する。コアのサービス（`loop()` / `delay()` から回る）、variant の生成データ（クロック許可、IRQ 番号）、`ch32rv_registers.h` を直接使い、2 と 3 に当たるため。IP スタックは 2026-10-21 に入れた。）
（2026-11-04 決定: ファイルシステムも同梱する（`libraries/FS`、FatFs）。USB の MSC と SD・Flash の置き場が同じ API を使えるようにするため。形は docs/dev/filesystem.ja.md、FEATURE_CANDIDATES の STO-01 / STO-04。）

Arduino IDE は library 配下の examples を列挙するため、core API の examples は `libraries/CH32RV/examples/` に置きます。
各同梱 library は README、examples、`keywords.txt` を持ち、利用条件を自身で説明します。

## 理由

便利さだけを基準に同梱すると release size と保守対象が増え続けます。hardware と platform に固有の責務だけを
同梱し、汎用 driver は Arduino Library Manager の ecosystem に任せることで、core の更新と無関係な依存を避けます。
