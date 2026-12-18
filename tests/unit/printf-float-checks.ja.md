# printf と浮動小数を確かめた記録

[English](printf-float-checks.md)

[printf と浮動小数](../../docs/guide/printf-float.ja.md) の書式化・読み取り・時刻の関数を確かめた記録です。

- **PC での試験**（`tests/unit/test_core_format.py`）：メニューの組み合わせ（Float は、整数で行う手順と float で行う手順の両方）の 6 通りそれぞれで、PC の `snprintf` と出力を比べました（380〜500 件）。
- **float の計算を整数で行う手順**：float で計算する元の手順と、PC で出力を突き合わせました。
  - 乱数の 200 万個の値 × 桁数 0〜12 × 書式 4 通り（1 億 400 万件）で全件一致
  - float の全ビットパターン（約 43 億）を 2 桁と 6 桁で表示し、全件一致
  - V003、X035、V307 の実機で、6 万件の出力のハッシュが PC と同じ
- **時刻の関数**：newlib 4.5 のソース（`strftime.c`、`gmtime_r.c`、`tzset_r.c`）を PC でコンパイルして、コアのものと突き合わせました。
  - `strftime()`：乱数の日時と書式（全部の変換、`0` `+` と幅、`E` `O`、出力先の大きさ）3000 万件で全件一致。`tests/unit/test_core_strftime.py` に newlib の出力を表で残しています
  - `gmtime_r()`：3000 万件で全件一致。試験では PC の `gmtime_r()` と 300 万件比べます
  - `tzset()`：壊れた文字列を含む TZ 300 万件で、名前、時差、夏時間の規則まで全件一致。試験には 47 件を表で残しています
  - X035 の実機で、夏時間のある TZ（CET、AEST）と JST の 9000 件の `gmtime_r()`、`localtime_r()`、`strftime()` の出力のハッシュが、newlib のものと同じ。V003 でも同じハッシュ
- **`%lld`**：PC の `snprintf` と、端の値と乱数 2000 件で比べました。
- **parseFloat の PC での試験**（`tests/unit/test_core_parse_float.py`）：3 通りの計算それぞれで、30 万件の入力を PC の `strtof` と比べました。
  - `double`：全件一致
  - `int`：12 桁以上の 3 件が 1 ビットずれ
  - `float`：約 15% が 1 ビットずれ（2 ビット以上のずれはなし）
- **実機**：V003、X035、V307 で確かめました。
  - Double の選択肢の `Serial.print`、`String(float)`、`dtostrf()` は、コアの書式化に置き換える前と 1 文字も変わりませんでした。
  - Float の選択肢の出力は、3 系列で同じでした。
  - `snprintf` の切り詰めと戻り値、`printf()` と `puts()` の順番を確かめました。
  - `parseFloat` の 30 の入力を、3 系列それぞれで `double`、`int`、`float` に通しました。float のビットは、PC で同じ計算をしたものと全部一致しました。
