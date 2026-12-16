# ライブラリの試験

同梱ライブラリの機能を実機で確かめる case の説明です。ライブラリの README には使い方と制約だけを書き、試験の中身はここに置きます。
case は [tests の README](../README.ja.md) の入口から流します。

## CH32RVComparator

selfapi::test_comparator: 板の触らない端子を除いた最初の + / - を GPIO で駆動し、`read()` と出力端子の割り込み
（2 回の変化）を見る。内部基準のある H41x は、+ を基準（電源の半分）とも比べる。V205・X035・H417 で確認。

## CH32RVDac

`analog::test_dac_waves`（tests/instrumented/analog）が、三角波・ノイズ・サンプルの再生を、同じ石の ADC で読み戻して
範囲・変化の数・タイマーの速さを判定します。`analog::test_dac_both` は、`playBoth()` の逆向きの方形波を ADC1 と ADC2 の同時変換で読み、
どの回も 2 つの和が保たれる（同時に変わる）ことを確かめます。

## CH32RVDfsdm

periph::test_dfsdm: CKOUT（2 MHz、WireSkein で判定）と DATIN。データの列はプローブの PWM で作ります。High 保持で +64^3、Low 保持で -64^3 ちょうど（sinc3、オーバーサンプリング 64）、10 kHz・デューティー 1/4 と 3/4 で平均がその -1/2 と +1/2、サンプルが sampleRate() で来てオーバーランなし。フィルター 1 だけ、1 本の線を 2 つのフィルターで（立ち上がりと立ち下がり）、プローブの 1 MHz を CKIN のクロックにした場合も見ます。H417 で合格（PE9 / PD6 / PD7）。periph::test_dfsdm_detectors: High 保持でウォッチドッグ（±フルスケールの 1/2）の高のビット（広くすれば何も無し）、最大最小とも +full、200 ビットで短絡。Low 保持で低のビット、-full、短絡。10 kHz の方形波では短絡なし（H417）。マイクはつないでいません。H415 / H416 はビルドだけです。

## CH32RVEcdc

`selfapi::test_ecdc`（tests/instrumented/selfapi）が、FIPS-197 の C.1〜C.3（AES-128 / 192 / 256）と GB/T 32907 の A.1（SM4）の
暗号化と復号、3 ブロックの ECB、NIST SP 800-38A の F.5.1（AES-128 CTR）を、32 バイト境界・1 バイトずれ・16 バイトずれ・
50 バイト・同じバッファで確かめます。

## CH32RVGpha

`selfapi::test_gpha`（tests/instrumented/selfapi）が、塗りつぶし・変換つきのコピー（両向き）を CPU の計算と完全に、合成を
−3〜+1 の幅で比べ、四角の外を壊していないことも確かめます。

## CH32RVLogicOutput

`tests/instrumented/logicout`: ポートの 4 本に 10 kS/s のカウンターを出し、プローブが取り込んで WireSkein が各線の周波数（10000 ÷
2^(k+1) Hz）とデューティを判定します。ぐるぐる回す形、半分を詰め直す形、止めた後（Low）。上の速さもここで数えます。

## CH32RVLowPowerTimer

periph::test_lptim: ラベル付きの線のうち LPTIM の CH1 の端子（DUT が lptfind で探す）にプローブの PWM を入れ、バスのクロックの周期の数、LSI の速さ、標本化と非同期の数え（1 kHz・10 kHz）、LSI の周期での lightSleep() からの起床を DUT が数えた値で判定する。

## CH32RVLtdc

periph::test_ltdc: HSYNC・VSYNC・DE と R・G の 1 本ずつを取り込み、WireSkein で同期の周期とデューティー、DE と色の線のずれ、もう一方の色が Low のままかを判定します（背景だけ、色のレイヤー、背景の上の透明なレイヤー）。

## CH32RVOpamp

selfapi::test_opamp: 板の触らない端子を除いた最初の + / - / 出力で、+ と - を GPIO で駆動し、開ループの出力を
analogRead で読む。PGA のある系列は最低の倍率でも同じく。V003（試験用の板では + の端子が全部触らない端子）と
L103 以外の、V006・V203・V205・V407・X035・H417 で確認。

## CH32RVQspi

periph::test_qspi: 1 つ目のフラッシュの SCK・CS・IO0・IO1 の 4 本の線で、消去（20）・書き込み（02）・2 線の書き込み（A2）・高速読み出し（0B、ダミー 8）・2 線の読み出し（BB、ダミー 4）を WireSkein の qspi で段ごとに判定（相手は無く、IO はプローブのプルアップで ff）。

## I2S

spi::test_i2s: 出力を 3 本のラベル付きの線で取り込み、WireSkein の i2s で判定（16・32 bit の Philips、24 bit の左詰め・右詰め、16 bit モノラル。8 フレームの乱数が続けて出ること、32 kHz の 1 % 以内、スロットの BCLK 数）。spi::test_i2s_input: プローブの PWM を SD に入れ、DUT が読んだスロットの 1・0 の割合と立ち上がりの数を PWM と比べる。V30x・V4x7 はビルドのみ（ベンチの線が I2S の組み合わせにならない）。spi::test_sai: SAI のブロック B の SCK と SD（FS はベンチの線に無い）で、SCK が sampleRate() x 枠のビット数の方形波（16 bit 標準、TDM 4 x 16 と 8 x 32）を WireSkein で判定し、入力はプローブの PWM を test_i2s_input と同じく読む（H417）。SD のビット列を一度解読し、サンプルが順に全部出ていることも確かめた。periph::test_i2s_pdm_rx: `I2S_MODE_PDM_RX` の 16 kHz。プローブの PWM でデータの列を作り、デューティー 1/4・3/4 でモノラルとステレオの両スロットの平均が 32767 の -1/2・+1/2、オーバーランなし、CKOUT は WireSkein で判定（H417）。

## SoftPWM

signals::test_soft_pwm: 2 本の線に 25 % と 75 % を出し、WireSkein で 60 Hz とデューティを判定。
