# FlashSettingsTwoBanks

[English](README.md)

いくつかの設定を内蔵のフラッシュに保存し、リセットのあとに読み戻します。2 つの単位に交互に書くので、保存の途中で電源が切れても、前に保存した値が残ります。追加部品は不要です。

**上級者向けの例です。** 長く残したいデータは、SD カードや I2C の EEPROM に置くのが推奨です。内蔵のフラッシュの制約は[フラッシュへの保存](../../../../../docs/guide/flash-store.ja.md)にまとめています。

## 操作と API

操作は [FlashSettings](../FlashSettings/README.ja.md) と同じです。数を送ると保存し、リセットすると読み戻します。

- `CH32RV_FLASH_STORE_DUAL(Saved, store)` で、`Saved` を 2 組（1 単位ずつ。前に世代と CRC-32 を置く）確保します。ほかは FlashSettings からこの 1 行を変えただけです。
- `CH32RV_FLASH_READ(store, &d)` は、CRC が合う組のうち世代が新しいほうを写します。どちらも合わなければ false を返します。
- `CH32RV_FLASH_WRITE(store, &d)` は、古いほうの組を書き直します。書いている途中で切れても、新しいほうの組はそのまま残ります。
- 版（`kVersion`）と大きさの確かめ方、変わっていなければ書かないことは、FlashSettings と同じです。
- 2 つの単位を交互に消すので、1 単位あたりの消去の回数は半分になります。

## 費用

`setup()` から読み書きする部分だけで、V003 で約 +670 B、X035 で約 +840 B です。RAM は、どの系列でもスタックの分だけです（`Saved` が 1 つ 8 B、保存の間は 1 ページの 64〜256 B）。確保するフラッシュは FlashSettings の 2 倍です（4 KB 単位の系列では 8 KB、H415/H417 では 16 KB）。系列ごとの値は[フラッシュへの保存](../../../../../docs/guide/flash-store.ja.md)にあります。

## 実行前の準備

ボードと正確な Part Number を選びます。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。

書き込み直しても、保存した中身は残ります（ツール → Erase All Flash Before Sketch Upload が既定の Disabled のとき）。Enabled を選ぶと消えます。生成された `sketch.yaml` にビルド profile があります。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)も参照してください。
