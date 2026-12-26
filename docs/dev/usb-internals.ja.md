# USB の仕組み

[English](usb-internals.md)

[CH32RVUsbDevice](../../libraries/CH32RVUsbDevice/README.ja.md) と [CH32RVUsbHost](../../libraries/CH32RVUsbHost/README.ja.md) の、コントローラのドライバ、
クロック、石ごとの癖、ファームウェア更新の仕組みです。使い方は [USB の使い方（デバイス・ホスト・PD）](../guide/usb.ja.md) にあります。
どちらもこのコア自身のスタックで、TinyUSB は使いません（[ADR-0012](../adr/0012-usb-stack.ja.md)）。
API を EspUsbDevice とどう合わせたかは [EspUsbDevice v3 との API の合わせ方](usb-espusbdevice-v3.ja.md) にあります。

## コントローラとドライバ（デバイス側）

USB のコントローラを持つ系列と、それぞれの IP の種類、ドライバです。
- 系列ごとのコントローラは、device-data の features.csv によります。
- IP の種類は、EVT の構造体の配置で分けています。

| IP | 系列 | ドライバ |
|---|---|---|
| USBFS（X035 型） | X035 / X033 | `CH32RVUsbDcdUsbfsX03x.cpp` |
| USBFS（USBOTG_FS 型） | H417 / H416 / H415 | `CH32RVUsbDcdUsbfsOtg.cpp` |
| 〃 | V203 / V208（PB6 / PB7） | 〃 |
| 〃 | V303 / V305 / V307 / V317、V205、L103 / M103、M030 | 〃 |
| USB（旧 IP） | V103 | `CH32RVUsbDcdUsbV103.cpp` |
| USBD（fsdev 型、CAN と共用） | V203 / V208 | `CH32RVUsbDcdUsbd.cpp`（`Usbd` を指定） |
| USBHS 第 1 世代 | V305 / V307 / V317 | `CH32RVUsbDcdUsbhs1.cpp`（`HighSpeed`、HSE が要る） |
| USBHS 第 2 世代 | H417 / H416 / H415、V205、X305 / X315、V407 / V467（2 基、2 基目は `HighSpeed2`） | `CH32RVUsbDcdUsbhs2.cpp`（HS には HSE が要る） |
| USBSS | H417 / H416 | `CH32RVUsbDcdUsbss.cpp` |
| 〃 | X315（デバイスのみ） | 〃（`SuperSpeed`） |

`Auto` は系列の既定 controller を選びます。必ずしも最速の controller ではありません。
端子・クロック・他機能との兼用を確認して選択します。選択規則の実装は
[CH32RVUsbDevicePort.h](../../libraries/CH32RVUsbDevice/src/internal/CH32RVUsbDevicePort.h) にあります。

## 48 MHz の作り方

48 MHz の作り方は系列ごとに違います（`CH32RVUsbDcdUsbfsOtg.cpp` の冒頭）。
- **V20x / V30x:** システムクロックの PLL（96 MHz）を、USBPRE で 2 分周します。
- **L103 / M103:** 方式は V20x / V30x と同じです。CPU Clock が 48 / 72 / 96 MHz（既定は 96 MHz）のときだけ作れます（8 MHz では `begin()` が失敗します）。
- **V205:** USBHS PLL を使います。HSE がなければ HSI を基準にします。
- **M030:** 固定倍率の PLL を立ち上げて使います。
- **H41x:** USBHS PLL を 10 分周します。

デバッガがクロックを書き換えたあと、コアが `SystemInit()` をやり直すと、USB の分周（USBPRE）が消えます。

USB の Full Speed が求める精度は ±0.25 % で、HSI は ±1.6〜2.5 % です。X035 は HSI で動くことを前提にした石です。

## H41x と SuperSpeed

H417 / H416 は USBSS（`CH32RVUsbDcdUsbss.cpp`）で、SuperSpeed のホストにだけつながります。
- **USBSS から USB 2.0 への自動の切り替えはしません。** USB 2.0 の線（USBHS、PB8 / PB9）は SWCLK / SWDIO と兼用なので、
  切り替えると、スケッチが頼んでいないのにプローブがつながらなくなるためです。USBHS は `HighSpeed` で選ぶ別のドライバです。
