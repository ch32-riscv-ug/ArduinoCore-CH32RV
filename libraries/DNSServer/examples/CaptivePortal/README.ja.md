# CaptivePortal

[English](README.md)

PC を直接つなぐボードです。アドレスを配り（DHCP サーバー）、どの DNS 名にも自分のアドレスを答え（[DNSServer](../../README.ja.md)）、ページを 1 つ出します（WebServer）。PC でどの `http://` の名前を開いても、ボードのページになります。

## 必要なものと配線

- Ethernet の MAC を持つボード（V208、V307 / V317、V407 / V467、H415〜H417）。RJ45 を PC に直接つなぎます（DHCP サーバーのある LAN にはつながないでください。このボードも配るので、アドレスが混ざります）。
- PC のその口は、アドレスを自動で取る設定（DHCP）にします。
- シリアルモニタは `Serial`、115200 baud。

## 操作と期待する結果

1. 書き込んで、PC をつなぎます。PC は 192.168.4.2 からのアドレスと、DNS サーバー 192.168.4.1 を受け取ります。
2. PC のブラウザで `http://anything.example/some/path` のように、好きな名前を開きます。

```text
Plug a PC in and open any http:// name; this board is 192.168.4.1
```

ブラウザには `You asked for anything.example/some/path` と起動からの秒数が出ます。`https://` の名前は開けません（証明書が合わないため）。PC がほかの口でインターネットにつながっていると、そちらの DNS が使われることがあります。確かめるときは `nslookup anything.example 192.168.4.1` が 192.168.4.1 を返します。

## API と処理の流れ

| API | この例での使い方 |
|---|---|
| `ETH.config()` / `ETH.dhcpServer(true)` / `ETH.dhcpDns()` | 固定のアドレスで、アドレスを配り、自分を DNS サーバーとして伝える。 |
| `dns.start(53, "*", address)` | すべての名前に `address` を答える。`loop()` で呼ぶものは無い。 |
| `server.onNotFound()` | どのパスにも同じページを返す。`hostHeader()` が開かれた名前。 |

名前を 1 つだけにするときは `dns.start(53, "board.lan", address)` です。その名前（と `www.board.lan`）だけに答え、ほかは「無い」と返します。
