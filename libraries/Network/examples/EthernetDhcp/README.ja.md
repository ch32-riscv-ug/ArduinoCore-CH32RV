# EthernetDhcp

[English](README.md)

Ethernet のアドレスの決め方を扱います。DHCP で起動し、期限までに答えが無ければ固定アドレスに切り替えます。動いている間も、シリアルから DHCP と固定を切り替えられます。DHCP サーバーには、ホスト名 `ch32rv-dhcp` を伝えます。リンクとアドレスを表示するだけなら [EthernetStatus](../EthernetStatus/README.ja.md) です。

## 操作

シリアルモニタで、行の終わりを改行にしてコマンドを送ります。

| コマンド | 動き |
|---|---|
| `dhcp` | DHCP にする（アドレスを手放して、聞き直す） |
| `fixed` | 固定アドレス（`FIXED_IP` など）にする |
| `show` | リンクと今のアドレスを表示する |

```text
Host name ch32rv-dhcp
Mode: DHCP (type dhcp, fixed or show)
Link up
DHCP 192.168.1.82/24  gateway 192.168.1.1  DNS 192.168.1.1
fixed
Mode: fixed
Fixed 192.168.1.200/24  gateway 192.168.1.1  DNS 192.168.1.1
dhcp
Mode: DHCP
Address lost
DHCP 192.168.1.82/24  gateway 192.168.1.1  DNS 192.168.1.1
```

- DHCP サーバーが 10 秒（`DHCP_WAIT_MS`）答えないと、`No DHCP answer: falling back to the fixed address` を出して固定アドレスにします。`dhcp` でまた DHCP を試します。
- ケーブルを抜くと `Link down` と出ます。DHCP のときはアドレスを手放し（`Address lost`）、挿し直すと聞き直します。固定のときは、同じアドレスのまま戻ります。

## API と改造時の注意

- `ETH.config(ip, gateway, mask, dns)` で固定、`ETH.config()`（全部 0）で DHCP です。`begin()` の前でも後でも呼べます。後で呼ぶと、動いているインターフェースのアドレスがすぐ変わります。
- `FIXED_IP` は、手元のネットワークで DHCP が配る範囲の外の、空いているアドレスにしてください。ほかの機器と同じアドレスにすると、両方の通信が乱れます。
- `ETH.setHostname()` は `begin()` の前に呼びます。名前は DHCP の option 12 で送られ、多くのルーターの接続機器の一覧に出ます。

## 実行前の準備

Ethernet の MAC を持つボードを選び（V208、V307 / V317、V407 / V467、H415〜H417）、RJ45 をネットワークにつなぎます。シリアルはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。

[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
