# 困ったとき

[English](troubleshooting.md)

書き込みや接続で止まったときの、よくある原因と直し方です。詳しい説明は、各項目のリンク先にあります。

## 書き込みが `error[target-protected]`（exit 21）で止まる

チップに読み出し保護が掛かっています。出荷時に保護された板もあります（PPVision CH32X035）。

- ツール > Remove Read Protection Before Sketch Upload を Enabled（`remove`）にして、もう一度書き込みます。
- 保護を外すと、コードの flash が全部消えます（`CH32RV_FLASH_STORE` の保存も）。
- 掛かっていなければ何もしないので、Enabled のままでも害はありません。

詳しくは [書き込み経路](upload-routes.ja.md) の「読み出し保護を外して書くか」。

## USB で書くとき、BOOT（DOWNLOAD）キーで入れたのに書けない

- **BOOT の間は、スケッチの `ch32rv-app://` の口はありません。** スケッチが止まって bootloader に変わったので、bootloader の口
  （`ch32rv-isp://` や UIAPduino の `ch32rv-hid://`）を選ぶか、いつも一覧にある `ch32rv-bootloader://WAIT_FOR_BOOT` を選びます。
- **factory USB ISP は約 10 秒でアプリに戻ります。** 先に BOOT で入れておくと、ビルドの間に戻ってしまうことがあります。
  `WAIT_FOR_BOOT` を選んで書き込みを押し、ch32rv が待ちに入ってから BOOT で入れるのが確実です（60 秒以上待ちます）。
- **2 回目からは BOOT は要りません。** 書いたスケッチが `SerialUSB` などで USB を動かしていれば、`ch32rv-app://` の口かその
  シリアルポートを選んで書けます（DFU_DETACH か 1200bps touch で bootloader に入れてから書く）。

詳しくは [書き込み経路](upload-routes.ja.md)、[USB の使い方（デバイス・ホスト・PD）](usb.ja.md)。

## Linux で WCH-Link や OEP probe が一覧に出ない、開けない

udev のルールが入っていません。最初に一度入れます（[README](../../README.ja.md#インストール)）。

```sh
~/.arduino15/packages/ch32-riscv-ug/tools/ch32rv/<版>/ch32rv doctor --emit-udev | sudo tee /etc/udev/rules.d/60-ch32rv.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

## デバッグの端子を手放した後、プローブでつながらない

`CH32RV.releaseDebugPins()` を呼んだスケッチは、次のリセットまでデバッグの端子（X035 の PC18 / PC19、V003 の PD1 など）を
普通の端子として使うので、WCH-Link や OEP probe からつながりません。

- USB で書ける石（X035 など）は、`ch32rv-app://` の口かシリアルポートで書きます。手放すスケッチの中で USB のデバイスを
  動かしておかないと、次は基板の BOOT / DOWNLOAD キーでしか書き直せません。
- USB の書き込みが無い石（V00x など）は、電源を入れ直して、起動待ちの間に書き込みます。危ない試しの像には
  `-DCH32RV_BOOT_HOLD_MS=1000` を付けておくと、リセット直後に捕まえられます。
- それでも捕まえられないときは `ch32rv recover` です。引数なしで何が起きているかを診断して直し方を勧め、`--method auto`
  でそれを実行します（WCH-LinkE の電源を切って消す `power-off`、NRST をつないだ OEP probe の `nrst`）。コードの flash は
  消えます。

詳しくは [CH32RV の README](../../libraries/CH32RV/README.ja.md)「デバッグの端子を使う」。

## UIAPduino Pro Micro CH32V003

- **書き込みは RESET を押してから。** 出荷時の HID の bootloader は、RESET の端子でリセットしたときだけ留まります
  （アプリからのソフトリセットやウォッチドッグのリセットでは留まらない）。`WAIT_FOR_BOOT` を選んで書き込みを押し、待ちに
  入ってから RESET を押します（[UIAPduino Pro Micro CH32V003 V1.4 の HID 書き込み](uiapduino-hid-upload.ja.md)）。
- **RESET なしで書きたいとき**は、アプリの頼みでも留まるブートローダー（softreboot）に置き換えます。SerialSoftUSB を
  動かすスケッチへは CMD `B`、DFU runtime を宣言したスケッチへは DFU_DETACH で入って書きます（[bootloaders/uiapduino](../../bootloaders/uiapduino/README.ja.md)）。
- **RESET で入った後、リセットするたびに bootloader に戻る。** RESET の印（RCC_RSTSCKR.PINRSTF）が残るためで、出荷時の
  bootloader も同じです。電源を入れ直すと印が消えます。
- **SWIO のプローブで書くと、長い書き込みが途中で落ちる。** 板の USB の D- が Low の間（variant が PD4 を Low に押さえる、
  止めた SerialSoftUSB のスケッチを PC がリセットし続ける）は、約 1 秒を超える書き込みが崩れることがありました。
  USB を PC から外すか、先に短い像を書いて止めてから書きます（ベンチの tests/harness/uiapduino_upload.py の手順）。
