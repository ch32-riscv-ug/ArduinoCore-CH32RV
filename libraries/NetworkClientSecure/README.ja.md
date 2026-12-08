# NetworkClientSecure

[English](README.md)

Network ライブラリの `NetworkClient` の上の TLS です。API は ESP32 の Arduino コア 3.x の `NetworkClientSecure` に合わせています。中身は Mbed TLS 4.1(長期サポート版、2029 年 3 月まで)で、選んだ理由は [docs/network-stack.ja.md](../../docs/network-stack.ja.md) にあります。

## 対象と今の状態

- 対象は CH32V307 / V317、V407 / V467、H415〜H417 です。Flash と RAM の量と、乱数の周辺回路(RNG)があることが条件です。ほかの系列ではエラーで止まります。
- 動作は、PC 上で openssl のサーバーを相手に確かめています(`tests/unit/network`)。
  - つながること: ECDSA の鎖と RSA の鎖、根の証明書、バンドル、クライアント証明書。それぞれ TLS 1.3 と 1.2 で、1.3 だけ、1.2 だけのサーバーも含みます。
  - 拒むこと: 違う根、名前の違い、バンドルに無い根、同じ名前の別の鍵の根。
- 実機: ベンチの `eth` の試験で、CH32V407 と CH32H417 の HTTPS が ECDSA と RSA の証明書で通ります(CA で確かめ、違う CA を断る)。例は [HttpsGet](examples/HttpsGet/README.ja.md) と [MutualTlsClient](examples/MutualTlsClient/README.ja.md)（クライアント証明書。CH32V307 で手元のサーバーと確かめた）です。
- **V307 の RAM:** ハンドシェイク中のヒープが 30〜40 KB、スタックが 4.4 KB 以上要ります。ボードメニューの Flash / RAM Split で RAM を増やせますが、試験の eth のスケッチ(lwIP と Ethernet のバッファ込み)は、224k_96k でも 192k_128k でも収まりませんでした(2026-11-03)。足りないときは、`connect()` が失敗し、`lastError()` が -0x7F00(MBEDTLS_ERR_SSL_ALLOC_FAILED)か -141(PSA_ERROR_INSUFFICIENT_MEMORY)を返します。
- **スタックの余白:** TLS のセッションが生きている間、ヒープはスタックから 6 KB(`NETWORK_TLS_STACK_MARGIN`、`build_opt.h` で変えられる)離れた所で止まります。ハンドシェイクの深いスタックがヒープを上書きして、黙って壊れる(最初のレコードが MAC エラーになる)のを防ぐためです。代わりに、メモリー不足として失敗します。

## 使い方

```cpp
#include <NetworkClientSecure.h>

NetworkClientSecure client;

void setup() {
  // ETH などでつないだあと
  configTime(9 * 3600, 0, "pool.ntp.org");   // 証明書の期限を確かめるため(下の「期限」)
  client.setCACert(rootCaPem);               // または setCACertBundle(x509_crt_bundle, x509_crt_bundle_len)
  if (client.connect("example.com", 443)) {
    client.print("GET / HTTP/1.0\r\nHost: example.com\r\n\r\n");
  }
}
```

- `setCACert(pem)`: 根の証明書(PEM)で確かめます。
- `setCACertBundle(bundle, size)`: ESP-IDF の形式のバンドル(根の名前と公開鍵の並び)で確かめます。ESP32CertBundle の `x509_crt_bundle` がそのまま使えます。
- `setInsecure()`: 確かめません。試験の用途だけにしてください。
- `setCertificate(pem)` / `setPrivateKey(pem)`: クライアント証明書を求めるサービス(AWS IoT など)向けです。
- どれも、文字列やバンドルをポインタで持ちます。接続の間は残しておいてください。
- `lastError(buf, size)` は、ESP32 と同じく Mbed TLS の誤りの番号を返し、`buf` にその文を書きます(`-0x7780`。`build_opt.h` で `MBEDTLS_ERROR_C` を付けると Mbed TLS の文になり、8.6 KB 増えます)。`verifyFlags()` は証明書の検証の印(`MBEDTLS_X509_BADCERT_...`)です。

## 動きの決まり

- TLS 1.2 と 1.3 です。既定では両方を名乗り、サーバーが選びます(1.3 を話すサーバーとは 1.3、1.2 だけのサーバーとは 1.2)。`setTlsVersions(min, max)` で絞れます。決まった版は `tlsVersion()` で分かります(0x0303 が 1.2、0x0304 が 1.3)。
- 鍵交換は ECDHE(X25519、P-256、P-384)、証明書は ECDSA と RSA(PKCS#1 v1.5、PSS)、暗号は AES-GCM と ChaCha20-Poly1305 です。
- **期限:** 証明書の期限は、時計が合ってから(2025 年以降を指してから)確かめます。`configTime()` の SNTP や、RTC から `settimeofday()` で合わせてください。合う前は期限を判断できないので、期限を理由には拒みません。
- **乱数:** 鍵は、チップの RNG から作ります。RNG が誤りを返し続けたときは、弱い乱数で続けず、接続を失敗にします。
- **時間:** ハンドシェイクの公開鍵の計算は、144 MHz で 1〜6 秒かかる見込みです(証明書の種類による)。既定の上限は 120 秒です(`setHandshakeTimeout()`)。待つ間も、ネットワークは回ります。
- V407 / H41x では、楕円曲線の計算を速くする設定にしています(Flash が約 6 KB、ヒープが約 2.5 KB 増え、検証が約 1.5 倍速くなります)。

## 大きさ(2026-10-21、ビルドだけ)

HTTPS の GET をするスケッチ(Network ライブラリ込み)の値です。

| | V307 | V407 | H417 |
|---|---|---|---|
| Flash | 207.8 KB | 206.4 KB | 214.3 KB |
| 静的な RAM | 29.6 KB | 69.3 KB | 69.9 KB |

- TLS 1.3 にかかる分は、Flash が約 15 KB、静的な RAM が 28 バイトでした。
- ハンドシェイク中のヒープは 30〜41 KB です(PC での値)。1.3 を入れたことによる増加は 0.5 KB 以内でした。

## ライセンス

Mbed TLS は Apache-2.0 です(`src/mbedtls-src/LICENSE`)。取り込んだ版とファイルのハッシュは `vendor/mbedtls.lock.toml` にあります。