- **USBFS（PA11 / PA12）は `CH32RVUsbDcdUsbfsOtg.cpp`。** V20x / V30x の USBFS と同じレジスタ配置。
  `config.controller = CH32RVUsbController::FullSpeed` で選びます。48 MHz は USBHS PLL（HSE から）÷10。
- **書き込みは DFU で行えます（プローブ不要）。** H41x はプログラムを RAM で動かすので、動いているスケッチが
  自分の flash を書き換えられます。DFU_DETACH で DFU モード（DFU のインターフェースだけ）として出直し、
  `dfu-util -d 1209:0001 -D <sketch>.bin` の DNLOAD を flash の先頭から書いて、最後にリセットします。
  FS と SS のどちらでも同じです。
- **工場出荷のブートローダー（ROM の ISP）は、ソフトウェアからは入れません。**
  - 入る条件は、電源投入時に DP（PA12）が high で DM（PA11）が low のときです（評価ボードの説明書 §5）。
  - option byte の USER の bit6 / bit7（USBFSDLEN / USARTDLEN）が 0 だと、ISP は開きません。
  - BOOT_MODE を立ててリセットすると BOOT 域を通りますが、そこからはそのままスケッチが 0x08000000 から起動します
    （起動処理はこの経路でも動くようにしてあります）。
  - `enterBootloader()` は普通のリセットです。
- **USB 2.0 の線（USBHS）と SWD は同じピン（PB8 / PB9）です。**
  - 評価ボードでは、USB3.0-A の D+ / D− とデバッグ用ヘッダー（P3）に直結されています。
  - デバッグのピンを別のピンへ移す設定はありません。
  - USBHS のドライバは、AFIO_PCFR1 の SW_CFG = 100b で SDI を止めて、端子を PHY に渡します。次のリセットまで SWD は使えません。
  - USB3.0-A を PC に挿していると、ホストが D+ / D− を見て SWD を乱すため、プローブで書けません。そのため、
    書き込みは DFU で行い、プローブは USB を外した状態での復旧用と考えます（NRST を配線すれば
    `ch32rv --connect-under-reset` が使えます）。
- **USBSS の PLL は HSE を基準にします。** 25 MHz の水晶を前提にしており、HSE が立たなければ
  `begin()` が失敗します。
- **SuperSpeed の速さ（CH32H417、Linux の xHCI に直結）:** 32 KB の `transfer()` を完了のたびに出し直すと、
  バルク IN 246 MB/s、OUT 233 MB/s で、データはすべて一致しました。バルクのエンドポイントは bMaxBurst 3
  （4 パケット）で記述します。0 だと IN 205 MB/s、OUT 138 MB/s でした。同じ測り方で、FS は IN 1.0 MB/s、
  OUT 0.7 MB/s です。Vendor クラスの `write()` は 1 バイトずつ FIFO に入れるので、ここまでは出ません。
  `writeDirect()`（16 KB のバッファ 2 つを完了の通知から交互に）で IN 194〜206 MB/s、`onRxData()` に
  32 KB の受信バッファ（`configure()`）を与えて OUT 52 MB/s でした（受け取った側の `memcpy` が律速）。
- **SuperSpeed の転送は長くできます。** `transfer()` は `maxTransfer()` バイトまで受け付けます。ほかの USB の
  ブロックでは 65535、USBSS では転送の全体で、16 パケットの chain を割り込みの中で次々につなぐので、借用した
  `writeDirect()` も 1 本で出ます。CH32H417 で 192 KB 以上の転送ではバルク IN が 406〜415 MB/s でした（16 KB は
  156〜176 MB/s、64 KB はおおむね 361〜384 MB/s）。
- **等時のエンドポイントは、1 間隔に複数の burst（companion の Mult 1〜2）を出せます。** クラスの記述子の関数で、
  端点の記述子の前に `w.superSpeedBurst(maxBurst, mult, bytesPerInterval)` を呼ぶと、その端点の companion が
  bMaxBurst・Mult・wBytesPerInterval を名乗ります（SS 以外では何もしません）。1 回の `transfer()` が 1 間隔で、
  最大 (maxBurst + 1) × (mult + 1) = 48 パケット（48 KB）。USBSS に Mult の設定は無く、ドライバは 1 間隔を
  1 つの chain で出し入れし、最後のパケットに LPF を付けます（EVT の SS カメラも bMaxBurst 15・Mult 2）。
  バッファは 4 バイト境界に置いてください（ずれていると 1 パケットずつになり、間隔がそろいません）。
