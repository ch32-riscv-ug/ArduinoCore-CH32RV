# ログ出力（log_e 〜 log_v）

コアと同梱のライブラリが、うまくいかなかった理由をログで出せます。普段は使わず、動かない理由を調べるときに
**ツール → Core Debug Level** を上げて書き込みます。書き方とメニューは arduino-esp32 と同じです。

```
[   500][E][HardwareSerial.cpp:724] begin(): Serial2: 10 baud is out of reach (549 .. 4500000)
[   512][I][MySketch.ino:7] setup(): sketch info 42
```

`[起動からの ms][レベル][ファイル:行] 関数(): メッセージ` の形です。

## レベル（Core Debug Level）

| 項目 | 出るもの |
|---|---|
| None（既定） | 何も出ない。ログのコードは全部消え、大きさは使わないときと 1 バイトも変わらない |
| Error | `log_e` |
| Warn | `log_e`・`log_w` |
| Info | 上に加えて `log_i` |
| Debug | 上に加えて `log_d` |
| Verbose | 全部（`log_v` も） |

スケッチからも同じ関数で出せます（`log_i("value %d", n);`）。書式は `printf` と同じです。

## 出力先

**最後に `begin()` した Serial 系**に出ます。Serial・Serial1〜・SerialUSB・SerialDMSeq・SerialRTT・SerialSDI・
SerialDMDATA のどれでも構いません。

- 特定の口に固定するときは `Serial1.setDebugOutput(true);`。後で別の口を `begin()` しても変わりません。
  `setDebugOutput(false)` でその口へのログを止めます。
- どの口も `begin()` していない間と、出力先の口を `end()` した後は、ログはどこにも出ません。
- `begin()` に失敗した口は出力先になりません。その失敗のログは、それより前に開いた口に出ます。

## 費用と注意

- Error 以上にすると、printf の書式処理が入るので flash が約 2.6〜2.8 KB 増えます（V003・V203、2026-12-01 測定）。
  スケッチがすでに `printf` を使っていれば、この分は増えません。ログ 1 か所あたり約 50 バイトです。
  V003 などの小さい石では、調べ終わったら None に戻します。
- ログは口の普通の `write()` で書くので、その口の書き込みと同じだけ待ちます。割り込みの中からは出さないでください。
