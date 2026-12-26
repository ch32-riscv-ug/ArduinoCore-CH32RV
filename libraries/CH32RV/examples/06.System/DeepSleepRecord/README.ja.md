# DeepSleepRecord

[English](README.md)

2 秒ごとに起きて電源電圧を 1 回測り、`CH32RV.deepSleep()` で眠ります。測った値は眠っている間も RAM に残し、10 回たまったところでまとめて出します。必要なのは UART の接続だけです。

## 操作

リセットすると、3 秒待ってから測り始めます。約 20 秒ごとに、次の 2 行が出ます。

```
3298, 3301, 3301, 3298, 3301, 3301, 3301, 3298, 3301, 3301 mV
Starting afresh; awake for 3 s (upload now if you want to)
```

起動時の状態によっては、最初の 1 組だけ、前に残っていた値の続きから始まります。V103 と V30x の一部の石は RAM を残せないので、`This chip cannot keep its RAM in deepSleep()` と出して止まります。CH32M030 は電源電圧を測れないので 0 が並びます。

## API と改造時の注意

- `CH32RV_NOINIT` を付けた変数は、起動時に初期化されません。`deepSleep()` から起きると `setup()` から始まり、付けていない変数は初期値に戻ります。
- **目印（`marker`）を必ず確かめてください。** 電源を入れた直後は、何が入っているか分かりません。構造体の形を変えたときは、目印の値も変えます。古いスケッチが残した値を読まずに済みます。
- `CH32RV.keepRamInDeepSleep()` は次の `deepSleep()` 1 回だけに効きます。起きたら、眠る前にもう一度呼びます。
- 残せるのは RAM の先頭から最大 32 KB です。RAM を残す間は、休止の電流が少し増えます。
- 電源が切れると消えます。電源が切れても残したい値は、[フラッシュへの保存](../../../../../docs/guide/flash-store.ja.md)を使います。
- 短い間隔で測るだけなら、変数がそのまま残る [SleepLogger](../SleepLogger/README.ja.md)（`lightSleep()`）のほうが簡単です。

## 実行前の準備

ボードと正確な Part Number を選びます。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。I/O 電圧を合わせてください。休止の種類の選び方は[休止と時刻](../../../../../docs/guide/low-power-and-time.ja.md)にあります。

書き込み直すときは、起きている 3 秒の間に始めます。間に合わないときは、リセットしながら書き込みます。

生成された `sketch.yaml` にビルド profile があります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)も参照してください。