- **等時のパケットは、線で壊れても送り直されません（USB の決まり）。** SuperSpeed の IN で 1 つ壊れると、ホストは
  その間隔を失敗にし（Linux では -71 / EPROTO）、残りのパケットは次の間隔に入って短く届きます。その次の間隔から
  元に戻ります。間隔の先頭に続き番号を入れておくと、受け取る側で抜けが分かります。抜けてはいけないデータは
  バルクで送ってください（壊れた分はコントローラーが送り直します）。
- **SuperSpeed では、ドライバは共有 SRAM からだけ送ります（CH32H417 / H416、デバイスとホストの両方）。** 相手が
  壊れたパケットの再送を求めると、コントローラーは自分でメモリをもう一度読みます。このとき V5F の DTCM やフラッシュ
  からだと、ずれた所のデータを正しい CRC で送ることがあり、どちらの側にもエラーは出ません（ハードの不具合）。
  そのため、ほかの場所にあるバルク・割り込み・コントロールのデータは、共有 SRAM のバッファにコピーしてから送ります。
  CPU Core = V5F では静的変数もローカル変数も DTCM に載るので、速く送りたいバッファには `CH32RV_DMA_MEM` を付けるか、
  `malloc()` で取ってください。コピーなしで出ます。スケッチがコントローラーを直接動かすときも同じです。
- **USBSS にはシステムクロックの速さが要ります。** HSI の 25 MHz のまま動かしていたときは、DMA が
  リンクに追いつかず、EP0 IN の 96 バイト目以降で 32 バイトの塊が重複していました。既定の
  400 MHz（V3F と HCLK は 100 MHz）では、512 バイトまで正しく返ります。
- **手順の出どころ:** EVT の USBSS デモと、TinyUSB PR #3779 の実測による注意点に沿っています。
  ファイル冒頭にまとめてあります。

## エンドポイントと記述子

- Full のドライバ（X03x、V103、USBOTG_FS 型、USBD）は、どのエンドポイントも 64 バイトまでです。USBD はパケット用のメモリ 512 バイトを CAN1 と分け合います。
- V103 の USBFS で、エンドポイント 4〜7 の自動トグルが効くかは分かっていません（資料は EP1〜3 とも読めます）。
- ビルド時の上限はありません。クラスの数、HID クラスの数、構成記述子・HID の合成レポート記述子・BOS・
  Microsoft OS 2.0 の大きさは、どれも RAM に組み立てて置かず、ホストが読むときに EP0 のパケットごとに作るので、
  決まった上限がありません（エンドポイントの数はコントローラで決まります）。識別と名前の既定値も define では
  変えません（`CH32RVUsbDeviceConfig`、`setName()`、`vendorID()` などで実行時に変えます）。残っている define は、既定の
  DFU ランタイムをビルドから外す `CH32RV_USB_NO_DEFAULT_DFU` だけです。

### 費用の内訳（X035）

記述子（構成、HID の合成レポート、BOS、MS OS 2.0）は RAM に置かず、ホストが読むときに作ります。RAM に置くより
Flash は約 1 KB 多く、RAM は約 0.9 KB 少なくなります（RAM の少ない X035 に合わせた選択です）。
どのクラスを使っても1回だけかかるのは、コア（EP0・標準要求・記述子の組み立て、約 3 KB）、X035 のドライバ
（約 2.7 KB）、DFU ランタイムが連れてくる BOS / MS OS 2.0（約 1.8 KB）です。系列が届かない速度（X035 では
High / SuperSpeed）のための処理は、ビルドの時点で落ちます。キーボードのレイアウトは1種あたり約 1 KB です。

## Windows と MS OS 2.0

ベンダー（バルク）のインターフェースか DFU ランタイムがあると、デバイスは BOS ディスクリプタ（bcdUSB 2.10）を持ち、
次の2つを載せます。並べ方・ベンダーコード・既定の GUID は EspUsbDevice と同じなので、どちら向けに書いたホストの
プログラムも、そのまま相手を見つけられます。

