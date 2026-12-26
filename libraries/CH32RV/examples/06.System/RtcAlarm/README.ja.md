# RtcAlarm

[English](README.md)

暦としての RTC、そのアラーム、アラームまでの休止、起動を数えるバックアップレジスタを示します。必要なのは UART 接続だけです。RTC の無いチップ（V003・V00x・M030・X033/X035）では、その旨を表示し、電源投入からの時刻だけを表示します。

## 操作

1. ターミナルを開いてボードをリセットします。リセット理由、起床の理由、バックアップレジスタ 0 の起動の回数（リセットのたびに 1 増える）を表示します。
2. 電源を切ったあとの RTC は 1970 から始まるので、そのときは 2026-01-01 に合わせます。日時を表示し、10 秒ごとに `Alarm at` と日時を表示します。
3. `s` を送ると、次のアラームまで眠り（`enableAlarmWakeup()`、`lightSleep()`）、結果と起床の理由（3、`CH32RVWakeupCause::Alarm`）を表示します。

## API と改造時の注意

暦は arduino-esp32 と同じ POSIX の時刻です: `time()`、`localtime_r()`、`strftime()`、`mktime()`、`settimeofday()`（SNTP の `configTime()` でも合う）。`CH32RV.setAlarm(when, callback)` は `time()` の秒か、地方時の `struct tm` を取ります。コールバックは割り込みの中で 1 回、時刻のあと 1 秒以内に呼ばれます（RTC は秒で数える）。ここでは印を付けるだけにし、次のアラームは `loop()` で設定します。アラームは 1 つで、`setAlarm()` を呼び直すと置き換わります。

RTC は内蔵の LSI で動き、最初の起動でコアがその速さを測ります。1 日に数秒〜のずれを見込んでください。バックアップレジスタは 16 ビットの語（`getBackupRegisterCount()` 個）で、H41x と X305/X315 ではリセットでだけ残る RAM です。`enableAlarmWakeup()` と `deepSleep()` は、スタンバイのある系列ではスタンバイで眠り、`setup()` から始まります。そのときコールバックは呼ばれず、`getWakeupCause()` がアラームで起きたことを返します。

## 実行前の準備

ボードと正確な Part Number を選びます。ログはハードウェア `Serial` の 115200 baud・8N1 です。アダプタ RX をボード TX、アダプタ TX をボード RX へ接続し、GND を共通にします。I/O 電圧を合わせてください。SWD でつないだデバッガは、眠っている間にチップを見失うことがあります。

生成された `sketch.yaml` にビルド profile があります。ビルド成功は配線や実機動作の確認とは別です。[ビルド規則](../../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../../docs/guide/upload-routes.ja.md)も参照してください。