- **Microsoft OS 2.0 ディスクリプタ**: Windows がベンダーと DFU のインターフェースに WinUSB をドライバのインストール
  なしで当てます。ベンダーには `DeviceInterfaceGUIDs`（ホストのアプリが探す GUID）も付けます。DFU ランタイムには
  それ専用の GUID（`CH32RV_USB_DFU_RUNTIME_GUID`）を付け、ch32rv はそれでインターフェースを開いて DFU_DETACH を送ります。
  - `config.deviceInterfaceGuid`: 製品ごとに自分の GUID を付けます（`{8-4-4-4-12}` の形。違うと `begin()` が
    `InvalidArgument`）。既定は EspUsbDevice と同じ GUID です。
  - `config.msOs20Layout`: `AUTO`（インターフェースが2つ以上ならサブセット形式、1つなら平らな形式）、`FLAT`、`SUBSETS`。
  - `config.msOs20CcgpDevice`: 1機能でも複合デバイスとして扱わせる。`config.msOs20VendorRevision`: 0 なら内容から
    自動で決まり、内容が変わると Windows が読み直します。
- **WebUSB**: `config.webusbEnabled = true` と `config.webusbUrl` で、Chrome などがデバイスを開けるようになり、つないだ
  ときにそのページを案内します。

Windows 11 のふるまい:

- 同じ VID:PID・シリアルのまま構成を変えても（1 機能と複合の切り替え、末尾に機能を足す、`MI_nn` の機能を入れ替える）、
  Windows は同じインスタンスのまま、ディスクリプタのとおりにドライバを当て直します。当て直さないのは、一度インストールに
  失敗して `ConfigFlags` に焼き付いたインスタンスだけです。
- `DeviceInterfaceGUIDs` は「無ければ書く、ベンダーのリビジョンが変われば更新する、消さない」です。残った値は列挙されず、
  害はありません。害が出るのは、GUID を変えてリビジョンを変えないときだけです（`msOs20VendorRevision` を 0 のままに
  すれば、内容から自動で変わります）。

## スタックの負荷

USB の処理は `ch32rv_usb_task()` が、コントローラにイベントがあるときだけ行います。何もしていないときの負荷は、X035 の `loop()` の 1 秒あたりの回数で、
USB なし 42.8 万回、USB あり 20.7 万回です。毎回処理する作りだと 7.8 万回まで落ちます。

起動時に USB を自動で始める仕組み（スケッチが USB を使わなくても書き込める形）は入れていません。`setup()` より前に始めても認識される時間は変わらず
（0.3〜0.5 秒）、USB を使わないスケッチにも費用がかかる（flash 約 11 KB、RAM 約 2.5 KB）ためです。

書き込みの入口（DFU ランタイム、1200bps タッチ）と、ブートローダーへの入り方は [書き込み経路の仕組み](upload-internals.ja.md) にあります。

## ファームウェア更新の仕組み

`CH32RVUsbDeviceDfu`、`CH32RVUsbDeviceMscFirmwareDisk`、Update ライブラリは、どれも同じコアの部品（`internal/ch32rv_update.h`、`ch32rv_flash.h` の staging と `ch32rv_flash_install()`）で書きます。
使わないスケッチには何もリンクされません。

費用（X035、`USBDevice.begin()` だけのスケッチとの差）: `CH32RVUsbDeviceDfu` は Flash +3.6 KB、
RAM +1.0 KB（うちコピーの処理 600 B は RAM で動くので両方に数える）と、最初のダウンロードでヒープから
`transferBytes`（既定 1 KB）。`CH32RVUsbDeviceMscFirmwareDisk` は MSC の RAM ディスクとの差で Flash +5.1 KB、
RAM +1.0 KB と `storage`。

### イメージの置き場所と入れ替え

**スケッチの後ろの flash に置いて、再起動のときに先頭へコピーします。** 理由:

- このコアの系列は、リセットで code flash の 0 番地（または system flash の工場ブートローダー）から起動します。
  ESP32 の OTA のような「次に起動する区画」を切り替える仕組みはありません。
  ローダーを置く形は、Remote Update を On にしたビルドだけです（[Remote Update の仕組み](remote-update.ja.md)）。この節は Off のときの動きです。
- 工場ブートローダーは system flash にあり、この入れ替えでは触りません（壊れない）。ただし入口が BOOT0 の端子や
  BOOT_MODE で、受け取るのは WCH の ISP プロトコルなので、動いているスケッチから「受け取ったイメージを書かせる」
  ことには使えません。
- 受け取る間は今のスケッチを一切変えません。flash の後ろ（staging）に書き、全部を確かめてから、最後の一歩として
  コピーします。壊れたイメージ・途中で切れた転送・取り消しは、今のスケッチのまま終わります。

staging は「スケッチの末尾を消去単位に切り上げた所」から「`CH32RV_FLASH_STORE` の領域の手前」までです
（`ch32rv_flash_staging_offset()` / `ch32rv_flash_staging_size()`、`Update.capacity()`）。保存領域は更新で消えません。
受け取れるイメージの大きさは、ほぼ「flash − 今のスケッチ」です。更新を受けるスケッチは flash の半分以下にします
（例: V203 の ANY は 32 KB なので、USB のスケッチではほとんど入りません。品番を選んで 64 KB にします）。
コピーは先頭から順に進み、上書きする staging の部分はコピー済みなので、staging と同じ大きさまでのイメージが入ります。

**確かめること**（`internal/ch32rv_update.h`）:

1. 書いたページを読み返して一致すること（書けなければ `UPDATE_ERROR_WRITE`）。
2. イメージの先頭がこのコアのリセットの入口（ベクタ表の 0 番の `j`、16 ビットの `c.j`、H41x の V5F のイメージの
   `csrci`）で、跳び先がイメージの中にあること（`UPDATE_ERROR_MAGIC_BYTE`）。テキスト、ELF、`.hex`、生の UF2 を
   イメージとして送ったものはここで断ります。最初のページで一度、終わりに実際の長さでもう一度確かめます。
3. 順に書く場合（DFU、`Update.write()`、`.bin` のドライブ）: 長さが揃い、staging の CRC-32 が受け取ったバイト列の
   CRC-32 と一致すること（`UPDATE_ERROR_VERIFY`）。
4. UF2: ブロックの family ID がこの系列のものであること、ブロック番号が全部そろったこと。
   同じブロックが 2 回来ても数えるのは 1 回で、書き込み済みのページを違う内容で上書きするものは断ります。

確かめないこと: イメージが**この品番**向けか（UF2 の family ID は系列の単位で、DFU には何もありません）、誰が作ったか
（署名）。更新の経路に届く人は誰でもイメージを入れられます。

**コピー**（`ch32rv_flash_install()`）は RAM（`.highcode`、約 0.5 KB。使うスケッチだけ）から、割り込みを止めて行い、
単位ごとに消去・書き込み・読み返しをして、合わなければ 3 回までやり直し、独立ウォッチドッグを給餌しながら進み、
最後にリセットします。かかる時間は系列の消去・書き込みの速さで、64 KB でおよそ 1 秒です。**この間に電源が切れると、
スケッチは書きかけになります。** 工場ブートローダー（BOOT0 / BOOT_MODE）とデバッグ線は code flash の外なので、
そこから書き直せます。窓付きウォッチドッグ（WWDG）を動かしているスケッチは、コピーの間に給餌されずにリセットします。
それ以外の再起動（電源、ウォッチドッグ、NRST）は、受け取ったイメージを忘れて今のスケッチで起動します。

**試すときは起動待ちを付けます。** 書きかけのイメージが、プローブの接続できない状態（端子の付け替え、眠る）で
止まることがあるので、ベンチで流すイメージには `CH32RV_BOOT_HOLD_MS` を付けます
（[起動待ち](../guide/upload-routes.ja.md#接続できなくなるイメージを試すとき起動待ち)。試験の usb-peer-firmware は自分で付けます）。

### DFU のダウンロード（`CH32RVUsbDeviceDfu`）

EspUsbDeviceDfu の Download mode にあたります。DFU mode（プロトコル 2）のインターフェースを最初から出すので、
DETACH なしでダウンロードできます。CAN_DNLOAD と WILL_DETACH で、manifestation tolerant ではありません。
ブロックはデータ段で書き、その後の GETSTATUS で結果を返します。空の DNLOAD の後の GETSTATUS で検査し、
dfuMANIFEST を返し終えたら（約 20 ms 後）バスから離れてコピーし、新しいイメージで起動します。

- 既定の DFU ランタイム（ch32rv の書き込み口の目印）は隣に残ります。dfu-util は DFU のインターフェースが 2 つあると
  どちらか決められないので、名前で選びます: `dfu-util -d 1209:0001 -a Firmware -D sketch.ino.bin`。
  `config.dfuRuntime = false` なら `-a` は要りません。`ch32rv boot dfu flash` は DFU mode の方を自分で選びます。
- 失敗は STALL ではなく DFU の状態で返します（EspUsbDevice と同じ番号）。イメージでない最初のブロック・書けない
  ページは errWRITE（3）、staging を超えるものは errADDRESS（8）、終わりの検査に通らないものは errVERIFY（7）。
  どれも今のスケッチのまま dfuERROR になり、CLRSTATUS で dfuIDLE に戻ります。途中の ABORT とバスリセットは取り消しです。
- `configure()`: `transferBytes`（wTransferSize、既定 1024、64〜4096）、`transferBuffer`（無ければ最初のダウンロードで
  ヒープから取る）、`downloadPollMs`、`manifestPollMs`。`onProgress()`、`onError()`、`onComplete()`（false で断る）、
  `restartWhenComplete(false)`（再起動をスケッチに任せる。`Update.restart()` か `CH32RV.restart()` で入れ替わる）。
- H41x の DFU_DETACH からの DFU mode（[H41x と SuperSpeed](#h41x-と-superspeed)）は、これとは別の経路で、flash の先頭へ直接書きます
  （staging も検査もありません）。

### UF2 のドライブ（`CH32RVUsbDeviceMscFirmwareDisk`）

EspUsbDeviceMscFirmwareDisk と同じ形です。小さな FAT12 のボリュームを見せ、そのデータ領域の後半は staging の flash
そのものです。`storage`（RAM）にはブートセクタ、FAT、ルートディレクトリと、ホストが置くファイル（`System Volume
Information`、`.fseventsd` など）のための場所だけを置きます。8 KB が目安で、4 KB が最小です。
ドライブの大きさは staging の 2 倍（UF2 のファイルはイメージの 2 倍）ですが、FAT も `storage` に置くので、
staging の大きい系列で `storage` が小さいと、FAT で表せる範囲までに縮みます（H417 の 920 KB の staging は 4 KB で
679 KB: UF2 はイメージ 339 KB まで、`.bin` は 679 KB まで。8 KB なら 2 倍の 1840 KB）。

- `.uf2`: 順不同で受けます。ブロックのアドレスは `0x08000000` 起点（または 0 起点）で、イメージは flash の先頭からの
  ものに限ります。family ID が違うブロックは最初の 1 つで断ります。全ブロックがそろったら検査して、約 0.5 秒後
  （ホストの最後のコマンドに答えてから）再起動します。
- `.bin`: 先頭がリセットの入口なら受け、順に書かれることを求めます（戻る書き込み・飛ばす書き込みは更新ごと失敗）。
  終わりは、ディレクトリエントリの長さに届いたときか、ドライブを取り出したときです。
- どちらでもないもの（誤ってコピーしたファイル、ホストのメタデータ）は無視します。
- 失敗は `onError()` に `CH32RV_UPDATE_*`（UF2 の family 違いは `CH32RV_UPDATE_UF2_FAMILY` = 30、ブロックの配置が
  先頭からのイメージにならないものは 31、`.bin` の順序違いは 32）で知らせ、`lastError()` にも残ります。

### UF2 の family ID

[microsoft/uf2 の一覧](https://github.com/microsoft/uf2/blob/master/utils/uf2families.json)に
WCH のものは 2 つだけです。載っている系列はその ID を使い、無い系列はこのコアで決めました（一覧の ID と重ならない値。`ch32rv_flash.h` の `CH32RV_UF2_FAMILY_ID`）。

| 系列 | family ID | 出どころ |
|---|---|---|
| V203 / V208 / V205 / V303 / V305 / V307 / V317 | `0x699B62EC` | 一覧（"WCH CH32V2xx and CH32V3xx"） |
| V407 / V467 | `0x7B8C32A7` | 一覧（"WCH CH32V407 and CH32V467"） |
| V103 | `0x5C1A4E6B` | このコア |
| L103 / M103 | `0x2E97D0C3` | このコア |
| X035 / X033 | `0x8F3B26A1` | このコア |
| X305 / X315 | `0x46D8E15F` | このコア |
| M030 | `0xB2709C34` | このコア |
| H415 / H416 / H417 | `0xD5E3A87A` | このコア |
| V002〜V007 / M007（USB なし。`Update` で UART などから） | `0x1F64C9E2` | このコア |

一覧の `0x699B62EC` は V203 から V317 までをまとめているので、V203 のイメージを V307 のドライブに入れることは
family ID では防げません（リセットの入口の確認は通ります。品番を確かめるのはスケッチの責任です）。

## サスペンドとレジュームの信号

デバイスの側（`remoteWakeup()`）:

| コントローラ | レジュームの信号 |
|---|---|
| USBD（V20x） | CNTR.RESUME |
| USBFS（X035 / X033） | プルアップを D+ から D- へ 8 ms 移す（EVT の USBFS_Send_Resume） |
| USBFS（V20x / V30x / L103 / V205 / H41x の OTG_FS の配置）、V103 の USB | UDEV_CTRL の LOW_SPEED を 8 ms 反転する（K 状態。EVT の USBFS_Send_Resume。V103 は同じレジスタで、EVT に例が無い） |
| 第 1 世代 USBHS（V30x） | SUSPEND レジスタの DEV_REMOTE_WAKEUP |
| 第 2 世代 USBHS | WAKE_CTRL |
| USBSS | U3 からの復帰（LINK_TX_UX_EXIT） |

ホストの側（CH32RVUsbHost の `suspend()` / `resume()` / `onRemoteWakeup()`）は、コントローラごとに次の信号を使います。

| コントローラ | サスペンド | レジュームの信号 | 相手のウェイクアップの受け取り |
|---|---|---|---|
| USBFS（3 つの配置） | SOF を止める | BASE_CTRL の SYS_CTRL を 11 にして K を 20 ms、01 で SE0（EOP） | サスペンドの割り込みで、D+ / D- が K のとき |
| 第 1 世代 USBHS（V30x） | SOF を止め TX_BUS_SUSPEND | TX_BUS_RESUME（ハードが K を 30 ms） | サスペンドの割り込みで、SUSPEND の LINESTATE が K のとき |
| 第 2 世代 USBHS | PORT_CTRL の SET_PORT_SUSP | CLR_PORT_SUSP | PORT_CHG の SUSP で、PORT_ST の SUSP が落ちたとき |
| USBSS | LGO_U3（H416 / H417 のリンクは U3 に入らず、`suspend()` は `Timeout` で失敗） | LINK_TX_UX_EXIT | U3 から U0 へ |

USBFS は、SOF の再開だけでは RP2040 が起きず、低速の bit や GPIO では K が出ません（V205）。

試験は、バスの手順そのもの（suspend・resume・リモートウェイクアップ）なので、PC ではなくピアを相手にします
（実転送の試験だけを PC 相手にします）。ホストの側は usb-peer-host-power（DUT がホスト、Pico / P4 /
CH32RV がデバイス）。デバイスの側は usb-peer-power（DUT はリモートウェイクアップを宣言する tests/sketch_support/usb_contracts）。
サスペンドをかけられるピアは CH32RVUsbHost だけで、それも USB 2.0 の口に限ります（SuperSpeed の口は止められません）。

## ホストのスタック

- 開いているエンドポイントごとに転送を持ち、NAK は次のフレームで再試行します。列挙はルートポートとハブのポートを
  ノンブロッキングの状態機械で進めます。
- 列挙は、ポートをリセットして 3 回まで試します。ルートポートでは、3 回とも答えなかった装置も、つながっている間は
  2 秒ごとに試し直します。起動の途中の装置や、デバッガが止めている装置は、後で答えるからです。また、その装置が
  すばやく再起動すると、切断として見えないことがあります（実機: 書き込み中の RP2040 が、再起動の後もそのまま
  残った）。ハブの先では、ハブのポートの変化で試し直します。
- ドライバは、USBFS の仲間が `CH32RVUsbHcdUsbfs.cpp`、USBHS が `CH32RVUsbHcdUsbhs1.cpp` と `CH32RVUsbHcdUsbhs2.cpp`、USBSS が `CH32RVUsbHcdUsbss.cpp` です。
  スタックとの境は `internal/CH32RVUsbHcd.h` の表で、リンクされるのはスケッチが選んだ口のものだけです。
- 対向試験は [USB の対向試験](../../tests/peer/usb/README.ja.md) にあります。
