# TODO

決まったことは ADR や各文書に移し、ここからは消します。

この TODO は個別の検討事項と予備調査を保持します。

作業の順番は「進める順番」の節。未実装の機能の表は [未実装の機能](docs/reference/unimplemented.ja.md)、コアの範囲は
[プロジェクトの対象](docs/dev/project-scope.ja.md) にあります。

## 進める順番（12-18 ユーザー）

正式リリースは版が 1 になるだけで、互換も含めて何も約束しない（版 1 の後も名前や既定値は変えてよい）。絶対に要るものは実装済み。
あとはできるだけ実装していき、どこかでユーザーが正式リリースする。作業はこの一覧の上から 1 つずつ直列に。新しい公開 API は、
試作して数（flash・RAM・時間）と案を出し、合意してから本体に入れる。配線や機材が要るものは実装と試験の案まで作って「配線待ち」。
未実装の一覧（docs/reference/unimplemented.ja.md）は機能の表で、作業の順番はここで持つ。

- [ ] 1. 【12-20 除外: 残りは SS の線の約 0.5 % の誤り。12-19 に時間がかかりすぎるとして止めた探索】デバイスの suspend / resume・リモートウェイクアップの試験（未実装の優先 1。CH32RVUsbHost の suspend() で眠らせる
  CH32RV どうしの対向。usb-peer-power の case を作る）
  12-18: case usb-peer-power を入れた（DUT は usb_contracts に power / wake、相手は device/peer_ch32rv に suspend / resume /
  power と onRemoteWakeup。Pico・S3・P4 の相手は suspend が無いので飛ばす）。ビルド（X035・H417、警告なし）と単体試験は通る。
  12-19: H417 同士の SS を直した（ITP を等時のときだけ、Recovery の嵐でスクランブルと de-emphasis を止めて再学習、Inactive で
  de-emphasis を切り替え、ホストのスタックの切断まわりの不具合 4 つ）。usb-peer は 6-3 を DUT にすると 4 回中 1 回、nano を DUT
  （6-3 がホスト）にすると 4 回中 4 回 PASS。nano がホストの向きは最良の設定でも転送 1 回に Recovery 約 1 回で、数秒ごとに
  Inactive に落ちる（原因は未特定。LinkE・TOUT_MODE・ホストの de-emphasis は無関係。下の media の項の送信振幅で変わるか要確認）。H417 のホストは LGO_U1/U2/U3 が
  効かず U3 に入れない → usb-peer-power は CH32RV の SuperSpeed の相手では飛ばす（place.py）。デバイス側の suspend の試験は
  USB 2.0 の口どうしの CH32RV の対向が要る（配線待ち）。ベンチの usb の記録は nano を DUT、6-3 をホストの向きにした（ユーザー、
  12-19。製品ボードの決まりの例外。6-3 のプローブの記録から usb を外し、nano の .env の記録に足した）。
  12-19 続き: nano を DUT にした SS の usb-peer-classes は、family の食い違い（ch32rv が WCH-Link 経由の H417 を CH32H4 と
  名乗る。[ch32rv] で直した。0.64.0 を同梱し、nano の usb-peer-classes と h417qeu6-pico の usb-classes が PASS）で H41x の分岐が外れていただけで、型番で判定して PASS。usb-peer-media は等時の OUT の
  CRC 誤り（RX CHAIN_ST.ISO_PKT_ERR）をデバイスが見ずに渡していた（ランプの和が 0.15〜0.2 % 多い）。捨てるようにしたら和が
  約 5 % 少なくなった。ホストの等時の OUT が途中で止まる回もあった（AUDIOOUT 0、送れたのは 5112 / 17032 バイト）。
  → 同じ日の測り（scratchpad の md1、デバイスのドライバに数え上げ）: 学習はスクランブル無し・de-emphasis なしで決まっている
  （held、RX_TS_CFG の NO_SCRAMBLE）。列挙と制御のあいだの Recovery は 6〜19 回だが、スピーカーの等時の OUT（125 µs ごとに
  8 バイトほどの 1 パケット）が流れ始めると、数秒で 8 千〜8 万回 Recovery に入り、受けたパケットの 5〜16 % が CRC の誤り、
  ホストの送信は 3〜17 KB で止まる（5 回とも）。nano の受信の等化（LINK_RX_EQ_EN）を切ると列挙しない。チェーンの空き（次の
  転送をスタックがループで渡す）を割り込みの中の仮のチェーンで埋めても変わらない（仮のチェーンは使われなかった）。バルクの
  usb-peer は通るので、等時の流れが続くこと自体が Recovery を呼んでいるとみる。
  → 続きの測り: ホストが止まるのは、時間内に終わらない等時のトランザクションが ERDY の待ち（100 ms を 3 回）に入っていたため
  で、直した（CH32RVUsbHcdUsbss の timeouts()。3 回とも 500 ms を送り切る）。残りは線の誤り: Recovery は流れ 1 回に
  340〜5 万回で回ごとにばらつき、受けた間隔の 3〜5 % が CRC 誤り、和は約 5 % 少ない。効かなかったもの: ITP を止める（Recovery
  は 376 回に減るが、デバイスは ITP で SEQ を戻すので最初の 1 パケットしか受けない＝等時には ITP が要る）、中身を乱数にする
  （スクランブル無しの繰り返し模様ではない）、両側の LINK_SKP_MODE 01・10（スクランブルありの学習は相変わらず嵐で落ちる）、
  デバイスの PHY 0x0D を X315 の値 0xBAAA に、ITP の 20 µs 後に始める。デバイスは ITP を受けている（受けた Bus Interval
  Counter が間隔ごとに 1 ずつ進む）。PC の SS とは usb-ss-iso・usb-media が通る。
  → 12-19 の続き（ソフトの原因を 2 つ直した）:
  (1) カメラの化け: 等時の IN を積まない間隔があると、コントローラーは積まれていないチェーン（EXP_NUMP 0）を使い、DMA の番地が
  256 パケット分進んで、以後すべての間隔でバッファの先のメモリを LPF なしで送っていた（EP_DMA の読み返しが +0x40000、ホストの
  DMA がゼロやゴミを書いた。CHAIN_CLR・EP_CLR でも戻らない）。空の間隔に長さ 0 の詰め物を積み、転送が来たら詰め物と入れ替える
  ようにした（c5ab2ede）。映像は 4 回とも誤り 0（前は 2 000 フレーム以上が化け）。
  (2) 線の誤りと Recovery の嵐: LINK の文書に無い 0x14 の下位が Recovery の原因を示す（bit 9 = 相手の TS1。ホストから 50 回
  起こして確かめた）。嵐のほとんどはデバイスが自分の原因（bit 2・3）で始めていた。受けた ITP の 7 % が送り直し、ホスト→デバイス
  の 8 バイトの OUT の 3〜5 % が CRC 誤りなのに、逆向きの 1024 バイトは全部正しい。原因は full swing の送信で相手の受信が
  飽和していたこと: ホストの送信を low swing にすると Recovery が 1 回の試験で 2 万〜20 万回から 70〜110 回、CRC 誤りは
  0.1〜0.4 %（実験コピー）。de-emphasis を増やすと悪化（3.5 dB）か学習しない（6 dB）。スクランブルなしの H417 同士では両端とも
  low swing にした（84262cde）。本体どうし: usb-peer-media の音声 OUT の和の不足 5k〜18k / 2 523 840（前は約 12 万）、
  usb-peer-host-media のマイクの欠落 13・39（前は 376〜452）。
  残り: 約 0.5 % の CRC 誤りで、和の完全一致を求める usb-peer-media と欠落 0 を求める usb-peer-host-media はまだ落ちる。
  usb-peer-host（cdcbig）・usb-peer-host-storage（64 ブロックの段）も HEAD と同じく落ちる。次: (a) low swing ならスクランブル
  ありでも動いた（2 回）ので、スクランブルなしへの切り替えが要るかを両方向で測り直す（ホストだけ low swing・スクランブルありでは
  nano がホストのマイクが 24〜180 B/s に落ちた。デバイスも low swing にした組み合わせでは未測）。(b) 残りの誤りを PHY の
  設定（0x03 / 0x0D / 0x10 / 0x11 / 0x15、振幅の細かい段）で減らせるか。(c) 0x14 の bit 0・2・3 の意味（PENDING_HP・
  ヘッダーの番号・LBAD の回数のどれか）を、起こし方の分かる操作で確かめる。
  → 12-19 の続き（実験コピー、両端 low swing の HEAD の動き）: 等時の OUT の CRC 誤りは学習ごとに 2 群に分かれる。良い学習は
  0.5 秒の音声で 4〜33 個、悪い学習は 150〜280 個で、ホストが始める Recovery（0x14 の 0x0020）が 80〜180 回に増える。悪い学習の
  出る率は時間で変わった（最初の 10 回で 4 回、後の 20 回以上で 0 回）。LINK のレジスタ（0x00〜0x7C）は良い回と悪い回で設定が
  同じ。PHY の窓は EVT の USBSS_ReadPHYData の手順（PHY の 0x1F に 0 を書いてから CR に番地だけを置き DAT を読む）で読める:
  書いた 0x03・0x0D・0x11・0x12・0x13・0x15 がそのまま返り、既定は 0x00 3c03・0x01 770f・0x02 40cb・0x04/05 1010・0x0B ffb0・
  0x0C 255d・0x0E a000・0x0F c09c・0x10 6d2a・0x16 4000。0x06・0x07 は石（役割）ごとに違い（ホスト c0f/f10、デバイス 1410/1216、
  校正の結果か）、0x08 の上位バイトは学習ごとに決まって学習の間は変わらない。0x09・0x0A・0x14・0x18〜0x1B は常に動く（0x18〜0x1B
  は 5 ビットずつの 3 つの欄に見える）。良い学習でも誤りは残るので、厳密な試験には残りの誤り自体を減らす必要がある → PHY の
  静的なレジスタを 1 ビットずつ反転して、0.5 秒の音声 OUT ごとに誤りを数える掃引を実験コピーに作った（md1 の sweep.sh）。
  → 掃引の結果（デバイス 15 個・ホスト 15 個のレジスタ × 16 ビット、8 通りごとに基準）: PHY の書き込みはその場で効く（0x03 の
  bit 1 で誤りが増え、bit 4 で送れなくなるなど）が、誤りの数は値より「状態」で決まる。状態は 0.5 秒あたり約 5・約 25・約 200〜300
  の 3 段で、書き込み（デバイスの 0x15 bit 14・0x01・0x02 の上位など）で悪い方へ移り、元の値に戻しても残る。良い方へ移るのは
  ほぼリンクが落ちて学習し直したとき。1 ビットの変更で誤りが 0 になるものは両側とも無く、良い状態でも 1〜12 個残る。
  意味の分からない複数ビットの組み合わせの探索は時間がかかりすぎるので、ここで止める（12-19、目標の「時間がかかりすぎるものは
  除外」）。残る手: 学習の状態を学習の直後に見分ける指標（PHY の 0x08 の上位バイトなど）が見つかれば、悪い状態で学習し直す。
- [x] 2. rp2040:rp2040 6.5.0（Pico のピアの 5 つ）。12-19: 6.5.0 と同梱の Adafruit TinyUSB 3.8.0 に上げた。パッチは設定と MSC の
  失敗の段だけ（RP2040 のポートの差し替えは 3.8.0 に入っている）。3.8.0 は tuh_mount_cb の来ないデバイス（媒体の無い MSC）に
  tuh_umount_cb を出さないので、device/peer_pico は tuh_connected() でも去ったのを見る。x035c8t6-pico で Pico の 12 ケース PASS。
- [x] 3. 公開 API の一覧の残り: 公開と決めたのに README に名前の無い 76（`python3 tools/docs/api_inventory.py`。下の 1. の項）
  12-19: 0 にした（USB の型は各 README に表、内部の補助は public-api の「内部のもの」、HostPort.h と SPI の周辺モードのフックは src/internal/。道具が `return` の中の呼び出しを宣言と数えていたのを直した）。
- [ ] 4. 未実装の残りを順に（各項目の詳しいことは未実装の一覧）:
  - [x] 4.1 DMA の公開 API の残り（周辺への転送、ダブルバッファ）
    - 12-20 済: CH32RVDma に `beginRequest(line)`・`startCircular()` / `startOnce()`・`onHalf()`・`halvesFilled()` を入れた（推奨案のとおり、
      line はバリアントの CH32RV_<周辺>_DMA_<要求>。H41x は DMAMUX をつなぐ）。dst は周辺のレジスタも受けるよう volatile。
      `wait()` は循環では待たない（終わらないので）。GPIO の出力は CH32RVLogicOutput が既にあるので足していない。
      selfapi の test_dma_request: TIM2 の更新 10 kHz で別のタイマーの CNT を 64 半語の輪へ。startOnce の刻みが全部ちょうど
      （V203 14400・H417 10000・X035/V006 4800 カウント）、50 ms の循環で halves 15 = onHalf + onDone、タイマーの DMA バースト
      （DMACFGR、DMAADR への startOnce で更新ごとに CH1〜CH3CVR）も表どおり。V203・H417・X035・V006K8U6 で PASS。
      V003 は selfapi が 16 KB に入らないので dmareq だけ外した（ライブラリの増分は LTO で消え、V003 の大きさは変わらない）。
    - 12-20 試作（scratchpad のスケッチ、レジスタだけ、本体は触らない）: V203（5-1）で TIM2 の更新の要求（DMA1 CH2）が TIM3 の CNT を
      64 個の輪（16 ビット、CIRC・MINC）に写し、半分（HTIF）と全部（TCIF）の印を loop で数えた。72437 周で半分と全部が同じ数、
      どの半分の 32 個も間隔がちょうど 1000 カウント（半分の境目も 1000）。周辺から→メモリ、時間の決まった取り込み、ダブルバッファが
      今の部品（ch32rv_dma_line_t・claim）の上で組める。大きさは、レジスタの設定と印の処理で flash 512 B 未満（試験用の写しを含む）、
      RAM は輪の分だけ。公開の形（タイマーを指すか要求の線を指すか、半分ごとの callback か poll か、メモリ→周辺の GPIO 出力を含めるか）は
      決める必要があり、この結果を添えて案を出す。
    - 推奨案（12-20、合意済み・上で実装）: CH32RVDma に周辺の要求を指す形を足す。`beginRequest(<要求の名前>)`（device-data の要求の表から
      作る列挙。TIM2_UP など）→ `startCircular(dst, src, count, width)`（向きは番地で決まる: 周辺→メモリ・メモリ→周辺）、
      `onHalf(cb)` / `onDone(cb)`（今の onDone と同じ形）と `halvesFilled()`（CH32RVLogicCapture と同じ名前の poll）。
      GPIO の出力（メモリ→OUTDR / BSHR）も同じ関数で、4.3 のタイマーの DMA バーストも dst を DMAADR にするだけで乗る。
      理由: 部品（ch32rv_dma_line_t・claim）も名前も既存のまま、要求の線を直接指すのでタイマー以外（ADC・USART など）も使える。
  - [ ] 4.2 【12-20 合意待ち: SPISlave の DMA は枝 spislave-dma（+1.4 KB）。I2C の DMA は待たない Wire と一緒。NSS・上限は速いマスター待ち】I2C の DMA、SPI の受信だけ（RXONLY）、CH32RVSPISlave の残り（DMA、ハードの NSS、上限クロック）
    - 12-20 RXONLY の試作（scratchpad、レジスタで、本体は触らない）: V203（5-1）の SPI1、SCK 4.5 MHz（PCLK2 72 MHz の 1/16）で 4096 B。
      RXONLY は 7283 µs で線の速さそのまま（理論 7282 µs）、OVR 0、止めた後の余分なバイト 0（RM の順: 最後から 2 つ目の RXNE の後で
      SPE を落とす）。今の transferBytes(nullptr, buf, n) は 8535 µs（線の 85 %）。得は CPU で 15 %、MOSI の端子が空くこと。
      注意: クロックは止まらないので、CPU が遅れると OVR でバイトを落とす（この速さでは起きない。速い SCK では DMA と組む前提）。
      公開の形（SPI.receive(buf, n) のような関数か、transferBytes の out=null を内部で RXONLY にするか）を決めてから入れる。
    - 12-20 済: `readBytes(in, n)` を入れた（libraries/SPI/src/SPIRead.cpp）。transferBytes(nullptr) は変えず、16 バイトから
      transferAsync の全二重 DMA（0xFF を送る）で受けて待つ。RXONLY は入れない: DMA では止める瞬間を CPU が見られず相手に余分な
      クロックが出る（STM32 HAL も受信だけを送受信＋ダミーで回す）。V003 は試験スケッチが 16 B はみ出すのでスケッチの r だけ外した（BLK 2。コアの readBytes はある）。
      spi の test_spi_block（r を足した）が V203・H417・X035・V003（r を外して）で PASS、softspi も V203 で PASS。
      残り: I2C の DMA は待たない Wire の API と一緒に。CH32RVSPISlave の残り（DMA、ハードの NSS、上限クロック）。
    - 12-20 CH32RVSPISlave の DMA を試作した（ローカルの枝 spislave-dma、main には入れていない）: MSBFIRST で積まれた転送は、選ばれて
      いない間に SPI の受信・送信の DMA を構え（rx が無ければ 1 バイトの捨て場、tx が無ければ埋め草を MINC なしで）、どちらかが
      尽きたら（DMA の完了の割り込み、ch32rv_irq_attach）その側を今のバイトの割り込みに戻して、埋め草と size より先のバイトの数えを続ける。
      LSBFIRST（ソフトで反転）・何も積まれていない CS・DMA のチャンネルが他に取られた SPI は今の割り込みのまま。API は変えない。
      spi の test_spi_slave（`sq` の返事に受信の DMA が構えたかを足した）が V203・X035・H417 で PASS（MSB は DMA、LSB は割り込み:
      101010101。8 バイト積んで 10 クロックも長さ 10・埋め草が正しい）。費用: V006K8U6 で +1376 B（ch32rv_irq_attach の仕組み約 430 B、
      restart の DMA の準備 222 B、完了の処理 128 B、表 112 B など）。V003 の spi のスケッチは 660 B はみ出す（今は残り 356 B）。
      DMA の 2 チャンネルを begin() から end() まで持つので、同じチャンネルの別の要求（V203 の USART3 の DMA など）とは先に取った方が使う。
      判断が要る（要合意）: 1.4 KB と 2 チャンネルに見合うか。得は 1 バイトごとの割り込みが無くなること（CPU と、速いクロックでの
      オーバーランの余裕）で、750 kHz より上の効き目は今の配線（プローブの spi-controller が上限 750 kHz）では測れない。
      推奨: 入れる（割り込みのままでは 1 バイトごとに割り込みが要り、速いマスターで詰まる見込み。どこで詰まるかは未測定）。V003 の spi のスケッチは試験の段を分けて収める。
      ハードの NSS は、CS の端子が SPI の NSS の端子のときに SSI の切り替えを省ける（CS が落ちてから最初のクロックまでの待ちが要らなくなる）が、
      転送の終わりを知るのに EXTI は残るので得は待ちの短縮だけ。上限クロックの測りは速いマスター（配線か [oep] の dedicated GPIO）待ち。
    - 推奨案（12-20、合意済み・上で実装）: `transferBytes(nullptr, out, n)` は変えない（SD など読みの間に MOSI の 0xFF を要る相手が壊れる）。
      別に `readBytes(out, n)` を writeBytes と対で足す（MOSI の値は決めない）。ハードの SPI は RXONLY と受信の DMA、ほかの
      クラスと DMA が取れないときは今の 0xFF の転送。注意: 同期の今の転送は 1 バイトずつ読むので割り込みでも落とさないが、
      RXONLY はクロックが止まらず CPU だけでは割り込みで OVR になる。DMA でも止めるのが遅れて相手に余分なクロックが出る
      （RM の手順は最後から 2 つ目の RXNE で SPE を落とす。DMA ではその瞬間を CPU が見られない）。FIFO を持つ相手で 1〜数バイト
      進むことになるので、README に書くか、最後の 2 バイトを CPU で受ける形にする（試作で確かめる）。I2C の DMA は、Wire の
      呼び出しが待つ形なので CPU の得が無く、待たない Wire の API を作るときに一緒に入れる。
  - [x] 4.3 EXTI のイベントモード、タイマーの DMA バースト（DMACFGR）
    - 12-20 EXTI のイベントモードを測った: 起床に使う形（enablePinWakeup）はすでにあり、今は EXTI の割り込みで起こしている。
      lightSleep のピン起床とタイマー起床の差は V003 +116 B、X035 +176 B、V203 +232 B。うち割り込みの入口（EXTIx_IRQHandler_dispatch）は
      V203 で 74 B と共通部分 28 B で、残りは端子と EXTI の設定（イベントモードでも要る）。イベントモードに替えて減るのは 100 B 前後で、
      どの端子で起きたか（ch32rv_exti_seen）が分からなくなる（getWakeupCause の端子の判定を端子の読みに替える要あり）。
      推奨: ピン起床の中身は替えない。イベントモードを使う価値があるのは「割り込みなしで端子を待つ」公開の関数を足すときだけで、
      それは API の形の判断（ESP32 にも相当が無い）。
    - 12-20 済: `CH32RV.waitForPin(pin, mode, timeout_ms)` を入れた（cores/arduino/ch32rv_pin_wait.c、EXTI の配線は
      wiring_interrupts.c の ch32rv_exti_lines を attachInterrupt と共用）。分かったこと: CH32 の INTFR は INTENR が 0 だとエッジを
      記録しない（STM32 と違う。EVENR だけでは WFE は起きても判定できず 2 s のタイムアウト）ので、INTENR も立ててベクタは触らない。
      V103 は SysTick で WFE が終わらず、タイムアウトが来ないうえ millis() も止まったので起きたまま待つ。エッジからの遅れは V203 で
      1 µs 以内（1 MS/s の取り込み。lightSleep のピン起床は 359 µs）。system の test_sleep に 2 区間（FALLING・100 ms のタイムアウト）を
      足し、V003・V006K8U6・V103・V203・X035・H417 で PASS。M030・L103・V407・V307・X315・V002・M007 はビルドのみ。
      ついでに既存の残り: disableWakeup() が起床の端子の EXTI の線（INTENR・エッジ）を残していたので戻すようにした。
      タイマーの DMA バーストは 4.1 の `startOnce()` で DMAADR へ書く形で組める（selfapi の test_dma_request で確かめた）。
    - 推奨案（12-20、合意済み・上で実装）: ピン起床はそのまま（イベントモードに替えても約 100 B で、起床の端子が分からなくなる）。
      イベントモードは「割り込みなしで端子を待つ」`CH32RV.waitForPin(pin, mode, timeout_ms)`（WFE で待つ。lightSleep より浅く、
      戻りはすぐ）として足す。用途は割り込みを使わない電池の待ち。
    - 12-20 タイマーの DMA バーストの試作（V203 の 5-1、レジスタで、配線なし）: TIM2 の DMACFGR を DBA CH1CVR・DBL 3 回、DMA1 CH2 を
      メモリ→DMAADR（16 ビット、MINC）にして、更新（1 ms ごと）のたびに CH1〜CH3CVR を表の 3 つ組で書き換えた。16 回の更新とも
      3 つのレジスタが表どおり（100/200/300、101/202/303 …）、終わりに CNTR 0。更新 1 回で DMA の要求が 3 回出る（バーストの動き）。
      試作のスケッチ全体で flash 1464 B。PWM の 3 相を 1 回の DMA で更新する用途（4.1 の DMA の公開の形と一緒に決める）。
  - [ ] 4.4 【12-20 合意待ち: M030 の平均の API 案。TIM の捕捉はモーター用の形、工場校正値は電圧計で除外】ADC: 自動注入・不連続、デュアルの交互、平均（M030・L103）、工場校正値（V20x・V30x）、SLTIM のトリガ（V006）、TIM の捕捉（M030）。残りは M030 の平均の API（要合意、下に案）と TIM の捕捉（モーター用の形を決める）
    - 12-20 自動注入と不連続の試作（scratchpad、レジスタで、本体は触らない。V203 の 5-1、内部の温度 16 と Vrefint 17 だけで配線なし）:
      JAUTO は 1 回の SWSTART で通常（16: 1724）と注入（17: 1460）の両方が変換され、EOC・JEOC とも立った。不連続（DISCEN、DISCNUM 0、
      列 16・17・16・17・16・17）は SWSTART ごとに 1 つずつ順に変換された（1727, 1463, 1723, 1458, 1724, 1462）が、EOC は列の最後の
      6 つ目でだけ立ち、途中の 5 回は立たなかった。不連続を公開するなら、1 回ごとの終わりは EOC で待てず、DMA か時間で取る作りになる。
      flash は試作のスケッチ全体で 1676 B（analogRead の初期化を含む）。公開の形（CH32RVAdcStream に足すか別のクラスか）は決める必要あり。
    - 12-20 済（推奨案の 4 つ）: `CH32RVAdcInjected::setAutoInjection(bool)`、`CH32RVAdcStream::setDiscontinuous(n)`、
      `beginInterleaved(pin, Slow)`、`CH32RVAdcInjected::alternate(pins2, count)`。試験は periph の inj（自動注入 8 回、
      間を 50 µs 空けて）と adc-discontinuous（2 本、1 回分が半分の速さ）、analog の adc-dual（遅い交互: H417 3.58 MS/s、
      V407 1.79 MS/s）と adc-injected-dual（交互: 8 回の convert で 16 回分）。分かったこと: 遅い交互は CONT なしで 1 回の
      起動から続く。X035 は注入の割り込みが 10 µs ほど遅れることがあり、続けての読みでは 2 回分が 1 回にまとまる（README に制約）。
      ついでに既存の不具合: ストリームの設定と終わりが ADC1 の CTLR1 / CTLR2 を丸ごと書き、先に始めた注入グループを止めていた（直した）。
      残り: 平均（M030）、工場校正値、SLTIM のトリガ（V006）、TIM の捕捉（M030）。
    - 12-20 済: SLTIM のトリガ。V006 / V007 / M007 の `startTimer(hz)` は、HCLK / hz が 16 ビットに入れば簡易タイマー（SLTM、TIM3。
      RM 13 章: プリスケーラ無し、比較 4 つ、レジスタの並びが別）の CC1 で起動する（API は変えない。TIM1・TIM2 が空く）。
      生成器が CH32RV_SLTIM_BASE と CH32RV_ADC_JSLTIM を出す。periph の adc-injected に SLTIM が数えているかの欄を足し、
      V006K8U6 で 500 ms に 500 回（rate 1000）で PASS、V203 は欄が 2（無し）で PASS。
      工場校正値は外部の電圧計との照合が要る（ADC の精度はマニュアル試験）ので、この項目からは外す。
    - 推奨案（12-20、合意済み・上で実装）: 自動注入は CH32RVAdcInjected に `setAutoInjection(bool)`（通常の変換の後に注入が続く）。
      不連続は CH32RVAdcStream に `setDiscontinuous(n)`（トリガごとに n 個。1 回ごとの終わりは EOC で取れないので DMA の
      ストリームの上だけで提供）。デュアルの交互トリガ・遅い交互は、今の `beginInterleaved(pin)` に速さの引数
      （Fast / Slow）と、注入の `simultaneous()` の隣に交互トリガを足す（同時と高速の交互はもう V20x〜H41x で動く）。
    - 12-20 デュアルの試作（V203 の 5-1、レジスタで。ADC2 は PA1 をプルで固定、配線なし）: 同時（DUALMOD 0110）は ADC1 の SWSTART
      1 回で両方が変換され、ADC1 の RDATAR の上半分に ADC2 の値（プルアップ 4095・プルダウン 0）、下半分に ADC1 の Vrefint（1462）。
      高速の交互（0111、連続）は 2 ms で ADC1 1712 回 + ADC2 1713 回で、ADC1 だけ（1714 回）の倍の速さ（合わせて約 1.71 MS/s）。
      ADC2 の初期化（クロック・校正）はコアに無いので、公開するなら CH32RVAdcStream などに ADC2 の立ち上げを足す形。
    - 12-20 平均の L103 の分を調べた: L103 の RM の ADC に平均の仕組みは無く、EVT の Internal_Temperature が読みをソフトで平均しているだけ
      （ハードの機能ではないので L103 は対象から外れる。M030 の分は製品のモーター基板の台なので試していない）。工場校正値（V20x・V30x）は
      下の「V20x / V30x の ADC の校正値」の項目のとおり、外部の電圧計と照らして決める（ADC の精度はマニュアル試験）。
    - 12-20 M030 の平均の試作（selfapi に一時のコマンド、コミットしない。端子のモードは変えず ADC のレジスタだけ。信号は PB6 = ch4
      （M030 自身の UART TX、空きで 4095）と 0 を読む ch7）: CTLR3 の AVG_EN を立てると AVGDR は 0 から始まり、変換ごとに
      `avg += (x - avg) >> (5 + AVG_K)`（窓 W = 32〜1024）の 1 次の指数平均になる（箱型の移動平均ではない。4095 から 0 へ切り替えて
      W 回後に約 37 % 残る: W=32 で 3546 → 1274）。状態は 12 ビットで切り捨てなので、上りは x − avg < W で止まり、下りは x に届く。
      一定の入力での定常値は 4095 → 4096 − W（W=32: 4064、1024: 3072）、1966 → 下から 1938（W=32）〜946（W=1024）、上から 1967〜1968。
      つまり読みは真の値より最大 W − 1 カウント低く、どちらから来たかで変わる。AVG_EN を落とすと AVGDR は 0 になり、立て直すと 0 から。
      窓は全部の通常の変換に掛かる（チャンネルを区別しない）。閾値（AVGTR）の OF / DF は今の値、OVIF / DNIF は残り、STATR に ~(3 << 16) を
      書くと消える（EVT の ADC_ClearFlag と同じ）。
      API の推奨案（要合意）: 1 本の端子を回し続ける CH32RVAdcStream に `setMovingAverage(window)`（32〜1024、2 の累乗）と
      `movingAverage()`（AVGDR）、`onAverageOutside(low, high, cb)`（AVG_OVIE / AVG_DNIE）。README に「指数平均・上りは最大 W − 1 低い・
      有効にした直後は 0 から」を書く。analogRead() には掛けない（チャンネルを区別しないので、別の端子の読みが混ざる）。
    - 12-20 M030 の TIM の捕捉（EVT TIM/ADC_Capture）を読んだ: ADC の多チャンネル比較（CTLR1 MULT_CMPEN、CTLR3 CH_SAVE・RDR_POLL）の
      結果が変わった瞬間を TIM1 が TI1F_ED（TIM_CapEdgeADC_Cmd）で捕捉する、センサーレスのモーターの逆起電力のゼロクロス用の機能。
      モーター用の API の形（比較のチャンネル・閾値・捕捉の受け取り方）を決める必要があるので、この項目からは外す。決まれば M030 の台でも
      端子を動かさずに試せる（PB6 の UART TX を比較の信号にして、送信の縁を捕捉する）。
  - [ ] 4.5 【12-20 合意待ち: DATA と PMP の案。保護・M030 の ECC は専用チップで除外】コアの部品: ~~V103 の VTF~~（12-19 済み: 4 つの枠、上位 4 ビットは共有。同時に V103 の ch32rv_irq_attach() がリンクされたベクタを断るように直した。v103 Link と x035c8t6-pico で selfapi PASS）、PMP、M030 のフラッシュの ECC、オプションバイトの読み書き（保護は専用チップで、事前に聞く）
    - 12-20 オプションバイトの読み書きの測りは済んでいる（下の「フラッシュ」の節の記録）: DATA0・DATA1 をスケッチから書くのは 10 系列で効き
      （書く時間 1.2〜34 ms、OBR にはリセットで入る）、USER は ch32rv_option_user() / ch32rv_option_user_set() がコアにある
      （M030 の番地と H417 の fence を 12-10 に直した）。残りは DATA の公開の関数の形と、保護（専用チップで事前に聞く）。
      M030 のフラッシュの ECC は誤りを作る（同じ語を 2 回書く）試験で石を傷めるので、製品のモーター基板では行わない（専用チップ）。
    - 12-20 PMP を測った: X035（x035c8t6-pico）をデバッガで止めて pmpaddr0..15 に全部 1 を書いて読み返すと、0〜3 だけが書けて（0x3fffffff）、
      4 から先は 0 のまま。項目は 4 つ。Stack Check のメニューのガード（ch32rv_stack.c）がすでに 0〜2 を使い（TOR の 2 つと全体を許す
      NAPOT。ロック付きでリセットまで外れない）、残りは 1 つ。スケッチはこの系列ではユーザーモードで走るので、PMP の CSR に直接触れない
      （公開するなら M モードへの入口が要る）。公開の API にするなら「Stack Check と合わせて 1 つの領域」か「Stack Check と排他」かの判断が要る。
    - 12-20 残りの案（要合意。本体は変えていない）:
      - DATA0・DATA1: ch32rv_option.h に `uint8_t ch32rv_option_data(uint8_t index)`（0 / 1、オプションバイトの今の値）と
        `bool ch32rv_option_data_set(uint8_t index, uint8_t value)`（ほかの 7 つの半語はそのまま、補数も書く、リセットしない）。
        書き換えの部分は ch32rv_option_user.c の rewrite() から「消して書く」だけを分けて共有する（M030 の 16 バイトの高速ページ・
        H41x の fence もそのまま使える）。同じ値なら書かない、読み出し保護なら false。消す回数が増えるのでループで呼ばない旨を書く。
        V103 は書いた直後の読みがリセットまで古い値（試作で測った）なので、戻り値は書き込みの完了で返し、README にその制約を書く。
        試験は selfapi で DATA1 に書いて読み、0xFF に戻す（10 系列は試作で効いた。M030 は 16 バイトの書き方を USER で確かめ済み）。
      - PMP: 推奨は「Stack Check の残りの項目を使う」形で、`ch32rv_pmp_protect(addr, size, flags)` が空きの項目（X035 で 1 つ）に
        NAPOT の領域を置き、空きが無ければ false。スケッチが U モードで走る系列では crt0 の ecall の入口から M モードで書く。
        Stack Check と排他にすると、ガードとどちらかを選ばせることになり、守りたい物が 2 つになるだけで得が無い。
      - 保護（読み出し・書き込み）と M030 のフラッシュの ECC（同じ語を 2 回書いて誤りを作る）は石を傷める・戻しにくい試験なので、
        専用チップで、事前に聞いてから（ベンチの石では行わない）。
  - [ ] 4.6 【12-20 除外: 電源の入れ直しと ISP を見る経路が要る】工場 ISP への入口（H41x、BOOT_MODE の無い系列）、user flash の DFU ブートローダー
    - 12-20 これまでの記録を照らした（docs/dev/h417-bench.ja.md の「UART ISP に入れるか」）: H417 は FLASH_STATR に BOOT_MODE があり、
      立ててシステムリセットすると BOOT 域を通る（STATR 0x9000 → 0xF000）が、ISP には留まらずアプリが起動する（USB ISP は電源投入時の
      PA12 High、UART ISP も電源投入時の条件）。ソフトだけでは入れない。残る確かめは電源の入れ直しで、6-2 では 3-2.2・4-1 の複数の口を
      60 秒切る必要があり、ほかのセッションの P4X も切れるので、共用の台では切る前に知らせて時間を合わせる。
    - 12-20: [oep] の了解を得て切る前に口を見たら、6-2 の LinkE（49808F06CE30）が外れていた。今の 6-2 は P4X だけで、線に UART ISP の
      PB6/PB7 も USB ISP の DP（PA12）も無い。入れ直しても ISP に入ったかを見る経路が無いので切っていない（[oep] の台帳どおり。LinkE の記録が古かった）。
      見る道は 1 つ: H417 の PA11/PA12 は同じプローブの先の Pico の USB と直結しているので、Pico の USB の PHY を直接操作して
      D+ を引き上げたまま H417 の電源を入れ直し、そのあと Pico をホストにして 1a86 の ISP の機器が出るかを見る。手間が大きいので後回し。
  - [ ] 4.7 【12-20 除外: V3F の止め方の形の判断が要る】H41x のコア: V3F が主のときの V5F の 2 つ目のコア、V3F の停止・再起動、V5F の休止・restart・WDT・フラッシュ
    - 12-20 V3F の停止・再起動を調べた: RM（4.7.5.12 PFIC_CFGR・4.7.5.58 PFIC_SCTLR）のリセットは SYSRST（系全体）だけで、片方のコアだけを
      リセット・停止するレジスタは無い。PFIC_WAKEIP0 の IP_RELOAD0 は電源投入・リセット・深い休止からの起床で V3F の PC を決めるだけ。
      今のコア（ch32rv_v3f.c、crt0 の待ちのループ）は関数が戻ると V3F が待ちに戻る協調の形で、走っている関数を外から止める手段は
      割り込み（IPC）で V3F に戻らせる形しか無い。止める API を作るならその形（協調か割り込みで戻すか）を決める必要あり。
  - [ ] 4.8 【12-20 除外: 配線（USB 2.0 の対向・USBD の口・USBHS2）と 2 デバイスの設計の判断】USB: USBSS の U1/U2/U3、V20x の USBD と USBFS の同時、V407 の 2 デバイス、~~EspUsbDevice との差~~（12-20 済み）、ホストの UVC の制御（12-20: EspUsbHost にも制御・静止画の API が無く、合わせる元が無い。API の形から決める）
    - 12-20 V20x の USBD を実機で試した（v203rbt6-ch549、CDC を config.controller = Usbd で）: begin() は成功し、USBD の CNTR は 0x9c08
      （FSUSP: バスが黙っていて休止）、DADDR 0x0080（番地が付かない）、PC に新しい機器は出ない。この板の PA11 / PA12 はホストに
      つながっておらず（USBFS の PB6 / PB7 は Pico）、USBD の列挙も USBD と USBFS の同時も今の配線では確かめられない
      （文書の「ビルドのみ」のまま）。V407 の 2 デバイスも USBHS2（PB6 / PB7）の先が記録に無く同じ。どちらも、ライブラリが
      1 スケッチ 1 デバイスなので、2 つ目の CH32RVUsbDevice を持てる形にする設計の判断も要る。
  - [x] 4.9 GPHA の割り込み・待たない呼び出し、V407 のベクトル拡張（RVV）（B 拡張の -march だけ ch32rv-toolchain の multilib 待ちで外す。受け持つセッションが無い）
    - 12-20 済: CH32RVGpha に `fillAsync` / `copyAsync` / `blendAsync`、`busy()`、`wait()`、`onDone()`、`pause()` / `resume()`、`abort()` を
      入れた（TCIE・CEIE と ch32rv_irq_attach、SUSP、ABORT）。仕事の途中はほかの呼び出しを false で断る。selfapi の test_gpha に
      Async と待つ形の比較、160x120 の fillAsync と onDone 1 回、pause 中は busy・最後の画素が未書き・wait と fill が false、
      resume で終わる、abort で onDone 無しを足し、H417 の V5F・V3F で PASS。
    - 12-20 済: RVV は `ch32rv_vector.h` の `CH32RV_VECTOR`（関数単位の target("arch=+zve64x,+zvl64b,+zvbb")）にした。案の multilib と
      -march の拡大はやめた: -march に zve64x を足すと、-O2 では自動ベクトル化を切っても構造体の写し・memset がベクトル命令に
      なり（cp 3・memset 3 命令）、割り込みの中のコードがベクトルレジスタを壊しうるので「割り込みでは使わない」が成り立たない。
      関数単位なら、ほかは（構造体の写しも）スカラーのままで、ツールチェーンの変更も要らない。selfapi の test_vector
      （vlenb 8、vadd 1024 語・vrev8 64 語が正しい、100 回で 5138 → 995 µs、20 kHz の割り込みの下で 50 ms の 1793 周が全部正しい）が
      V407 で PASS、V467 はビルドのみ。
      残り: B 拡張（Zba・Zbb・Zbs）を V407 の -march に入れるには、multilib.yaml の rv32imac の対応表に `_b` を許す行が要る
      （今は rv32imac_zicsr_b でライブラリが見つからない。写しに行を足すと rv32imac の既存のライブラリでリンクできた）。
    - 12-20 GPHA の試作（scratchpad、レジスタで、本体は触らない。h417qeu6-pico、240x160 RGB565 の塗りつぶし 76.8 KB）:
      待つ形で 386 µs。START を書いた後の戻りは 1 µs 未満で、終わるまでに CPU は空のループを 12833 回回せた。TCIE と
      ch32rv_irq_attach(CH32RV_IRQN_GPHA) で終わりの割り込みが 1 回だけ来た（開始から 387 µs、ISR は TCIF だけ）。行の水位（LWR 80、
      TWIE）は 196 µs で 1 回来た。NLR は設定した値のまま読めて、残りの行数は分からない。SUSP で 500 µs 止めると TCIF は立たず、
      続きを書くと正しく終わった（計 886 µs = 386 + 500）。CPU の memcpy（16 KB × 8）と同時に走らせると、GPHA は 386 → 385 µs で変わらず、
      CPU の側が 164 → 183 µs（+12 %）。待たない形を公開するなら、start / busy / wait と終わりのコールバック（割り込みで呼ぶ）、
      SUSP の pause / resume が作れる。形（ESP32 の esp_lcd / PPA の非同期に寄せるか）は決める必要あり。
    - 推奨案（12-20、合意済み・上で実装。RVV は関数単位の属性に変えた）: CH32RVDma と同じ名前にそろえる: `fillAsync` / `copyAsync` / `blendAsync`、`busy()`、`wait()`、
      `onDone(cb)`、`pause()` / `resume()`（SUSP）。ESP の PPA には寄せない（コアの中の DMA と同じ名前のほうが覚える数が少ない）。
      RVV は ch32rv-toolchain に V407 の multilib（imac + b + zve64x + zvl64b）を頼み、V407 だけ -march を広げる。割り込みの
      中ではベクトルを使わない（コンパイラにベクトル化させない属性を割り込みの入口に付ける）ので、保存は増やさない。
    - 12-20 V407 の RVV（v407weu6-yd-p4、デバッガと試作のスケッチ。本体は触らない）: misa は 0x40b01107（A・B・C・I・M・U・V・X、F なし）、
      vlenb 8（VLEN 64）、mstatus.VS は起動時 3（CH32RV_MSTATUS_INIT 0x688）。デバイスデータの QingKe V3V（RV32IMACB+Zve64x_zvbb）と一致。
      インラインの asm（.option arch, +zve64x, +zvbb）で RVV 1.0 の命令がそのまま動いた: vl は e32 m1 で 2、e8 m8 で 64、e64 m1 で 1、
      e64 の加算・vrev8・vandn とも正しい。速さ（100 回、待ちなしの域）: 4096 B の写しは memcpy 16.8 → 5.4 µs、int32 × 1024 の加算は
      51.3 → 9.9 µs、総和は 30.8 → 4.5 µs。待ちのある域（0x80000、CH32RV_FLASH_FAR_CONST に置いた機械語）でも RVV が正しく動いた
      （写し 54.5 µs、同じ域のスカラーのバイト写しは 2.79 ms）。errata の v407-nonzero-wait-rvv（ロット番号の条件の石だけ）は、この石は
      条件を満たす側。B 拡張（Zba・Zbb・Zbs・Zbc の各 1 命令）も正しく動いたが、ビルドの -march は rv32imac_zicsr のまま。
      コンパイラ側: -march に zve32x を足すと、ツールチェーンの multilib に合う組が無くリンクで落ちる（-lc 等が見つからない）。
      自動ベクトル化は zvl64b まで付けたときだけ効く（-Os で 7 命令、-O2 で 13 命令）。使うには ch32rv-toolchain の multilib に
      V407 の組（imac + b + zve64x + zvl64b）が要り、割り込みの中でベクトルを使うときの保存の扱いも決める必要あり。
  - [ ] 4.10 【12-20 合意待ち: コンパレータ・DVP・SAI の同期の案。ほかは機材が要るので除外】機材待ちの実装（PD の DRP・Swap・未実装メッセージ、コンパレータ・OPA の残り、CAN の TTCAN・FD、SAI、I3C、SWPMI、FSMC、DVP、Ethernet の残りなど）
    - 12-20 に今のベンチの記録（run_hardware の places）と照らした:
      PD の DRP・Swap は 2 台の CC どうしの配線が要る（pd を記録に持つ台は 0。下の「USB PD の配線」の項目）。CAN の TTCAN・FD は
      トランシーバーと相手、I3C・SWPMI は相手の 2 台目、FSMC は外部メモリ、外付け SPI Ethernet は W5500 などの板が要り、どの台の記録にも無い。
      M030 の OPA は入力を GPIO で駆動する試験で、M030 の端子を出力にしない決まりに当たる（製品のモーター基板）。
      今の配線で試せるのは、コンパレータの残り（ブレーキ・起床・TIM 入力）、SAI の AC'97・同期（プローブで取り込み）、DVP（プローブが
      PCLK・データを出す。端子の数が要る）で、どれも新しい公開 API なので、試作と測定を出して合意を取ってから。
    - 12-20 コンパレータのブレーキ・TIM 入力の試作（scratchpad、本体は触らない。h417qeu6-pico、配線なし。+ は PB0 を自分の GPIO で
      駆動、- は内部の 1/2 VDD33A）: MODE 0100 で TIM2_CH4 の捕捉にそのまま入り、PB0 の 400 µs 周期で 6 回とも 400〜401 カウント
      （TIM2 は 1 カウント 1 µs）。MODE 1111（出力なし）では捕捉に届かない。MODE 0001 で TIM1_BKIN: + が低い間は MOE が立ったまま
      BIF なし、+ を上げると BIF が立って MOE が落ちた（BDTR 0xb000 → 0x3000）。内部の基準は 1/4・1/2・3/4 とも + の高低で 1 / 0。
      注意: H417 の PB0・PB1 は VIO18 の側で、vio18 のメニューを付けないと高が約 1.3 V（ADC で 1620/4095、プルアップでも同じ）になり、
      1/2・3/4 の基準とは比べられない（1/4 だけ 1）。試験の FQBN は vio18=3v3 を付けているので selfapi は通っている。
      公開するなら CH32RVComparator に出力の行き先（TIM の CH4・ブレーキ・LPTIM）を選ぶ関数を足す形。
    - 12-20 コンパレータの起床の試作（l103c8t6-pico、+ は PA2 をプローブの GPIO で駆動、- は PB1 を低に保持、出力 PB0）:
      コアにある CH32RV_EXTI_COMP_WAKEUP（EXTI22）を attachExtiLine / enableExtiLineWakeup で使い、lightSleep() で眠らせた。
      WKUP_MD 00 ではプローブの立ち上がりで起きず 3 秒のタイマーで起きた（コールバック 0 回）。WKUP_MD 10（立ち上がり）では
      立ち上がりで起き、getWakeupCause() は ExtiLine、コールバック 1 回。足りないのは WKUP_MD（CTLR2 の 25:24）を設定する口だけ
      （CH32RVComparator に起床の縁を選ぶ関数）。X035 の CMP には起床の欄が無い（device-data の opa_cmp_registers）。
    - 12-20 DVP の試作（h417qeu6-pico、vio18=3v3、レジスタで）: プローブの gpio の 1 回の set（110 組、2.2 ms）で PCLK（PA6）・
      HSYNC（PA4）・VSYNC（PA5 AF11）・D3（PF5）・D7（PD15）を叩いて 2 行 x 8 列を送り、配線の無い D0・D1・D2・D4・D5・D6 は
      プルで固定（0x25）。8 ビット・スナップショット・DMA で受けて、IFR 0x17（開始・行・フレーム終わり・停止）、ROW_CNT 2、
      16 バイトとも期待どおり（25 2d a5 ad の繰り返し。D3・D7 の変化とプルの値の両方）。行ごとに BUF0 / BUF1 を交互に使い、
      各行は 32 バイトの塊で書かれて残りは 0 で埋まった（行の幅を 32 の倍数にしない限り、バッファは行あたり 32 バイトの切り上げが要る）。
      PCLK は µs 単位の遅いものでも取れる。公開の形（ESP32 の esp_camera に寄せるか）とセンサーの設定（SCCB）は決める必要あり。
    - 12-20 SAI の同期と AC'97 の試作（h417qeu6-pico、vio18=3v3、レジスタで。B は主の送信で SCK_B PF8・SD_B PA13、A は SD_A PD6）:
      同期（A を SYNCEN 01 の従の送信）: B が止まっている間 A の FIFO は 1 語だけ減って（FLTH 5 → 4、シフトレジスタへ）止まり、
      B を動かすと 200 ms で A・B とも 1652 語ずつ（8260 語/秒 = fs 4130 Hz × 2 スロット）でアンダーランなし。B を一度動かした後は、
      B の SAIEN を落としても（CFGR1 を残す・0 にする・従にする・分周を戻す、どれでも）A は 5 ms で FIFO を空にしてアンダーランを立てた
      （そのとき SCK_B の端子は 40 回の標本とも 0 で止まっている）。ライブラリにするなら止める順は A（従）が先。
      AC'97（B を PRTCFG 10 の主の送信）: SR に CNRDY（相手のコーデックの準備ができていない）が立ち、FIFO の消費は SLOTEN を 2 つにしても
      13 全部にしても 200 ms で 335・336 語と変わらなかった。コーデックの SDI（タグの準備のビット）が無いと中身の確かめにならない。
      今の配線では FS（FS_A・FS_B とも）がプローブに出ておらず、WireSkein はデータを解けない（既存の test_sai も SCK の周波数だけ）。
      AC'97 の確かめには FS と SDI の線（またはコーデック）が要る。
    - 12-20 まとめと推奨案（要合意。本体は変えていない）: 今の配線で試せた 3 つは、どれも動きを確かめ済みで、残りは公開の形だけ。
      - コンパレータ: CH32RVComparator に `setOutputTarget(Timer2Ch4 / Timer1Break / Lptim / None)`（MODE の値は系列の表から生成）と
        `setWakeupEdge(RISING / FALLING / CHANGE / 0)`（L103 の WKUP_MD。欄の無い X035 などは false）を足す。起床は既存の
        enableExtiLineWakeup の線（CH32RV_EXTI_COMP_WAKEUP）を中で使うので、スケッチは lightSleep() を呼ぶだけ。
      - DVP: ESP32 の esp_camera には寄せず（センサーの設定の SCCB まで抱えるので大きい）、受け側だけの CH32RVDvp を
        `begin(width, height, bits)`・`captureFrame(buf)` / `captureAsync()`・`onFrame()` で出す。行の幅は 32 バイトの切り上げを
        関数で返す（試作で分かった BUF の書き方）。センサーの初期化は例のスケッチ側（Wire で SCCB）。
      - SAI: 同期（従のブロック）は今の SAI ライブラリに `beginSlaveOf(block)` を足し、止める順（従が先）を end() の中で守る。
        AC'97 は FS と SDI の線（またはコーデック）が無いと中身を確かめられないので、配線ができるまで入れない。
      機材が要るもの（PD の DRP・Swap、CAN の TTCAN・FD、I3C、SWPMI、FSMC、外付け Ethernet、M030 の OPA）は上の照合のとおり、
      どの台の記録にも相手が無いので、この項目からは外す。
- [ ] 5. 【12-20 除外: 残りは 1. と同じ SS の線の誤りだけ】ベンチで残っている不具合（下の「テスト計画」の節: nanoH417 の SD、I2C の線など）
  12-19 の全台試験（--combo all、scratchpad の full-20261219）: V003 の spi / softspi / periph が 16 KB に入っていなかった（v0.34.0 のコアでも同じ）。試験のスケッチの strtol / strtoul / atoi を bench_console.h の bench_ulong / bench_long にし、SoftSPI の周辺モードの transfer() を列の転送に寄せて直した（spi は残り 4 B、periph は 44 B）。V003 signals の PWM の NG 3 件は wireskein 0.1.1 の判定の誤り（[wireskein] の 634788e1 で直っていて未リリース。リリースされたら上げて流し直す）。DHCP の単体試験は 30 回ずつで落ちない。
  続き（同日）: 全体試験の FAIL 33 を全部調べた。コアの不具合 2 件を直した: attachInterrupt() の EXTI のベクタが weak 同士でリンクしだいで既定の処理になり、最初のエッジで止まっていた（selfapi 5 台・H417 の spi / softspi の周辺モード）。H41x の lightSleep() の 1 秒未満の WFI が、共有の PFIC_SCTLR に V3F が立てた SLEEPDEEP で stop になり、走っている LPTIM のカウントが戻って即座に起きていた（H417 periph の lptim）。試験側の 5 件を直した: uart の受信エラー（ホストの往復の遅れ）、selfcheck の pwm（割り込みと標本の重なり）、spi の周辺モード（コンソールの SysTick の 26 µs で SCK を落とす。割り込みを止める）、usb-peer-input の LED（EspUsbHost が自分で LED を送る）、V103 Link の ENVIRONMENT_ERROR（.env の part）。V407 signals の 600 秒切れは流し直すと PASS（ログが無かったので faulthandler_timeout でスタックを残すようにした）。X035 signals の timerPulseIn のずれ（±6 µs、36 回に 3 回）は、2 チャンネルの TIM3 で捕捉を使わずソフトの pulseIn() に落ちていたのが原因で、直した。UIA hid は 3 回流し直して PASS（1 回だけの列挙の失敗。次に起きたらバスの 1209 の機器がエラーに出る）。V103 Link は全 12 件 PASS。L103 の ADC は、校正の前に FLASH の隠しビットを立てていなかったのが原因で、直した。残り: wireskein 0.1.1 の判定の誤り（V003 signals の PWM は 0.1.2 で PASS。pioc の DMX は 0.1.2 でも X035・V205・H417 で「nothing decoded」。Rust の verify にバスを指定しないプロトコルの確かめが無い wireskein の不足で、WIRESKEIN_RUST=none の判定では 3 台とも 3 ok。DUT は正しい。[wireskein] の main で直り、次のリリースで上げて流し直す）、H417 usb-peer-firmware・nano の sd と SS の usb-peer（既知の項目）。→ 12-20: H417 の usb-peer-firmware は 3 回とも PASS（全台試験の 07:49 の失敗は、先頭まで乱数の前の試験で、95e1cf76 で直っていた）。pioc の DMX は wireskein の Rust の verify の不足（DUT は正しい、次のリリース待ち）。nano の sd は同じ日に (b) で直した。→ 同日 wireskein 0.1.3 で pioc の DMX が 3 台とも PASS。残りは SS の usb-peer（H417 同士のリンクの誤り、止めた項目）。
  12-20: 残りの SS の usb-peer は上の 1. の SS の線の誤り（約 0.5 % の CRC 誤り）と同じ原因で、12-19 に「時間がかかりすぎる」として
  止めた探索の続き。目標の除外に当たるのでここでは進めない（再開の手は 1. の最後: 学習の直後に悪い状態を見分ける指標）。
- [ ] 6. 【時期はユーザー】正式リリースの前に一度: 常駐ベンチの全台・全試験、CI の例のビルドが警告なし、3 つの OS で IDE 2 から書き込むまで、
  README の入口の読み直し（下の 3.・4. の項。時期はユーザーが決める）

## 正式リリース（版 1）に向けて（2026-11-27 ユーザーと整理）

12-18 ユーザー: 版 1 でも互換は約束しない。下の項目は版 1 の前に一度やっておくことの記録で、名前や既定値を版 1 までに固める必要はない。

### 1. 名前と既定値
- [x] boards.txt のメニューとボードの id・表示名を見直した（2026-12-01）。直したのは parseFloat の Auto（「Auto: as Floating Point」）と
  VIO18 の既定（「Keep chip strap」）。ほかは今の形が正しい: Erase / unprotect は arduino-esp32 と同じ id と表示、Floating Point は
  リンクされる大きさの順、CPU Clock の「USB untested」は確かめていないことの表示、ボードの id は汎用が系列名・製品が板の名前と版。
- [ ] 公開 API の一覧を作り、見直す（`CH32RV.*`、`setPins()`、`releaseDebugPins()`、`digitalPinToName()`、同梱ライブラリのクラスと
  メソッド。ESP32 にそろえたものは向きが正しいか）。
  2026-12-02 の下調べ（`python3 tools/docs/api_inventory.py`）: src/ の直下のヘッダーにあって README に名前の無いものが 135。
  `--signatures` で分けると、そのうち 109 は公開の関数の宣言（引数・戻り値・コールバック）に出る型や関数で、使う人に名前が要る
  （UsbDevice 46・UsbHost 41 が大半）。残り 26 はどの宣言にも出ない: オブジェクトの具体的なクラス名（`CH32RVSerialDMSeq` など
  4、`NetworkEthernet` / `Manager` / `Mdns`、`SDFS` / `SDMMCFS`、`CH32RVUsbPdSource`）と内部の部品（`Slot`・`Bytes`・`PdmOps`・
  `CH32RVSPIPeripheralOps`・`Extra` など）。下の「決めること」の 1 つ目（型を公開とするか）はこの 109 の扱い。
  → 2026-12-02 ユーザー: 公開 API は自分で深掘りして個別に決める。決めたこと（同日、作業中）:
  - 内部のまま（数えない）: private の入れ子（`Slot` 2 つ・`Extra`）、detail 名前空間（`Bytes`、HID の `GlobalItems` /
    `LocalUsage`）、公開の表に載る `ch32rv_hsem_*()` / `ch32rv_ipc_*()` / CRC（道具が README しか見ていなかった。直した: 123 件）。
  - 内部の補助（公開のヘッダーの inline が使う。規則どおり内部、変えない）: `ch32rv_adc_pin_trigger_valid`・
    `ch32rv_usb_series_can`・`ch32rv_usb_at`・`ch32rv_usbpd_profile`。
  - src/internal/ へ移す（ライブラリの中でしか読まない）: `CH32RVUsbHostHidLayout.h`、Wire の `softwire_lines.h`、SPI の
    `ch32rv_spi_claim.h`。I2S の `PdmOps` は private へ。
  - 公開の型名として README に書く: オブジェクトの具体的なクラス（`CH32RVSerialDMSeq` / `DMDATA` / `SDI` / `SoftUSB`、
    `CH32RVTwoWire`、`CH32RVCan`、`CH32RVUsbPdSource`、`NetworkEthernet` / `Manager` / `Mdns` / `UsbHost`、`SDFS`、
    `SDMMCFS`）。`FatFSImpl` は FS の実装で内部。
  - 公開の関数の引数・戻り値の型（約 100、UsbDevice・UsbHost が大半）は公開として、各 README に型の一覧を足す。README に
    無い関数から使う型は、その関数ごとに公開か内部かを決める。
  - 型の道具は構造体のメンバーの型を数えていなかった: 設定や結果の構造体に入る型（`CH32RVUsbMidiRxMode` など）も公開。
    自前の USB クラスを書く部品（`CH32RVUsbDeviceFunction`・`CH32RVUsbFunctionType`・`CH32RVUsbDescriptorWriter`・
    `CH32RVUsbSetup`・`CH32RVUsbControlStage`・`CH32RVUsbDeviceHidClass`）と、ホストの `ch32rv_usb_host_*_primary` は内部。
  - 2026-12-02 夜: 公開のクラスのメソッドで README に名前の無いものが 576（scratchpad の methods.txt。UsbDevice 278・UsbHost 72・
    Network 61 は ESP32 と同じ API を持つライブラリ）。分け方と扱い:
    (a) 割り込み・別ファイルから呼ぶための内部（`isr`・`irq`・`service`・`tick`・`er_irq` / `ev_irq`・`dmaInterrupt`・
        `onInterrupt`・`csEdge`・SoftSPI の `follow` / `follow_block` / `peripheral_mode`・`hwcs_release`・`peripheral_transfer`・
        `startEdge`・`Lines` など）: private にして friend で呼ぶ。→ 2026-12-02 済: 各 .cpp に `XxxIrq` などの friend の
        struct を置き、割り込みの入口からそれを通して呼ぶ（AdcStream・AdcInjected・Dfsdm・Dma・HsAdc・LogicCapture・
        LowPowerTimer・Pioc・SPISlave・SoftSPISlave・Uhsif・UsbPd・UsbPdSource・I2S・SPI の peripheral / hwcs・SoftSPI の
        follow・Wire の ev / er・SoftWire の startEdge・DMSeq / DMDATA / SDI の tick、コアの HardwareSerial の `irq()` /
        `number()`）。`HardwareSerial::takeErrors()` は試験のスケッチも使う同期の読み方なので公開とし、docs/public-api に
        ビットを書いた。18 の例を 6 系列でビルド。
    (b) Arduino の標準の Stream / Print（`available`・`peek`・`availableForWrite`・`operator bool`・`end`・`flush`・`read`）:
        公開。README に Stream であることを書く。
        → 2026-12-02 済: DMSeq・DMDATA・SDI・Wire・I2S の README に書いた（SDI は送るだけ、`availableForWrite()` は host が
        居ない間 0）。UsartSPI の `clockHz()` も。
    (c) 機能なのに README に無い（CH32RV の `clearLowVoltageDetect`・`debugPinsReleased`・`disableWakeup`・`getCpuFreqMHz`・
        `isOnV3F`・`isV3FRunning`、Comparator / Opamp の `isBegun`、HSADC の `buffersFilled`・`channelOf`・`end`・`stop`、
        LogicCapture の `blockSamples`・`halvesFilled`、QSPI の `clock`、UHSIF の `busWidth`・`bytesWritten`・`clockHz`・`sourceHz`、
        UsbPdSource の `clearProfiles`・`lastError`・`setUnconstrainedPower`、Servo の `read`・`readMicroseconds`、Update の
        `clearError`、Wire の `getGeneralCall`・`getTimeOut` / `setTimeOut`・`getPEC`、SPI の `write16` / `write32`・
        `attachInterrupt`、TaskKit の統計の `clear`、CAN の `end`、SD / SD_MMC のブロックデバイスのクラス）: 中身を見て公開なら
        README に足し、そうでなければ (a) へ。→ 2026-12-02 全部公開と判断して README（日英）に書いた。SD / SD_MMC の
        ブロックデバイスは単独の `fs::BlockDevice` として使う手順（`configure()` → `begin()`）、`UpdateClass` は型の一文、
        TaskKit は `attached()`。Wire の `softwire_target.h` は SoftWire の target の .cpp しか読まないので internal/ へ
        （V003・X035 で Wire の例をビルド）、`TwoWire.h` は基底として README に書いた。道具の日英の差の判定は README の
        コードの中の名前だけを見る（"Lines" という英単語を構造体と取り違えていた）。
    UsbDevice・UsbHost・Network は ESP32 側の API の写しで、README の書き方（全部を並べるか、対応表と違いだけか）を先に決めて
    から同じ扱いにする。
    → 2026-12-02 決めた: 今の形（ESP 側と同じ名前は向こうの説明に任せ、置き換えの表・違い・このライブラリだけのものを書く）を
    保つ。ESP 側に無く README にも無いものを洗い出した（UsbDevice 60・UsbHost 10・Network 10）。自前の USB クラスを書く部品は、
    protected のフックを持つ拡張の形で試験のスケッチ（usb_ss_iso、peer_ch32rv）も使うので、前の「内部」をやめて公開とし、
    README に「自前のクラスを書く」節を足した。UsbHost の 10 と UsbDevice の getter は README に書いた。残り: UsbDevice の
    スタック用（`buildConfiguration`・`restartWithOnly`・BulkStream の `handleRx` など・CDC の `handleLine*`・DfuRuntime の
    `attachDefault` / `usbTask`・HID の `hid*` のフック・Audio の `writeDescriptor`・Net の `onStackFrame`）を private に、
    UsbHost の `beginOn`・CDC の `rxBuffer` / `rxSize` を private に、Network の 10 を決める。
    → 2026-12-02 済: 記述子を書く関数を各クラスの friend の struct（`CH32RVUsbDeviceXxxDescriptor`）の static に移し、
    `_ep` / `_epNotify` / `receiveReady()` / スタック用の `handle*`・MSC の SCSI の受け口・HID のフック（ESP と同じ getter の
    `hidReportId` / `hidReportDescriptor*` / `hidInEndpointSize` は公開のまま）・Audio の `writeDescriptor`・Net の
    `onStackFrame`（friend は NetworkUsbNcm）・DfuRuntime の `detach` / `attachDefault` / `usbTask`・デバイスの
    `buildConfiguration` / `restartWithOnly` を private / protected に。UsbHost の CDC の `rxBuffer()` / `rxSize()` は消して
    引数で渡す（`beginOn` はもとから private）。MSC に getter の `mediaPresent()` を足し、試験の usb_classes は
    `testUnitReady()` の代わりにそれを使う。Network の 10（ETH の設定と数、`dhcpServerRunning()`）は README に書いた。
    X035・V307・H417 で USB の例と試験のスケッチ 16 をビルド。
  見直しで決めること（判断が要る）:
  - 公開の関数の引数・戻り値の型（UsbDevice・UsbHost のイベントや報告の構造体、UsbAudio の設定、`CH32RVUhsifState` など約 100）。
    「README に書いた型」の規則では内部になるが、使うには名前が要る。規則を「公開のものの形に出る型は公開」にするか、README に足すか。
  - まとめのヘッダーが読み込む分けたヘッダー（UsbDevice のクラスごと 14、Network 10、SyncKit 6、UsbHost 2、FS の `ffconf.h`・
    `FSConfig.h`・`FSImpl`、SD / SD_MMC のブロックデバイス）。直接の include を許すか、internal/ に移すか。
  - ライブラリをまたぐ部品（SPI の `ch32rv_spi_claim.h`、Wire の `softwire_*.h`・`TwoWire.h`、`CH32RVSPIPeripheralOps`）。
  - オブジェクトの具体的なクラス名（`CH32RVSerialDMSeq` / `DMDATA` / `SDI` / `SoftUSB`、`CH32RVTwoWire`、`UpdateClass`、
    `CH32RVCan`、`CH32RVUsbPdSource`、Network の `NetworkEthernet` / `Manager` / `Mdns`）。README はオブジェクト名（`USBPDSource`、
    `ETH`、`MDNS` …）や `usb.networkInterface()` の型として書いている。CH32RV の `ch32rv_hsem_take()` などは public-api の表の
    `ch32rv_hsem_*()` に入る。中身の書き漏れは見つからなかった。
- [x] 利用者が使う `CH32RV_*` のマクロを見直した（2026-12-01）: 公開の範囲は docs/reference/public-api.ja.md の表で決まる（internal/ の
  ヘッダーにあっても表のものは公開）と書き直し、案内していた `CH32RV_INTERRUPT` と `CH32RV_EXTI_<名前>` を表に足した。レジスタの
  マクロは CH32RV の README の「逃げ道」（内部）のまま。ヘッダーとライブラリの名前の一覧はまだ。
- [x] 配布の名前: packager（`ch32-riscv-ug`）、tool（`ch32rv`、`ch32rv-toolchain`）、index の URL、リポジトリの名前。12-18 ユーザー: 今のまま。
- [x] 既定値の見直し: Optimize・Floating Point・Stack などのメニューの既定、USB の製品名の既定。12-18 ユーザー: 今のまま。
  2026-12-02 の下調べ（変える案は無い。残すかはユーザーが決める）: Optimize は `oz`（LTO で flash 9〜24% 減、速さは同じ。X035）、
  Floating Point は `float_printf`（double より 2〜2.5 KB 小さく、%f が出る）、Stack は RAM の 1/16（512 B〜4 KB、H41x 16 KB。
  2 KB で壊れた例あり）、Stack Check は off（確保を超えてヒープの上で動いていたスケッチがリセットするようになるため）、CPU Clock は
  動く中で一番速い項目（V00x は 12-01 に 48 MHz へ）。USB の製品名は品番（ANY は系列名）で、IDE のポートの一覧と by-id に石が出る。
  VID:PID は pid.codes の試験用 1209:0001（製品には使えない、と header と README に書いてある）。SerialSoftUSB も同じ 1209:0001 で、
  専用の PID は決めない（2026-12-02 ユーザー: 普通の USB デバイスと同じ扱い、利用者が begin(vid, pid) で任意に設定）。ホスト側は
  HID の usage（0xFF32 / 0x52）で見つける。
  - 既定の端子は品ごとになっていた（2026-12-01 に確認）。品を選ぶと、その品に出ていない USART は外れ（ABSENT）、Serial は次の
    USART に移る（X035F8U6 は USART1 が外れ、Serial は USART2 の PA2/PA3）。系列の既定の経路が出ていない品は、同じ規則で自分の
    既定を持つか、何も無い。何も無いのは、全二重の経路がデバッグの端子にしか無い品だけ（V002D4U6・V005D6U6・V006D8U7 の USART1
    は SWIO の PD1 だけ、X035F8U6 の USART3 は SWD の PC18/PC19 だけ）。そこでは begin() に端子の指定が要り、無ければログに出る。

### 2. 方針の判断（ユーザー）
- [x] 未実装の機能（docs/reference/unimplemented.ja.md、優先 1 が 47 件）のうち、正式版に入れるものと後の版に回すものを決める。
  12-18 ユーザー: 今の機材で実装できるものは全部、順に作る（優先 1 は suspend / resume の試験だけが残り、ほかは優先 2）。
  順番と進み具合は「未実装の実装の順番」の節。
- [x] 範囲の判断が要る項目（RTOS の port、EVT / SPL 互換、ベンダ IDE 互換、CH32F、無線 SoC、汎用ドライバの同梱、EVT のバイナリの
  ライブラリ相当）: 12-18 ユーザー、今は足さない。要望や必要が出たら個別に見直す。docs/unimplemented の印を「対象外（今は足さない）」に。
- [x] 下書きの ADR（0015 の per-instance メニュー）: 12-18 ユーザー、確定する（docs/adr/0015-per-instance-menus.ja.md を書いた）。下書きのファイルが無い（番号だけ参照）ので、今の実装
  （pin_usart1〜10 / pin_i2c1〜2 / pin_spi1〜3、Auto・Disable・固定の端子・Software）どおりに書き起こす。互換は約束しない。
  ほかの ADR も今の実装と合っているか読み直す。
- [x] 正式版で互換を約束する範囲: 12-18 ユーザー、何も約束しない（API・メニューの id・FQBN・文書の動きのどれも）。1.0.0 はユーザーが
  出してよいと判断したときに出す。

### 3. 品質の確認
- [ ] リリース候補の版で、常駐ベンチの全台・全部の試験を流す（「Clang だけにする」の節の「リリースの版で、もう一度全部の系列を
  流す」と同じ）。WireSkein の NG と unchecked を全部見る。
- [x] 残っている揺れを、直すか既知の問題として文書に書くかを決める: V006 の timerPulseIn（-49、12-02 に直した）、V006 の SoftSPI の先頭のビット（12-02 に直した）、
  DHCP の試験、ユニット試験の流し直すと通る失敗、P4X の I2C の相手が 1 ビット早い件（[oep] 待ち）、X035 の S3 の host-media。
  → 12-20 に見直して閉じる: V006 の 2 件と uart・pwm_timer は直した。P4X の I2C（今のプローブで出ない）と X035 の S3 の host-media は
  それぞれの項目で閉じた。v003f4p6 の signals は wireskein 0.1.3 で 11 PASS。DHCP・lossy_link・pulseInLong の 1 回は再現せず、
  文書に書く既知の問題は残っていない（次に出たら下の取り方で取る）。
  - V006 の uart の test_uart_formats: 1 Mbaud 8N1 で 16 バイトのうち 1 バイトを取りこぼす（48 MHz、2026-12-01 に 2 回中 1 回で再現。
    線の上は正しい）。**原因を測った**: 試験のコンソールの SerialDMSeq の 1 ms ごとの見回り（SysTick の割り込みの中）が、host が
    読んでいる間は毎回 26.6 µs（host がいないと 3 µs）CPU を握る。内訳は返事の処理 4.2・次のバイトの取り出し 8.8・フレームを作って
    置く（CRC-8 を含む）13.1 µs で、DATA0 / DATA1 の読み書きはどれも約 0.1 µs と速い（命令の数そのもの、約 500 命令）。
    割り込みはどれも優先度 0 で入れ子にならないので、その間 USART の受信（バッファ 1 バイト、1 Mbaud で 10 µs ごと）が待たされる。
    pump・post・crc8 を RAM に置くと 19.5 µs、-O2 でも 25.5 µs で、1 バイトの時間を超える。
    **直した（2026-12-02、b742aaeb）**: コアが SysTick を一番遅いレベルに置く（ESP32 の FreeRTOS の tick と同じ）。millis() と
    micros() はカウンターから読む（tick が待たされても進む）。tick の更新は割り込みに対して不可分。DMSeq・SDI・DMDATA の
    見回りは、割り込まれた見回りがあれば呼び出しの側は手を出さない。V006 の 1 Mbaud × 40 回で 0 回（変更前 8 回）。
    V006・V003・X035 で runtime・system・selfsys・console-dmdata・console-sdi・uart が合格。InterruptPriority の例は、
    2 つ目の速いタイマーで入れ子を見せる形に書き直した（V006 で level 0 は 0 回、level 1 は 46 回）。V103（HPE なし）・
    V307（4 レベル）・H417 でも同じ試験が合格。
  - V006 の signals::test_pwm_timer の center-aligned で、切り替えの瞬間の半端なパルスが 2 個（許容 1）だった件は直した
    （2026-12-02）。attach() がプリロードを入れてから比較値 0 を書いていたので、走っているタイマーでは前の使い方の比較値が
    次の更新まで残っていた。順を入れ替えて、V006・X035 の signals が合格。
  - v003f4p6 の signals で、PWM・servo・timer input の周期が約 1.3% 短い（986 µs / 1000、2026-12-02。11-25 は 0.3%）。HSI の
    ずれで、データシートの -1.2〜+1.6%（0〜70℃）の中。試験の側を直した: timer input は DUT の時間の進み（micros() とホストの時計）を
    基準に判定、servo は幅の 3% を許容に足す。残る test_pwm・test_pwm_route・test_pwm_complementary は、WireSkein の duty の判定が
    公称の周期を基準にしているため（High 740 µs / 987 µs で比は合っている）。[wireskein] に送った（2026-12-02）。
    [wireskein] が main で直した（634788e1、周期ごとの duty で判定）。0.1.1 の後の版が出たら上げて、v003f4p6 の signals を流し直す。
  - v003f4p6 の signals::test_pulse_in で、pulseInLong(HIGH) の 1 kHz が 1 回だけ 265 µs（期待 253.5 ± 6.6）だった（2026-12-02、
    core-20261202T073950Z-bc266dd6）。同じ回の pulseIn と、すぐ後の流し直し（075245Z）は 253 µs。測る PWM はプローブが出し、
    DUT は micros() のループで読むだけなので、PWM の lease の変更とは関係しない。ループの途中に割り込みが 1 回入ったと見るが、
    どの割り込みかは未確認。再び出たら、そのときの割り込み（SysTick・コンソール）を調べる。
  - ユニット試験の例: `unit/network/test_network_host.py::test_lossy_link[4]`（パケットの欠けと入れ替わりを模した線で TCP）。
    2026-12-01 の全体の実行で 1 回落ち、その後の 11 回は通った。2026-12-02 に DHCP の 2 つと lossy_link を全出力つきで 15 回（60 件）流して全部通り、再現しない。1 回の時間が 1〜7 分とばらつき、ほかのセッションのビルドで
    PC が重いときの時間切れとみる。落ちたときの詳しい出力は残っていない（次に落ちたら -x と全出力で取る）。
- [ ] 依存の版を確かめる（`arduino-sketch-tool check`、ch32rv、ch32rv-toolchain、wireskein、oep-client-python、pytest-embedded-*）。
  2026-12-02: pytest-embedded / -serial を 2.11.1 に上げた（151a5950）。ほかの Python の依存は最新。sketch.yaml のライブラリ（U8g2・
  EspUsbDevice・EspUsbHost・RTT Stream・Adafruit の 3 つ）と esp32:esp32 4.0.0 は最新。**rp2040:rp2040 は 6.3.2 で、最新は 6.4.0**
  （Pico のピアの 5 つ。TinyUSB へのパッチの当て直しが要るので個別に判断）。`npx arduino-sketch-tool check . --recursive`
  でも同じ結果（work/ の外: 更新候補は rp2040 の 5 つだけ。ch32rv 0.28.0 が公開の 0.27.0 より新しいのは未リリースだから。
  Pico のピアの TinyUSB は手元のパッチ済みの写しで、未固定と出る）。
  12-17: oep-client-python 0.0.67、lock の全体（pytest-embedded / -serial 2.12.0、filelock・hidapi・portalocker・pyyaml）を上げた。
  ボード不要の試験 1019 件と、v203c8t6 の gpio・logic を実機で通した。例の TinyGFX 0.3.0 → 1.0.0（SoftUsbOledMonitor だけ
  残っていた）と Adafruit GFX 2.0.1 を上げた。rp2040:rp2040 は 12-19 に 6.5.0 へ上げた（上の 2.）。残りは work/ の中の古い写し（esp32 3.3.12 など。作業ツリーの残りで、本流ではない）。
  12-19: oep-client-python 0.0.68・pytest-embedded-arduino-cli 1.13.0 に上げた。単体試験 1015 件、v203c8t6（OEP）の gpio・logic、
  V103 Link の selfapi が通る。ch32rv 0.63.0・ch32rv-toolchain 23.1.8-1・wireskein 0.1.1・pytest-embedded-wireskein 0.0.8・
  -arduino-cli-ch32rv 0.0.10 は最新。sketch.yaml の古い版（rp2040 6.3.2）は .claude/worktrees の古い写しだけ。
  12-20: 変わらず最新（ch32rv 0.64.0、wireskein 0.1.2、oep-client-python 0.0.68、pytest-embedded-arduino-cli 1.13.0、
  -wireskein 0.0.8、-arduino-cli-ch32rv 0.0.10）。arduino-sketch-tool の更新候補（rp2040 6.3.2）は .claude/worktrees と work/ の写しだけ。
  同日: ch32rv 0.65.0・wireskein 0.1.3 に上げた（0.1.3 で pioc::test_pioc_dmx が既定の Rust の verify のまま X035・V205・H417 で
  PASS。pioc は 3 台とも全部 PASS、X035 は test_pioc_spi_tx が SKIP）。
  EspUsbHost 2.11.2（CCID の Escape を 0x6B で送る）が出たが、Arduino のライブラリの索引に載らない（索引作成のログはこの
  ライブラリを 12-19 23:04 UTC が最後で、リリースは 23:39 UTC。タグと library.properties の version=2.11.2 は正しい）。載ったら
  tests/sketch_support/usb_peer/device/peer_s3/sketch.yaml を上げ、x035c8t6-s3 の usb-peer-classes を流す（2.11.1 では PASS）。
  → 同日、タグ v2.11.2 を取り出して sketch.yaml を一時的に dir: に向け、x035c8t6-s3 の usb-peer-classes が PASS（Escape は 0x6b）。
  索引に載ったら版を書き換えるだけ。
- [ ] CI の例のビルドが全系列で警告なしに通る（`--fail-on-warning`）ことを、リリース候補のコミットで確かめる。

### 4. インストールと文書
- [ ] Windows・macOS・Linux で、公開の index から IDE 2 に入れて、例を書き込むまでを手で一度通す（CI の install-test に加えて）。
  Linux の udev（post_install と `ch32rv doctor --emit-udev`）の案内も通す。
- [x] README の入口（インストール → 最初の書き込み → 困ったとき）を、初めての人の目で読み直す。
  → 12-20 に読み直した: リンク・例のパス・UART の既定の端子（V003 PD5/PD6、V203・V307 PA9/PA10、X035 PB10/PB11）・udev の手順は
  合っていた。Generic で Blink を書き込んだときの #error が arduino-cli の指定しか示さず、例の端子も V003 に無い PC13 だったので、
  README と同じ「先頭に #define LED_BUILTIN PA1」を先に示すようにした（PA1 は全系列にある）。
  2026-12-02: インストールの次に「最初の書き込み」の節が無かったので足した（ボード・プローブと線・Blink・モニター・困ったときへ）。
  Generic のボードは LED_BUILTIN が無く Blink がそのままでは止まるので、`#define LED_BUILTIN PA1`（全 27 の variant にある端子。
  V003 と X035 でビルドを確かめた）を書いた。ほかの人の目での読み直しは残す。
- [x] 困ったときの節を作る（2026-12-02、docs/guide/troubleshooting.ja.md。README と docs の一覧から）: 読み出し保護（Remove Read Protection Before Sketch Upload）、BOOT キーと WAIT_FOR_BOOT、BOOT の間は
  ch32rv-app の口が無いこと、Linux の権限（udev）、デバッグの端子を手放したあとの戻し方、出荷時に保護された板（PPVision CH32X035）。
- [x] 英訳の対のずれを確かめる（`python3 tools/docs/pairdiff.py .`）。2026-12-02: 21 の対で差が出たが、全部がコードの中の訳した
  言葉（`<bytes>` と `<バイト数>` など）か、日本語版を正とする tests/TEST_PLAN.md の英語の要約で、中身のずれは無い。
- [x] ライセンス: 同梱しているベンダーのコード（EVT 由来のヘッダーなど）と外部のコードの表記と、LICENSE / NOTICE を確かめる。
  2026-12-02: WCH の著作権表示のあるファイルは無い（EVT 由来のコードは書き直して入れていない）。外部のコードは ArduinoCore-API・
  FatFs・lwIP・Mbed TLS・TinyUSB 由来の CDC の手順・rv003usb で、全部 README の表にある。lwIP と Mbed TLS の公開ヘッダーの場所
  （lwip/・netif/・mbedtls/・psa/・tf-psa-crypto/・extras/mbedtls-config-check/）を表に足した。vendor の 4 つの検証（fatfs・
  lwip・mbedtls の --check、check_api_sync）は一致。配布のアーカイブには各ライセンスのファイルと LICENSE、bootloaders/ が入る
  （gen_index の build_archive で確かめた）。
- [x] CHANGELOG の正式版の節（何を約束するか、前の版からの移行の注意）を書く。12-18 ユーザー: 何も約束しないので、約束の節は書かない。
- [x] 文書のリンクをそろえる（2026-12-04 ユーザー）: 日本語版から日本語版へのリンクが無い（英語版や README.md に飛ぶ）、
  対の版へのリンク（`[English](README.md)` / `[日本語](README.ja.md)`）が無い文書がある、文書によってリンクの書き方が違う
  （相対パスの深さ、`../../README.ja.md` と見出しへのリンク、表の中と箇条書きの中、コードの `` ` `` で囲むか）。決めること: 書き方の
  規則（docs/ の規則の文書に 1 つ）と、それを確かめる道具（tools/docs に、リンク切れ・言葉の違う版への飛び先・対のリンクの有無を
  見る検査。unit test に入れる）。まとめて直す。
  → 2026-12-08: 規則は docs/dev/link-rules.ja.md、検査は tools/docs/check_links.py（`--fix` で言語の違う版へのリンクを向け直す）と
  tests/unit/test_doc_links.py。直す前: リンク切れ 6（SerialSoftUSB の改名の取りこぼし）、言語の取り違え 1、対の版へのリンクが
  無い 22 本（ライブラリの README）。全部直して 0。
- [x] 文書に検証の経緯と日付を書かない（2026-12-04 ユーザー）: 「どちらも実機で動作を確かめています」「〜で確かめた」のような
  確かめた・確かめていないの表記と、「（2026-10-14）」のような日付をやめる。利用者向けの文書（README、docs、例の README、
  ライブラリの README、コードのコメントの利用者向けの部分）は、今の動きと制約だけを書く。確かめた経緯は CHANGELOG・TODO・
  コミット・tests/ の文書に置く。全体を洗って直す（`grep` で「確かめ」「実機」「20[0-9][0-9]-[01][0-9]-」を拾う。数は多い）。
  未確認で使い方に効くもの（「この系列はビルドだけ」など）は、確かめた・確かめないの言い方でなく、対応の表の印などで示す。
  → 12-20 洗い直した: 利用者向けの文書（README・docs・ライブラリと例の README）に残っていた日付は例の出力と初期値だけ。経緯の
  言い方は usb の「確かめていない構成」の節（表に替えた。文が表と食い違っていた所も直した）、hid-serial の速さ、chip-caveats・
  memory の 2 か所を直した。残りは対応表の確認／未確認の印と、アプリが中で確かめる動作の説明。
  済（2026-12-08）: ルートの README、libraries/ のライブラリと例の README、bootloaders/、docs/ の利用者向けの文書（usb・chip-caveats・
  upload-routes・flash-store・printf-float・debug-output・sketch-guide・support-status・small-sketch・logging）。flash-store と
  printf-float の確かめた記録は tests/instrumented/flash/MEASUREMENTS.ja.md と tests/unit/printf-float-checks.ja.md へ。ソフト USB の測定の記録は
  tests/instrumented/softusb/MEASUREMENTS へ移した。残り: docs/ の設計・測定の記録（filesystem・flash-raw・h417-*・network-stack・toolchain など。下の docs/ の整理で開発者向けへ）、
  （peripheral-support は 12-17 に済: 生成器の備考から日付と確かめた記録を外し、生成器を文書のリンクの形と V103 の OpenHarmony に合わせた）、
  （対応の表の「確かめた」の列は 12-17 に印にした: UsbHost は「対向試験 ●」、UsbPd は「実機 ●」）、（README の試験の説明は 12-17 に tests/instrumented/LIBRARIES.ja.md へ移した: 12 ライブラリの「試験」「Tests」の節）、コードのコメント（12-17: 公開ヘッダーに日付は無い。同梱の mbedtls の 2 か所だけ。
  internal/ と .c の 201 か所は開発者向けのメモとして残す）。例のコメントと README の日付も外した。残りは docs/ の設計・測定の記録で、下の docs/ の整理と一緒に。
- [x] docs/ の整理（2026-12-04 ユーザー）: 必要な情報に内容を組み直し、数を減らしてまとめる。今は 1 つの話題が複数の文書に
  分かれ、作業の記録に近い文書（設計の検討・測定の記録・計画）と利用者向けの文書が同じ場所に並ぶ。決めること: 利用者向けの
  構成（はじめに・ボード・書き込み・機能ごとの使い方・困ったとき・リファレンス）と、開発者向けの文書の置き場（docs/dev/ など、
  または tests/・TODO へ移す）。英語版も整える（今は日本語だけの文書が多い。対の版を作り、pairdiff で対のずれを見る）。
  （12-17: 利用者向けの 17 本に英語版を作った。困ったとき・書き込み経路・系列ごとの実装範囲・注意点・USB・デバッグ出力・ログ・GDB・UIAPduino・スケッチの組み立て方・メモリ・小さくする・Flash 使用量・printf・フラッシュへの保存・公開 API・docs/README。訳すときに経緯（版の「から」、コミット、日付、TinyUSB・newlib・GCC の頃との比べ）を日本語版からも外した。英語のページのリンクは英語版へ付け替え、check_links は全部 0。残りの日本語だけ: peripheral-support（生成器が日本語だけを出す。英語は生成器に英語の表の文字列が要る）、examples-build-rules、保守者向けの全部（下の整理で置き場を決めてから）。）
  上の 2 つ（リンクの規則、経緯と日付を書かない）と一緒に進める。
  12-18 ユーザー: 開発者向けも全部英語版を作る。その前に構成をゼロベースで見直し、上位の文書から読む順序が分かるように書き直してよい。
  12-18 済: docs/ を guide/（使いかた、読む順）・reference/（引く表）・dev/（コアの開発）・adr/ に分け、docs/README を上から読む順にした。
  docs/ の全部・tests/ の全部（README・BENCH・BENCH-WIRING・RECORDS・peer/usb・LIBRARIES・小さい README・測定の記録）・tools の
  README に英語版。peripheral-support と BENCH-WIRING は生成器が両方の言語を書く（訳の無い行で止まる）。日本語だけに残すのは
  TODO.ja.md（作業のメモ）だけ。消したもの: peripheral-plan（unimplemented へ）、vs-ch32-hal・unused-peripherals（注意点と
  parallel-capture へ）、FEATURE_CANDIDATES（10 月の採否の記録。未実装の一覧と project-scope が引き継いだ）。訳しながら直した
  既存の不具合: 対応表の CAN が未実装・V103 が眠らない、CDC の書き込みの時間切れの既定（250 ms）、V203RB の状態、
  tests/README の xPack の取得と共通ロックの記述、periph の試験・coverage・BENCH が CAN・I2S・QSPI を未実装としていた、
  RECORDS・peer/usb が CH32RV の相手に isochronous・NCM が無いとしていた（CH32RV_PEER_LACKS は空）、tools/index の
  tools_xpack_gcc.json。

## 要望（2026-11-30 ユーザー）

- [x] **ソフト USB の自動書き込みの入口（2026-12-09 ユーザー: HID 経由と DFU の両方、HID が無いときの DFU の既定、使い方ごとの得失）。**
  決定（2026-12-09 ユーザー）: SerialSoftUSB は CMD 'B' を常に持つ（シリアルのスケッチは書き換えが多い）。DFU ランタイムは
  宣言したときだけ（`CH32RVSoftUsbDeviceDfuRuntime dfu;`、`config.dfuRuntime` は廃止。実行時の false ではコードの大半が残っていた:
  8,844 → 8,624 B）。キーボードだけのスケッチは入口なし（BOOT / RESET）。返事のフレームは入れない（SET_REPORT の状態ステージで
  受け取りが分かり、ACK が落ちたら次の SETUP で再起動する）。ch32rv は DFU_DETACH を先に、無ければ CMD 'B'、1 秒後に残っていれば
  もう 1 回。V003 の flash: キーボードだけ 8,000 B（DFU 宣言 +936 B / RAM +20 B）、シリアル＋キーボード 10,324 B（CMD 'B' +228 B）。
  ベンチ: V006・8-1 で softusb・softusb-hid・softusb-upload（[ch32rv] の作業中のビルド c7363204）が通った。手での書き込みで
  DFU_DETACH・CMD 'B' とも 1.3〜1.6 秒（同じイメージ）。
  ch32rv 0.54.0（CMD 'B' 入り）を同梱し、同梱の版で V006・8-1 の softusb-upload・softusb が通った。
  - [ ] ユーザーの Windows で V003 の受信を測り直す（エッジの受信の後）。壊れた SETUP は STALL で返し、普段は遅くなるだけ
    （SerialSoftUSB は ch32rv がやり直し、データ段はフレームの CRC で見つけて送り直し）。ただし列挙の要求（SET_CONFIGURATION など
    データ段の無いもの）に当たると失敗になり、Linux は再試行しないので構成なしで残る。Windows では認識の失敗になりうる。
  - [x] V006 の softusb-hid が、まれにレポート記述子の GET_DESCRIPTOR で STALL（EPIPE）になる。2026-12-09 に、割り込み側の
    スタックを減らした変更の前と後を交互に 30 回ずつ流して、どちらも 1 回ずつ起きた（変更前 38 回中 1 回、変更後 42 回中 1 回）。
    前からある症状。壊れた SETUP への STALL と見ているが、エッジの受信の echo の 2858 組では 0 回だったので、列挙の直後（カーネルの
    ドライバーを外した直後）に多いのかを確かめる。8-1 ではまだ見ていない。
    → 12-20 に v006f8u6-407f（今のコア、softusb-hid の像）で、PC からレポート記述子の GET_DESCRIPTOR を条件を変えて送った。
    割り込み IN の読みなし 2000 回・読みながら 2000 回・カーネルのドライバーの付け外しの直後 300 回・バスのリセットで列挙し直した
    直後 350 回（うち 200 回は待ちなしで BOS と MS OS 2.0 を先に読む、試験と同じ順）・ハブの口の電源を切り入れたコールドスタートの
    直後 60 回、計 4710 回で STALL 0。12-09 の 2 回は同じ日のエッジの受信の前の像で、壊れた SETUP がベンチで 0 になったのと
    同じ原因と見る。閉じる（8-1 は 8-1 の softusb-upload で見る）。
  - [x] 8-1（UIAPduino）で、Upload Using Programmer（`ch32rv flash … --reset run --probe oep://…`、`--before` なし＝既定の
    reset-halt）がよく落ちる。原因は書く前のリセット: V003 が USB から外れてつなぎ直す間に書き込みが壊れる（[oep] が特定）。
    2026-12-09 に IDE の経路で交互に 5 回ずつ: 既定は 3 回失敗（verify-mismatch 2、write_block fault 0x03 1）、通った 2 回も
    33.7 s で 94 ページを書き直し。`--before halt` は 5 回とも 3.1〜3.2 s・書き直し 0。ただし halt で固定すると V006 では
    ホストがリセットを繰り返して口の電源を切り直すので、レシピでは直さない。ch32rv 2424e47 の `--before auto`（既定）が、
    ハードの USB が列挙済みならその場で止め、ソフト USB なら D- を Low に保って書く。IDE の経路（レシピは変えず）で 8-1 は
    6 回とも 3.1〜3.2 s・書き直し 0、V006・X035 も通った。ch32rv の次の版が出たら同梱して、8-1 の softusb-upload で確かめる。
    → 12-20: 同梱の ch32rv 0.65.0（--before auto 入り）で 8-1 の softusb-upload を 3 回: プローブの書き込みは 3.01〜3.05 s・
    書き直し 0・verified、3 回とも PASS。
  - [x] rv003usb のブートローダーが V006 で SET を約 24 % 送り直す件（t0 の不具合とは別）。普段は書き込みが遅いだけだが、次を確かめる:
    壊れたデータが ACK されて書かれる道が無いか（rv003usb が CRC を見てから ACK するか、ch32rv が書いた後に読み比べるか）、
    送り直しが重なって host が諦め、書き込みが失敗する条件（ハブ・PC）。疑い: SYNC から決まった位置で読む受信の幅
    （V006 は D- と D+ の時刻のずれで幅が動く。コアはエッジの受信で解決した）。
    → 12-20 に v006f8u6-407f（BOOT 領域は出荷の rv003usb-v006-led-pc4、MD5 19c1d0fd を読んで確認）で測った（usbmon で制御転送を数える）。
    - 送り直しの正体: SET_REPORT（0x03aa）の失敗（-32、0.5〜5 ms で返る）が 1 回の書き込みで 15〜20 %（36 ページ、約 680 回）。
      長さに比例し、48 B 10 %・72 B 16 %・128 B 24 % で、DATA の 8 バイトのパケットあたり約 1.7 %。IN（GET_REPORT 128 B）は 1 % 未満。
    - 壊れたデータが書かれる道は無い: rv003usb は DATA の CRC が合わないと ACK せず捨てる（rv003usb.S の crc_for_tokens_would_be_bad_maybe_data）。
      ch32rv 0.63.0 は書いた後に読み比べる（「verified」）。2 つの像を交互に 10 回書いて 10 回とも verified。
    - rv003usb の受信の待ち（data_crc の VOOXDELAY、出荷は 3 個）を 2 個・4 個にした版を xPack GCC 14.3 で作って入れ替えても
      13〜19 % で変わらない（出荷の像は同じ手順で MD5 まで一致。測った後に元の像へ戻して読み比べた）。
    - 同じ板・同じ配線で、コアのソフト USB（SerialSoftUSB、エッジの受信）は SET_REPORT 64 B を 440 回で失敗 0。原因は rv003usb の
      V006 での受信（SYNC から決まった位置で読む形）で、配線や PC ではない。
    直すのは rv003usb の受信をエッジの形に書き換えるか、ブートローダーを自前に替えるかで、どちらも下の「UIAPduino のブートローダーを
    入れ替えられるように」の項目の中で扱う。書き込みは今も確実に通る（遅いだけ）ので、この項目は閉じる。
  - 8-1 で 1 回、プローブで書き直した直後の列挙で SET_CONFIGURATION が STALL（kernel: can't set config #1, error -32）になり、
    構成なしのまま残った（Linux は再試行しない）。壊れた SETUP に STALL を返す 12-03 の対策が、データ段の無い要求では失敗として
    返る形。2026-12-09 のエッジの受信で、ベンチの壊れた SETUP は 0 になった（下の V006 の受信の項）。再現が出ないか見るだけ。
  今の DFU ランタイム（DFU_DETACH）は Windows でも通った（[dev-win]、WeAct V006: arduino-cli upload の往復 9/9、列挙 20/20、
  ドライバー不要。書き込みは Windows 11〜12 秒・Linux 3.6〜5.0 秒、口の種類の表示がアプリでも「bootloader」→ [ch32rv] に報告）。
  入口の試作 `CH32RV_SOFTUSB_ENTRY`（未コミット）を同じ物差しで測った。flash / RAM は V003 で入口なしとの差:
  DFU +764〜824 B / +12〜16 B、SerialSoftUSB のフレームの CMD 'B' +220 B（シリアルのときだけ）、GET_DESCRIPTOR(文字列 0xB0)
  +204〜212 B、それに GET_REPORT(feature, ID 0xB0) を足して +252〜260 B（V006 もほぼ同じ）。
  - 文字列: Windows はキーボードを権限 0 で開いて HidD_GetIndexedString で送れる（キーボード・シリアルとも 3/3）。Linux は usbfs の
    権限が要り、配っている udev の規則は名前 CH32RV の DFU か SerialSoftUSB の報告の記述子（hidraw）が目印なので、DFU の無い
    キーボードだけのスケッチは一般ユーザーから触れない（ベンチは試験用の規則で 0.61 秒で入った）。macOS は未確認。
  - feature: Linux の hidraw は ID 0xB0 をそのまま送る（0.19 秒で入った）が、Windows は記述子に ID の無い HID では 0 で送り届かない
    （0/3）。キーボードは feature が無く断られる。持ち運べないので外す。
  - DFU は入口であると同時に目印（udev、ch32rv の discovery、Windows の WinUSB）。HID 経由にするなら目印も決める。
  - 試作は返事の後すぐ再起動し、host には要求の失敗（Pipe / err 31）が返る。採るなら状態ステージの後に再起動する。
  - 別件: ENTRY=5 の Echo を書いた直後・リセット後に 1 回ずつ HidUsb の Code 10（約 75 回中 2 回、再現せず）。
- [ ] **ANY の flash の大きさと内蔵フラッシュの raw の前提（2026-12-08 ユーザー、調査だけ。どうするかは未定）。**
  - [x] ch32rv に RAM の確認を足す（2026-12-09 ユーザーの方向。[ch32rv] に依頼済み）: 像の ALLOC の section が石の RAM
    （chip ID から DB）の外にあるときだけ、書く前にエラー。確約が取れない場合は通す（RAM の分け方を option bytes で変える系列は
    選べる最大と比べる、DB の知らない領域・RAM の大きさが無い石・HID の経路は確かめない）。入ったら V006（62K/8K 用の像と ANY）と
    ramsplit の系列で確かめる。
    → ch32rv 0.55.0 で入った。12-20 に 0.63.0 で確かめた: v006f8u6-407f に .stack を 16 KiB の位置へずらした ELF は書く前に exit 2
    （「linked for 16 KiB of RAM … has at most 8 KiB」）、元の ELF（62K/8K 用）と ANY（16K/4K）の像は書けた。V407WEU6 の
    ramsplit=512k_200k（RAM が最大の選択）の像も書けた。
  - 2026-12-09 ユーザー: 「既定ならどの型番にも載る」は死守しない。CH32V006 は 9 型番のうち F4U6 だけ 16K/4K（ほかは 62K/8K）で、
    ANY がこの 1 つで 1/4 になる。ANY のほかに代表値の項目（COMMON。値が変わるのは V006・V103・V203）を置く案も見たが、
    ANY は今のままにし、WeAct の V003・V006 を個別のボードにした（2026-12-09 ユーザー）。
  - ユーザーの前提: 保存の機能は持たず、raw のアクセスだけを出す。どこを使うかは利用者が決める。書き込みのツールは「イメージの分だけ
    書き換え、その先は残す」だけ（イメージの終わりは書き込むファイルの中身で分かるので、保存の区画の番地は要らない）。
  - 今のずれ: コアの `CH32RV_FLASH_STORE`（リンカが LENGTH(FLASH) の終わりに `.ch32rv_store` を置く。2026-10-28 の PERSIST-01 の
    「出すもの」の表の「領域の確保（リンカの区画、M13）」から入れた）と、ch32rv がその番地を読んで、スタブの経路（全体を消す方が
    速い。V307 の 97 KB で全体 4.2 秒、ページごと 30 秒）で区画だけ退避・書き戻す作り。ANY を最大にできない理由はこの区画だった。
    前提どおりなら、スタブの経路でイメージの分だけを速く消す方法は ch32rv の中の話になる。
  - ほかに「flash の終わり」をリンクで決めている所: Update の一時置き場（`ch32rv_flash_size()` = `_ch32rv_flash_length`、
    ch32rv_flash_install.c。使う人向けの機能なので、石の本当の大きさで決めるか、受け取る前に断るかが要る）と
    `getFreeSketchSpace()`。`CH32RV_FLASH_SIZE`（= upload.maximum_size）は FS の設定（FSConfig.h、64 KB 以下で小さく）が見る。
    RAM はスタックを RAM の終わりに置くので、ANY は最小のまま（flash とは違う）。
  - 区画を使うのは、例 FlashSettings・FlashSettingsTwoBanks・試験の flash と、ブートローダーの例 4 本（控えの置き場）。
  - ユーザーの見方（2026-12-08）: `CH32RV_FLASH_STORE` 自体が要らず、それを前提にした今の作りがおかしい。前提にして積んだもの:
    リンカ 3 本の区画と収まらないときの ASSERT、ch32rv の区画の退避・書き戻しと platform.txt の keep-store・Erase Flash の表示、
    Update の一時置き場（区画の手前まで）、例 6 本と試験、文書（flash-store・public-api・upload-routes・usb・troubleshooting・
    Update の README・generate.py・peripheral_matrix.py）。`CH32RV_FLASH_FAR_STORE` も同じ扱い。`CH32RV_FLASH_FAR_CONST`（遅い
    領域に定数を置く、イメージの一部）は別物。外すなら考えること: 場所を利用者が決めると、Update の一時置き場が利用者のデータを
    上書きしうる（ESP32 はパーティションの表で分ける。`Update.begin()` に使ってよい範囲を渡すなど）。
  - `.ch32rv_store` は要らない（2026-12-08 ユーザーと整理）。ch32rv が書き込み直しで残すには、書き込むイメージの範囲が分かれば足り、
    スタブの経路の全体消去で何を書き戻すかも、イメージより先の消去値でないページを読めば分かる。区画は容量を確保していない:
    FlashSettings（V003）の ELF で `.ch32rv_store` は NOBITS、0x3FC0 から 64 B、LOAD はファイル上 0 B。IDE の大きさの表示
    （3140 B / 16384 B）にも最大の大きさにも入らない。していることは、名前に flash の最後の番地を割り当てることと、コードが重なったら
    リンクを止めることだけ（利用者がスケッチに番地を書くのと同じで、検査が付くだけ）。
  - FLACAP（ESIG）のベンチの読み（selfsys の `getFlashChipSize()`）: V003 16K・V006K8U6 62K・X035 62K・L103 64K・V103 64K・
    V203C8T6 64K・M030 16K・V205RCT6 256K・H417 960K は型番どおり。V203RBT6 160K・V208WBU6 160K・V307VCT6 288K・V407WEU6 576K は
    zero-wait の分け方で選べる最大の値に見える（既定のメニューで動いた後。未確認）。X315MCU6 は 0xE339 KiB（署名が無い）、
    M030G8R7 は 16K（資料は 64K、device-data で未解決）。
  - ほかのコア: STM32duino の EEPROM は `LL_GetFlashSize()` を実行時に読み最後のページに置く。arduino-pico はボードの flash の
    メニューからリンクで決める。
  - ch32rv（0.53.0、[ch32rv] の回答）: コードの大きさは WCH-Link・OEP・HID で石の flash と比べて断る（ISP は X035 だけ、DFU は無し）。
    保存の区画と RAM の側は比べない。

- [x] ライブラリのログの残り（黙って false / 0 を返して戻る所）: 内部の部品の関数（端子ごとの試し、制御要求の答え、送り待ち）は、公開の
  入口がまとめて理由を出すので入れていない。公開の関数で足りない所が見つかったら足す。済（2026-12-01）: コアの周辺、同梱の全ライブラリの
  begin() と公開の入口（Network・USB Device / Host / PD・CH32RV* の全部）。失敗の理由が分かる文にし、普通に起きる失敗は Verbose にする。
  2026-12-02: begin / attach / start / setPins / connect の名前の公開の関数で、ログなしに false を返す所を機械的に洗い出し（約 80 か所）、
  外側の入口が理由を出していないものに足した（上の CHANGELOG の行）。残りは、ピンの版がまとめて出す pad の版の重ね、系列に無いときの空の
  実装、`_error` を持つ Update。問い合わせ（available() など）と write() の 0 はログにしない。
  2026-12-20: 11 月からの変更を同じ形で洗い直した（begin / attach / start / setPins / connect / open / mount の名前は、残りがすべて
  pad の版の重ねか系列に無いときの空の実装で、外側か内側が理由を出していた）。設定の関数（set*）で引数を黙って断る 9 か所に足した。
  送る関数（send* / write*）の false は、相手の都合で普通に起きるのでログにしない。
- [ ] **V003 などでソフトウェア USB をアプリでも使う（独自実装、2026-11-30 ユーザー）。** UIAPduino のように USB を GPIO で
  ビットバングする板で、スケッチの実行中も USB を動かす。rv003usb は使わず、コアの独自実装にする。ch32rv と連携して
  次の 2 つをする:
  - **自動書き込み**: IDE の書き込みで、ch32rv が動いているスケッチに USB で頼んでブートローダーへ移し、そのまま書く
    （今は BOOT の操作が要る。ハードウェア USB の系列の ch32rv-app:// と DFU_DETACH / 1200 bps の touch と同じ体験）。
  - **シリアル転送**: スケッチの Serial 相当の出力を USB で流し、ch32rv の monitor で読む（入力も）。
  決めること: USB のクラスと約束事（ch32rv と決める。ドライバ無しで開ける HID か、など）、ブートローダーへの入り方（今の
  ブートローダーの約束事）、費用（flash / RAM / CPU 時間、V003 の 16 KB に入るか）、USB の割り込みとほかの処理の両立
  （タイミングに厳しいビットバング）、対象の系列（USB の無い V00x / M030 / V103 など）と板の配線（D+ / D- のピンとプルアップ）。
  ch32rv 側の discovery / monitor / upload の対応は [ch32rv] と進める。
  - [x] ソフト USB の HID のクラス（2026-12-04 ユーザー: キーボード、マウス、ゲームパッドなど。CH32RVUsbDevice とどこまで
    似た使い方にできるか）。CH32RVUsbDevice の HID は `CH32RVUsbDeviceHidKeyboard`（write / tapKey / tapUsage / pressUsage /
    releaseAll / setLayout / ledState / enableNkro）、`HidMouse`（move / wheel / click / press / release）、`HidGamepad`（6 軸、
    ハット、32 ボタン。send / sendReport）、`HidConsumerControl`、`HidSystemControl`、`HidVendor`、`HidCustom`。まず測ること・
    決めること:
    - Low Speed の制約: 割り込み転送のパケットは 8 バイトまで、間隔は 10 ms 以上。ブートプロトコルのキーボード（8 バイト）と
      マウス（3〜4 バイト）は 1 パケットに入る。ゲームパッドの 6 軸・32 ボタン（CH32RVUsbDevice の報告）は 8 バイトを超えるので、
      複数パケットに分けるか、LS 用に小さい報告（例: 4 軸・16 ボタン・ハット）にするかを、Windows / Linux / macOS が受けるかで決める。
    - 今の SerialSoftUSB は EP0 の Feature 報告だけで、割り込み IN のエンドポイントが無い（試作の段階では EP1 IN を動かした:
      2026-12-01 の rv003usb 相当の試作）。入力の HID には IN のエンドポイントと、そのトグルと NAK の扱いが要る。
    - 複合デバイス: HID シリアル（ch32rv の monitor / CMD `B` の自動書き込み）を残したまま、キーボードなどを同じデバイスに
      足せるか（インターフェース 2 つ、記述子の大きさ）。残せないと自動の書き込みが無くなる。
    - 形: CH32RVUsbDevice の `device` に部品を足す形（`CH32RVUsbDeviceHidKeyboard keyboard(device);` → `device.begin()`）に
      そろえるか、SerialSoftUSB の 1 つのオブジェクトに寄せるか。クラスの関数名（write・tapKey・move・click・send）は
      CH32RVUsbDevice と同じにし、キーボードの配列の表（setLayout）は共通にできるかを見る。違いは README に表で出す。
    - 費用: V003 の flash 16 KB・RAM 2 KB に、SerialSoftUSB と一緒に入るか（クラスごとの flash・RAM を測る）。
    - 試験: ホストの PC で、hid の入力として届くか（evdev / hidraw で読む）。ベンチの UIAPduino（8-1）で自動にできる。
  - [x] ソフト USB のクラスの構造を見直す（2026-12-04 ユーザー: `CH32RVSoftUsbDevice` のような土台のクラスがあり、その上に
    SerialSoftUSB が乗る形のほうが好ましいかも）。今の SerialSoftUSB は、デバイス（ビットバングの送受信、EP0、記述子、HSI の
    合わせ、CMD `B`）と HID シリアルのフレームが 1 つのオブジェクトにまとまっている。CH32RVUsbDevice の形（`CH32RVUsbDevice`
    の上に `CH32RVUsbDeviceCdcSerial`・`HidKeyboard` などの部品を足す）に寄せると、上の HID の拡張と複合デバイスがそのまま
    乗る。決めること: 土台と部品の分け目（記述子・エンドポイントの割り当て・SETUP の振り分けを土台に）、名前（`SerialSoftUSB`
    を残すか、`CH32RVSoftUsbDevice` + `CH32RVSoftUsbHidSerial` にするか。リリース前なので互換のために曲げない）、V003 の RAM /
    flash で増える分（仮想関数や振り分けの表）、CH32RVUsbDevice と部品のクラスを共通にできるところ（キーボードの配列の表、
    報告の組み立て）。試作して、今の SerialSoftUSB と flash・RAM・速さを比べてから決める。
    - 2026-12-04 調べたこと・方針: CH32RVUsbDevice をそのままソフト USB で動かす形は無理（いちばん小さい SerialUSBEcho でも X035 で
      flash 14.7 KB・RAM 2.6 KB、Keyboard は 24.4 KB / 2.4 KB。V003 は 16 KB / 2 KB）。なので CH32RVUsbDevice と同じ形・同じ関数名の
      軽い一式にする: `CH32RVSoftUsbDevice device;` に `CH32RVSoftUsbHidSerial`（今の SerialSoftUSB の中身）・`CH32RVSoftUsbHidKeyboard`
      などを足して `device.begin()`。定義済みの `SoftUsbDevice` と `SerialSoftUSB`（`USBDevice` と `SerialUSB` と同じ扱い）を置き、今の
      `SerialSoftUSB.begin()` だけの使い方も残す。キーボードの配列の表とキーの定数は CH32RVUsbDevice のものを共通にできるか見る。
    - 今の作りで密なところ: HID シリアルのフレームを EP0 の IN の返信に作りながら流す（`ep0_reply(..., frame_src)`・`ctl_frame`）、SET_REPORT の
      中身を 8 バイトずつ受けながら CRC を回す（`frame_chunk`）。土台には「返信の中身を 8 バイトずつ作る関数」「OUT の中身を 8 バイトずつ
      受ける関数」の 2 つの口を設け、HID シリアルはそこに乗せる（速さを落とさない）。
    - EP1 の割り込み IN: 記述子にはあるが、アセンブリはいつも NAK（`isin` の `bnez t1, nak`）。入力の HID（キーボード・マウス・
      ゲームパッド）には、EP1 の IN の受け皿（前もって作った DATA0/1 のパケット、ACK を待って次へ）を足す。EP0 の受け皿と同じ形。
    - 進め方: (1) 今の動きのまま土台と HID シリアルに分け、flash・RAM・echo の速さ・softusb の試験が変わらないことを確かめる。
      (2) EP1 の IN をアセンブリに足す。(3) キーボード・マウス・ゲームパッドを足し、複合（HID シリアル + キーボード）で ch32rv の
      monitor と CMD `B` が残ることを確かめる。(4) V003 で入る組み合わせの大きさを README に表で出す。
    - (1) 済み（2026-12-04）: `CH32RVSoftUsbDevice`（EP0・標準の要求・記述子・ピン・CMD `B` の再起動、`CH32RVSoftUsbDevice.cpp`）と
      `CH32RVSoftUsbDeviceHidSerial`（フレーム、`SerialSoftUSB.cpp`）に分けた。名前は CH32RVUsbDevice の `CH32RVUsbDeviceHidKeyboard` の形。
      部品の口は仮想関数でなく flash の型の表（`CH32RVSoftUsbFunctionType`: 記述子・報告の記述子・setup・outData・packReply。
      CH32RVUsbFunctionType と同じ考え）。仮想関数だと第 2 の vptr とサンクで大きく、表のほうが小さかった。デバイスは 1 つ（バスの状態が
      1 つ）なので部品は常に `SoftUsbDevice` に加わる（コンストラクタに device を取らない）。構成の記述子は部品の記述子を 1 バイトずつ
      つないで作る（RAM に組み立てない）。クラスの要求（0x21 / 0xA1）は振り分けの先頭（後ろだと echo が約 7% 遅くなった:
      SETUP から最初の IN まで約 20 µs の余裕に効く）。UIAPDUINO_V003_V14: SoftUsbEcho 7348 → 7928 B / 808 → 848 B、
      UIAPduinoBootloader 11212 → 11752 B / 804 → 844 B、SoftUsbOledMonitor 13676 → 13996 B / 1372 → 1392 B（RAM は SerialSoftUSB の
      実体が一覧に載って LTO で消えなくなった分）。8-1: softusb PASS（1714・1772 B/s、前は 1697・1726）、`ch32rv monitor --source hid`、
      アプリからの CMD `B` → `ch32rv boot hid flash` も通った。V006・V203（スタブ）・V003 24 MHz（スタブ）のビルドも通る。
    - (2) 済み（2026-12-04）: EP1 / EP2 の割り込み IN。SuState の末尾に `ep_in[2]`（送るパケットへのポインタ、0 は無し）。タスクが
      `SoftUsbDevice.sendInterruptIn(ep, packet, data, len)` でパケットを作ってポインタを置き、ホストの ACK でアセンブリが 0 に戻す
      （`interruptInBusy()`）。トグルは C 側（`ep_tog`、SET_CONFIGURATION・CLEAR_FEATURE(HALT)・バスリセットで DATA0）。パケットの
      置き場は呼ぶ側が持つ（使わないスケッチは RAM 8 B だけ）。SoftUsbEcho 7928 → 8004 B / 848 → 856 B。8-1: HID シリアルの 8 バイトの
      入力報告を EP1 で回して毎秒 125 個（bInterval 10 ms → 8 ms）、抜け・重複なし、`ch32rv monitor --source hid` と同時でも同じ。
      softusb PASS（1682・1777 B/s）。
    - (3)(4) 済み（2026-12-04）: ライブラリを CH32RVUsbDevice にそろえて CH32RVSoftUsbDevice に改名（`SerialSoftUSB.h` はそのまま、
      `dot_a_linkage=true` で名指しした部品だけリンク。前は .o が全部リンクされ、使わない `SerialSoftUSB` が interface 0 に載って
      キーボード＋マウスが 3 本目の割り込みエンドポイントで断られた。アセンブリは EXTI のハンドラが weak の上書きだけで引かれない
      ので、begin() から `ch32rv_su_decide` を参照して引く）。`CH32RVSoftUsbDeviceHid.h`: `HidKeyboard`・`HidMouse`・`HidGamepad`
      （関数名・報告の型・定数は CH32RVUsbDevice と同じ。`CH32RVUsbDeviceTypes.h` とキーボードの配列の表 19 個をコアへ移して
      両方のライブラリで共有、X035 の Keyboard は 24432 B のまま）。各クラスは自分のインターフェースと EP（番号 + 1）、報告 ID なし、
      キーボード・マウスは boot。低速の割り込み EP は 2 本なので 1 デバイスに 2 つまで（3 つ目は begin() が false）。ゲームパッドは
      8 バイト（6 軸・ハット 4 ビット・ボタン 12）。型の表に `endpointOffset`（記述子の bEndpointAddress を番号から入れる）。
      8-1: キーボード（F13・Ctrl+F14・a / Shift+z / 1 / Shift+1、LED、GET_REPORT、SET / GET_PROTOCOL）・マウス（移動・ホイール・
      右クリック）・ゲームパッドの報告が pyusb で正しく、カーネルの usbhid も input として受けた。キーボード＋マウス（シリアル
      なし）も列挙。シリアル＋キーボードで `ch32rv monitor --source hid` と CMD `B` → `boot hid flash` も通る。試験のケース
      softusb-hid（シリアル＋キーボード、両インターフェースをカーネルから外して EP2 を読む。打鍵は PC に届かない）を足して PASS、
      softusb も PASS（1760・1781 B/s）。例 SoftUsbKeyboard、README に HID の節と大きさの表（キーボードだけ 6648 B / 828 B、
      シリアル＋キーボード 10072 B / 908 B など）。
    - 済み（2026-12-04）: `SoftUsbDevice.begin(CH32RVSoftUsbDeviceConfig)`（vid・pid・deviceVersion・manufacturer・product・
      serialNumber・maxPowerMilliamps。既定は CH32RVUsbDevice と同じで、既定の値のマクロは CH32RVUsbDeviceTypes.h へ移して共有。
      製品名は型番、製造者 ch32-riscv-ug。文字列は ASCII から 1 バイトずつ UTF-16 に）。部品の型の表に reset（デバイスの begin で
      状態を新しく: HID シリアルの待ち行列、HID の protocol・LED）。SoftUsbEcho 8024 → 8316 B / 856 → 880 B。試験のケース
      softusb-mouse・softusb-gamepad（同じスケッチをビルドフラグで、boot マウスの 3 バイトも）を足して、softusb・softusb-hid と
      4 つとも PASS（softusb 1782 B/s）。試験のスケッチは製品名 "softusb-test" で、試験はその名前で探す。
    - 済み（2026-12-04）: `HidConsumerControl`・`HidSystemControl`・`HidCustom`（自分のインターフェース。Custom は型の表を
      オブジェクトに持つ）。HID の記述子の wDescriptorLength はデバイスが型の表から入れる（インターフェースの記述子を共有）。
      試験のケース softusb-consumer・-system・-custom（送るのは害の無い値だけ: 予約の usage、Wake Host、ベンダーのページ）を
      足し、HID の 6 ケースと softusb が PASS。
    - [ ] WeAct CH32V00x CoreBoard と rv003usb のブートローダー（2026-12-07〜08、ユーザーの依頼）: bootloaders/uiapduino を UIAPduino
      専用（3 つの像）にし、rv003usb の像を bootloaders/rv003usb へ（V003・V006 は上流そのまま、V006 は LED を PC4 にした版も。2026-12-08 ユーザー: オリジナルも置く、「WeAct 用」の名前にしない）。
      板 WEACT_V006F8U6（石は CH32V006F8U6。デバイスデータと ch32rv の DB に F8U6 が無いので、同じ石の F8U7 の行でビルドし、
      表示と USB の製品名を F8U6 にした。WCH の資料は F8U7 だけで [data] の決まりでは足せないが、2026-12-08 ユーザーの判断「CH32V006F8U6
      として売られているので 7 と表記するのはやだ」で、[data] に例外として F8U6 の追加を依頼、[ch32rv] は DB を作り直す。届いたら
      .tools の ch32-device-data と同梱の ch32rv を上げて part と --chip を F8U6 に。→ [data] 200cb9b で入り、デバイスデータを上げて
      part を F8U6 にした。--chip は ch32rv が F8U6 を知るまで系列名 CH32V006（生成器の決まり）。[ch32rv] の DB が出たら同梱を上げる）と WEACT_V003F4U6（tools/generate/boards の toml、variant に PIN_USB_DP / DM /
      DPU = PD3 / PD4 / PD5、LED PC4、PIN_BUTTON PD7）。Burn Bootloader の前段（erase.pattern）を板ごとの `bootloader.prepare` に
      して option bytes（V006: start-mode=boot・reset-pin=off、V003: start-mode=boot）を書く（arduino-cli burn-bootloader で
      ベンチの V006 に通った）。CH32RVSoftUsbDevice: `PIN_USB_DPU` を begin() の既定に、CMD B の再起動で RMVF（V006 の像が
      RSTSCKR == SFTRSTF だけで留まるため。ch32fun の funRebootToBootloader と同じ順）。例 SoftUsbSerialKeyboard（WeAct V006）。
      ベンチの V006（oep://152a3f44e820407f/v006f8u6-407f、USB は 3-3.3.3.2）で: ソフト USB の受信・列挙・monitor（echo）が V006 で
      初めて動いた、CMD B → b003 → アプリ、電源投入（ブートローダーを素通り）でアプリ。8-1 で上流そのままの V003 の像も CMD B → b003
      → 書き込みが通る（RMVF 入りのアプリでも）。
      - [x] ch32rv の `boot hid flash` が V006 のブートローダーで flash に書けない（「167 sector(s) changed, verified」と出るのに、
        プローブで読むと 11176 B のうち 8031 B が 0xFF。同じ像なら 0 sector で動いて見える）。WRITE64_FLASH が V003 の 64 B ページの
        手順で、V006 は 256 B。2026-12-08 [ch32rv] に報告。[ch32rv] が直した（chip id から DB でページの大きさを決め、ページごとに
        1 回消して 64 B ずつ書き、ページ全体を照合。V006 で 8 回ともプローブの読み比べで一致、未リリース）。リリースされたら同梱を
        上げて V006 の HID 書き込みを試す（文書には制約を書かない: ユーザー「解決されるまでリリースはしません」）。2026-12-08
        b769e39 の事前ビルドで確認: V006 の HID 4 回・プローブ、8-1 の HID 4 回、ベンチの hid・softusb・softusb-hid・runtime が通る。
        V006 で読み戻しの書き直し（1〜2 ページ）が 4 回中 3 回出たのを [ch32rv] に報告。
        → ch32rv 0.52.0 で解決（消去・STRT の後の 10 ms、EVT と同じページの書き方、XOR の鍵）。同梱を 0.52.0 にし、--chip は
        CH32V006F8U6。2026-12-08 確認: V006 のプローブ・HID 6 回（書き直し 0、読み戻し一致）・ブートローダを書き込む、8-1 の
        hid / softusb（1905 B/s）/ HID の 6 ケース / runtime が PASS。
      - [ ] WeAct V003 のボタン版（上流の bootloader/ に BTN PD7・SOFT_REBOOT、TIMEOUT_PWR 0 で 1916 / 1916 B）: 8-1 では CMD B の後
        ブートローダーに入ってすぐアプリへ戻った（-32 の列挙の失敗を挟む。8-1 は NRST 有効・D- のプルアップ固定で条件が違う）。WeAct の
        V003 板が無いので詰められず、像は置かずに上流そのままを使う。像と差分は scratchpad の ext/rv003usb/weact_v003。
      - [x] ベンチ: V006 の台でも softusb / softusb-hid の試験が走るよう、place.py に WeAct の板（台帳の board 名）を足す。
        → 2026-12-08: 記録 weact:CH32V00xFxUx-CoreBoard-V1.0（[oep] と合わせた、part CH32V006F8U6）。試験のスケッチは PD5 で D- を
        プルアップし、USB のシリアル番号をビルド ID にして試験がそれで DUT を選ぶ（8-1 と同時に流しても取り違えない）。V006 で
        runtime と softusb の 7 ケースが PASS。
      - [x] rv003usb のブートローダーも基板だけで書けるように（2026-12-08 ユーザー）: UIAPduinoBootloader を CH32RVSoftUsbDevice の
        例 SoftUsbBootloader にまとめた（石ごとの像、板ごとの既定、ほかの板は IMAGE の名指し、option bytes は確かめるだけ）。
        8-1 で softreboot ⇄ rv003usb の V003、V006 で LED PC4 ⇄ オリジナルを入れ替えて読み戻しが一致。8-1 は前からの癖どおり、
        アプリの BOOT 領域の書き込みがプローブでつなぐまで効かないことがある（1 回目は効かず、プローブのリセットの後に効いた）。
      - [x] ベンチの試験が V006 の option bytes の reset-pin を NRST に戻していた（BENCH_MENUS の resetpin=reset）。記録に
        options resetpin=gpio を足し、option bytes を reset-pin=off に戻した。
      - [x] 2026-12-08 ユーザー: WeAct の板は素直な DevBoard なので独立のボードを外す（UIAPduino はシルクの番号を振り直すので
        独立のまま）。WEACT_V006F8U6 / WEACT_V003F4U6 と variant、`bootloader.prepare` を削除。ソフト USB の既定の端子を
        ライブラリ側に（`CH32RV_SOFTUSB_DEFAULT_DP` / `DM` / `DPU` = PD3 / PD4 / PD5、rv003usb の配線。順は setPins()、板の
        PIN_USB_*、既定）。ブートローダーは例 SoftUsbBootloader をプローブで書いて入れる（既定の像は石の rv003usb のもの、
        option bytes は確かめて知らせるだけ）。板の例 08.Boards/WeActCH32V00xCoreBoard。
        START_MODE・RST_MODE の出荷時の値は boot・NRST（V006）。start-mode=user でも、アプリの頼み（BOOT_MODE + ソフトリセット）で
        BOOT 領域に入れることを V006・8-1 で確かめた（各 3 回）。start-mode はメニューにしない（ADR-0017 の規則 4 のまま）。
      - [x] 自動書き込みの受け口を SoftUsbDevice へ（2026-12-08 ユーザー）: DFU ランタイム（`CH32RV`、エンドポイントなし、
        BOS と MS OS 2.0 で WinUSB、bcdUSB 2.01）を begin() が最後に足す。DFU_DETACH で今までの再起動。V003 で flash +528 B・
        RAM +16 B。V006（Keyboard だけ、SerialSoftUSB + Keyboard を含む）・8-1 で DETACH → ブートローダー 0.4〜0.6 秒、
        ベンチの softusb 系 7 ケースと hid が通る。HID の report にベンダーの collection を足す案は、report ID を 1 つ使うと
        全部の report に要るので採らなかった。SerialSoftUSB の CMD `B` はユーザーの指示で互換を考えずに削除。
      - [x] [ch32rv] の DFU の経路（2026-12-08 依頼。ch32rv 0.53.0 で入り、同梱した。V006・8-1 で discovery・書き込み・monitor を確認）: ソフト USB の板を ch32rv-hid の口
        1 つにまとめ、boot hid flash が DFU_DETACH で入れる。入るまでリリースしない。入ったら同梱を上げ、ベンチに
        DFU_DETACH からの書き込みの case を足す。
      - [x] ベンチの case softusb-upload（2026-12-08）: probe で書いた softusb の echo へ、arduino-cli が `ch32rv-hid://<位置>` に
        書き込む。同じ位置にブートローダー（8-1 は 1209:b803、V006 は 1209:b003）が出て、書き込み後にスケッチが戻り echo が通る。
        V006・8-1 で 13 回中 12 回通り、書き込みは 3.6〜5.0 秒。echo の部品は softusb_link.py にまとめ softusb と共用。
      - [ ] softusb-upload の 1 回目（2 枚を続けて流した 8-1）で、arduino-cli が discovery の 10 秒を待っても `ch32rv-hid://3-2.4.2`
        を見つけず「port not found」（work/hardware-results/core-20261208T081743Z-06380551）。その後の 12 回は再現しない。
        また出たら discovery の出力を取って [ch32rv] へ。
        12-20: ch32rv 0.65.0 で 8-1・V006 を 3 回ずつ流し、6 回とも PASS（再現しない）。via の要る 8-1 を via なしの住所で
        指すと「USB serial …: not connected」だけで分かりにくかったので、tests/.env に同じ unit の via 付きの記録があれば
        エラーにその住所を添えるようにした（harness/place.py の recorded_via_hint）。
      - [ ] **12-20: 10-2 の V006（3-3.3.3.2）が低速の列挙に失敗し続けた**（descriptor read -32、setup address に応答しない、ハブの
        power cycle の繰り返し。3 分で約 750 行）。ホストの USB の列挙が 1 回 5 秒止まり、ほかの台の試験と ch32rv の結合試験が遅れて
        落ちた。中は試験の softusb-test の像（build c84d411ab692）。デバッグの線でリセットしても、bootloader の段から同じ失敗になる。
        止めて PD5（D- の引き上げ）を浮いた入力にして止めた。BOOT 域の bootloader は同梱の led-pc4 の像と一致（普通のリセットでは
        bootloader に留まらないので、失敗していたのはアプリ）。その像は同じ日の 04:20 に私の softusb-upload（sup1）で書いて PASS
        したもので、その後のどこかから列挙できなくなり、デバッグの線のリセットでも戻らなかった。今のコアの softusb を書き直すと
        PASS し、正常に列挙した（build 72f109b61a1a）。残り: 長く動かすと戻らない形に落ちるのかを見張る（再発したら、ch32rv の
        reset がシステムリセットか、HSI の trim・クロックの状態を読む）。
        12-20 07:38 に書き直した後、カーネルのログを約 2 時間見張って失敗は 0 回。間の softusb-upload 3 回も PASS。SoftWire と同じく
        ソフト USB のコードは 04:20 の像と同じ（04:05 より後に変更なし）で、落ちた原因はまだ分からない。また出たら上の手順で読む。
      - [ ] `ch32rv monitor --source hid --port ch32rv-hid://3-3.3.3.2` が「no HID device」で開けないことがあった（/dev/hidraw14 を
        名指しすれば開ける。SoftUsbBootloader と SoftUsbEcho の V006、同じ日の前には開けた）。再現を取って [ch32rv] へ。
        12-20: ch32rv 0.65.0・softusb-test の像（72f109b61a1a、hidraw12）で 25 回続けて開き、25 回とも開けた（再現しない）。
        また出たら、そのときの /sys/class/hidraw の対応と ch32rv の出力を取って [ch32rv] へ。
      - [x] V006 のソフト USB の受信が V003 より弱い: softusb の echo が 1179・1303 B/s で転送の失敗 20・25 回（V003 は約 1800 B/s・
        0〜4 回）。0xFF・0x7F の 64 B の SET も V006 で失敗が多め（300 回中 2〜4、V003 は 0〜2）。V00x の受信のループ（RAM・クロック・
        GPIO の読み方の違い）を、WireSkein の USB の解読で崩れる所を見て詰める。
        2026-12-09: 送信側の原因を 1 つ直した（語の切れ目のエッジが V006 で 8 サイクル遅れ、Windows では DATA の約 3 割が
        ACK されず列挙できなかった。D- の TIM2 の入力キャプチャで見つけた。修正後 Windows で列挙 10/10・echo 一致）。上の
        echo の速さと失敗の数を測り直して、受信の弱さが残るかを見る。
        2026-12-09 に受信を作り直した。原因は 2 つ。(1) 標本の受信は SYNC から 32 サイクルごとに D- を読むが、使える幅が約
        8 サイクル（V003 は SY0=58、V006 は 62 が最良）しかなかった。J↔K で上がる線が先に動き（SE1 が 9〜18 サイクル）、
        V006 では D- の時刻が D+ に対してずれる。(2) タスクが OUT の待ち行列の頭を 2 回読み、その間に割り込みが入れた SET の
        最後のチャンクを「古い要求のもの」として捨てていた（frame の約 17 % が失われ、送り直し）。直し: 線の変化ごとに SysTick
        で時刻を取り、前の変化からの時間をセルに丸めてビットにする（落ちる側の線で時刻を取る。語の切れ目の後の最初の監視で
        もう落ちていた辺は前の辺 + 32 とし、遅れが 0 の続きで積もらないようにした）。待ち行列の頭は 1 回だけ読み、捨てるのは
        今の要求より古い番号のときだけ。20 000 B の echo（host3.py、SET/GET 2858 組）: 古い受信器＋待ち行列の直しは EPIPE
        14〜55 回、エッジの受信は V003（8-1）・V006 とも 0 回・取りこぼし 0、1.46〜2.0 KB/s。余裕（試しに nop を足す）: 1 辺
        ごとの道で 4 サイクルまで誤り 0（8 で V003 に EPIPE）。highcode は V003 で 584 → 816 B（RAM・flash +232 B）。ベンチの
        softusb 系 8 試験が両方の板で通った。
        10-2 の口の電源を切っても、Pico の線からの回り込みで V006 が POR にならないことがある（アプリが止まった状態で残った）。
    - 作らないと決めた: 報告 ID でまとめる共有の HID インターフェース（CH32RVUsbDevice の既定の形）は、報告 ID の 1 バイトで
      キーボードが 9 バイトになり低速の 1 パケットに入らない。NKRO は 29 バイト。`HidVendor` は SerialSoftUSB が同じ役。
  - **SerialSoftUSB（実験的）としてコアに入れた（2026-12-01、c1d14e73）**: UIAPduino 用、64 バイトの Feature 報告のフレーム
    （SerialDMSeq と同じ S / A / D / SYN、byte2 = 受けの空き、中身 59、CRC-16）。echo 20000 バイトが一致、約 940 B/s。2026-12-02 の
    汎用化（2026-12-02）: V003・V002・V004・V005・V006・V007・M007 の 48 MHz、同じポートの 0〜7 の 2 本（setPins）。コアの EXTI の
    処理を weak に、配りを公開に（同じベクタの attachInterrupt と併用可）。EOP もセルと同じサイクルに書く（前は偶然合っていた）。
    V006 と普通の V003 で送る側を OEP で取り込み、WireSkein で全部正しく解読、揺れは 9〜25 ns / 11〜17 ns。残り: V006 などの
    受信（ホストが要る。今の台には無い）、GET の初めの NAK（1 取引が rv003usb の約 2 倍）。待ち行列 64 B で片方向
    8.5〜9.0 KB/s（32 B では 5.1〜5.3）。GET の SETUP を生のビットで見分ける速い道は、GET の中央値が 0.1〜0.2 ms 縮むだけで
    全体の速さは差が出ず（交互に 3 回ずつ）、入れなかった。約束事の案を試作して測った（[ch32rv] と相談、3 回ずつ）: 長さと room を後ろへ移して最初の 8 バイトを前もって組む形は、
    組んだものが GET の 231 回中 227 回で使えたのに 6.8〜7.6 KB/s で速くならず、フレーム 128 B（待ち行列 128 B）も 7.2〜9.3 KB/s で
    差なし。速さを決めるのは 1 取引の時間（約 0.25 ms、rv003usb 約 0.14 ms）で、DATA を受ける約 100 µs は CPU が標本取りで
    埋まり作業（詰め物の除去・CRC 約 50 µs）を挟めないのが差の元。約束事は今のまま。縮めるなら受けながら詰め物と CRC を
    計算する受信（1 ビット 32 サイクルの中、SysTick の待ちと両立するか要試作）。
    rv003usb の再起動の報告（2026-12-02 に読んだ）: 報告 ID 0xFD の SET_REPORT（wValue 0x03FD）で中身 fd 12 34 aa bb cc dd、次の IN で
    BOOT 領域へ再起動。ch32fun の minichlink（b003fun）がアプリをブートローダーへ入れるのに使う。合わせると ch32fun の道具から RESET
    なしで入れられるが、HID は 1 つの報告に ID を付けると全部に要り、64 バイトのフレームの頭に ID のバイトが付く（約束事の変更、
    ch32rv の受け側と udev のルールに関わる）。また rv003usb の再起動はこちらのブートローダーが留まる印（0x20000780）を置かない。
    → 2026-12-08: どちらでもなく DFU ランタイム（DFU_DETACH）にまとめ、CMD 'B' は削除した。
    2026-12-02 夜: 送りながら NRZI と詰め物を作る送信にした（受け皿は SYNC から CRC までの 12 バイト、1 セル 7 命令、6 つ目の 1 の後は
    ビットの列に 0 を差し込む）。CRC はバイトの表、__mulsi3 をなくし、割り込みの出口で保留を消した（パケットごとの約 460 サイクルの
    空の割り込み）。echo は片方向 13.7〜15.7 KB/s・失敗 0、ベンチの softusb は合格。同じ 64 バイトの報告の rv003usb は 18.7〜20.7 KB/s
    （SET は同じ 1.5〜1.6 ms、GET は 1.3〜1.4 ms 対 1.7 ms）。残る差は GET の最初の IN の NAK 1 回: IN は SETUP の約 20 µs 後に来て、
    room の入った最初の 8 バイトが間に合わない。先に組む試作（割り込みが SETUP で差し替える）は room が古くなり、host が 4〜6 バイト
    ずつしか送れず 9.3〜9.7 KB/s で入れなかった。縮めるなら約束事で長さと room をフレームの後ろへ（[ch32rv] に提案する案。今の
    実装なら最初のチャンクを空いている間に組める）。
    → 2026-12-02: [ch32rv] に相談、賛成で「byte0 フラグ・1〜59 中身・60 len・61 room・62〜63 CRC、両向き同じ」の並びで試作
    （scratchpad の sux/SuP、host_back.py）。最初のチャンクを空いている間に組み、割り込みが SETUP で差し替える: 最初の IN の NAK は
    ほぼ消えたが GET は 1.7 ms のまま、12.5〜13.4 KB/s（今の並びは 13.7〜15.7）。2 チャンク組むと NAK が後ろへ移り 8.9〜9.7 KB/s、
    CRC の合わないフレームも出た。この NAK は速さを決めていない。取り決めどおり今の並びのまま（[ch32rv] に知らせた）。
    → 割り込みの中でパケットの時刻を取った（sux/instr3.py・trace3.sh）: NAK 1 回は約 216 µs、IN 約 130 µs、OUT 約 135 µs（線の
    時間でほぼ埋まる）。GET の SETUP は SET の状態ステージの約 190 µs 後で、その間のスケッチの読み書きの量と 64 バイトの置き場が
    1 往復の量を決める（最初の NAK を消すと room が小さく出る）。片方向: host → デバイス 16.4 KB/s、デバイス → host 13.7〜13.9
    （1 フレーム約 50 バイト）。最初のチャンクを組む道を縮める試し（フレームの CRC と SETUP の CRC を後回し）は効かず戻した。
    置き場: 送りを 128 にするとデバイス → host は 1 フレーム約 54〜58 バイト、14.5〜16.8 KB/s（64 では 13.7〜13.9）。V003 は
    Stack Size 448 B で入る（両方 128 の echo は入らない）。V00x の 4 KB 以上の石で既定を 128 にするかは、host をつないだ台で echo を
    測ってから。
    → 2026-12-02 夜: スケッチの側の手間: 1 バイトずつの echo は 1 バイト約 3.6 µs（write() 約 35 命令・read() 約 12 命令、flash）で、
    59 バイトに約 210 µs と SET→GET の約 190 µs を越える。read(buffer, size) と write(buffer, size) のまとめ（約 112 µs）と、
    host の有無を SysTick で見る形を入れた。最初のチャンクを空いている間に組み（CRC 8 個も先に計算）、割り込みが SETUP で
    差し替える形をもう一度試した（読み切った後だけ出す）: 差し替えは効くが後ろのチャンクで NAK が出て、出す・出さないの A/B
    （まとめての echo、5 回ずつ）は 14.8〜15.9 対 15.3〜16.9 KB/s で差が無く、RAM を 48 B 使うので入れなかった。
    GET の中の NAK は、IN の間隔約 130 µs のうち作業に使えるのが約 1200 サイクルで、1 チャンクの組み立て（約 900）と割り込みの
    出入りが収まらないことによる。残る手: 組み立てを軽くする（RAM に置く余地は無い）、送りの間の割り込みの時間を減らす。
    → 割り込みの中で GET のパケットの時刻を取ると、予備が使われた GET はデバイスの側で約 1.24 ms（使われないと約 1.47 ms、最初の
    IN の NAK が約 216 µs）。予備は SETUP の直前に組み直していると無効なので、2 チャンク目まで組んだら出し（残りの CRC は後で）、
    使われる割合は 35% → 76%。それでもデバイス → host の流し（まとめて書く）で GET の中央値は 1.73〜1.75 対 1.79〜1.86 ms、
    14.1〜14.8 対 13.3〜14.4 KB/s とばらつきの中で、RAM 48 B（V003 で残り 12 B）に見合わず入れていない（試作は sux/SuS）。
    host から見た GET はデバイスの側より約 0.4〜0.5 ms 長い（pyusb と EHCI の TT の分。rv003usb も同じ道具で測っている）。ACK から
    次の IN まで 130〜230 µs 空く所があり、こちらの NAK の記録が無い所もある: IN を取り逃がしている疑い（割り込みを止める区間）。
    write(buffer, size) の写しを割り込みを止めずにした（59 バイトで約 12 µs 止めていて SYNC より長い）。次: 取り逃がしの有無を
    数える（SYNC を見つけられずに抜けた回数・ACK の後の次のトークンまでの時間の分布）、割り込みを止める区間を洗い出す。
    → 取り逃がしは無かった（壊れた PID 0、SYNC の無い入り 0）。長い空きは NAK の後の host の送り直し（65〜228 µs と幅がある）。
    NAK は SETUP の直後の 2 チャンクに集中（GET 1 回あたり 0.8 と 0.47、ほかは 0.1 前後）。中身だけのチャンクを 1 回の走査で
    2 つの CRC にした（NAK の数は変わらず）。速さの比べ直しは PC の負荷（load 17）が下がってから。
    → 2026-12-02 夕方（ユーザー: できることは全部試す、速さと大きさは分けて分析する）。
    **速さ**（lat2 の計測、8000 バイトの echo）: 割り込みは IN 1 回に約 110 µs、作業は IN 1 回あたり約 1000 サイクル。
    - 採った: CRC を 32 ビットで持つ（中身のチャンク 706 → 625）、最初のチャンクは CRC 1 回（GET の最初のチャンク 1504 → 1151）、
      GET の SETUP をビットで見分けて解かない（→ 921、NAK 約 2.3 → 1 回 / GET）。A/B（9 回ずつ）で中央値 14.6 → 15.9 KB/s。
    - 試して採らない: 中身のチャンクを RAM で組む（RAM +176 B、V003 に入らない）、GET の最初のチャンクを先に組む短い道（最初の
      NAK は 0.49 → 0.06 回になるが、チャンク 1・2 の NAK が増えて合計 138 → 193）。
    - 残る手: ① 割り込みの中で送りながら CRC を作る（rv003usb の形。作業のチャンクは 8 バイトの写しだけになる。セルの予算 32
      サイクルのうち今の仕事は約 15〜18、ビットの CRC は 6 命令。詰め物の 0 を CRC から外す、最後に CRC を続けて送る）。
      ② フレームの CRC を書いた時（write()）に先に積む（中身だけの分。見出しの分は CRC の線形性で足す）。③ SW の出入りの手間
      （irq_save・受け皿の判定）を減らす。④ rv003usb の 1 取引の時刻を同じ道具で取り、こちらのチャンクの間の 183 µs の空き
      （host の側か）と比べる。
    **大きさ**（softusb の試験の ELF）: flash は SW_Handler 988・crc_tab 512・frame_chunk 512・pack_frame 約 600・fill_slots 288 B、
    RAM は .highcode 904・.bss 508（状態 200・IN の受け皿 60・待ち行列 64×2）・スタック 512 B、余り約 100 B。
    - 減らした: attachInterrupt() の表をポインタ越しにして、SerialSoftUSB からは表がリンクされない（RAM −64 B、flash −136 B）。
    - 候補: crc_tab を 4 ビットの表（32 B）に（flash −480 B、1 バイトに表 2 回で遅くなる: 速さの ① と組み合わせると表が要らない）、
      frame_chunk の速い道と一般の道の重複。
    - ユーザー（2026-12-02）: 速さががっつり落ちても RAM が減る方が嬉しい。ただし先に速さ重視で限界を確かめてから。→ 順番:
      ① 速さの限界（割り込みの中で送りながら CRC、受けの処理の短縮など）→ ② 速さと RAM の曲線を作って RAM 優先の既定を選ぶ。
      曲線の最初の点（受け皿の数を -D の CH32RV_SOFTUSB_OUT_SLOTS / CH32RV_SOFTUSB_IN_SLOTS で変えられるようにした。既定は 4・3）:
      OUT 2・IN 3（RAM −40 B）14.5 KB/s、SET で輪のあふれの NAK 237 回 / 145 往復。OUT 4・IN 2（−20 B）13.9 KB/s、IN の NAK が
      全チャンクで増える。OUT 2・IN 2（−60 B）10.9 KB/s。作業（受け 1 チャンク約 430・組み立て約 550 サイクル）が速くなれば、
      少ない受け皿で落ちにくくなる。
    - 速さの限界（2026-12-02 夕方）: 中身のチャンクの組み立てをほぼタダにした版（スケッチが 0 を書き、チャンクは先に作った 0 の
      パケットを写し、フレームの CRC は線形性の表 2 回で進める。scratchpad の sux/SerialSoftUSB.cpp.lim・abdown.sh）と今の版を、
      デバイス → host の一方向で 3 回 × 3 巡: 今 中央値 16.6 KB/s、限界の版 17.1（書き込み直後の回を除くと約 17.5）。組み立ては
      もう速さを決めていない（あっても 3〜5 %）。割り込みの中で CRC を作る作り直しは、RAM のコードが増えるのに見合わないので
      しない。片方向の限界は 17〜18 KB/s で、rv003usb（中身 63 → 59 に直すと 17.5〜19.4）とほぼ同じ。→ 次は RAM を減らす段。
    - RAM の段 ①（2026-12-02）: 割り込みの出口・送信の始めと終わりを flash へ。RAM のコード 904 → 640 B、echo 16.0 → 14.9 KB/s、
      V006 の送信の揺れ 17〜27 ns（基準の SysTick を flash で読むと 170 ns に崩れたので、その 4 命令だけ RAM）、softusb 合格。
      RAM の段 ②: 曲線（15 回ずつ、同じ回の中で比べる）: 今 15.5 KB/s、GET の控えなし −24 B で 14.8、OUT の輪 2 だけ −48 B で 13.6、
      控えなし＋OUT 2＋IN 2 −92 B で 15.1、待ち行列 32/32 −64 B で 8.1。控えなし＋OUT 2＋IN 2 を既定にした（softusb・hid 合格）。
      V003 の RAM 使用 1988 → 1592 B（スタック 512 込み）。速さ優先の -D は README に。
      次の候補: 状態の構造体（200 B: 受けの生のビット・SETUP の控え・端子の値）、待ち行列の大きさ（速さが半分になる）、スタック。
      RAM の段 ③（ユーザー: 速さを犠牲にして減らせる限界を探る。バランスは後で決める）: OUT の輪を進み続ける番号の差で数える
      ように（数 1 でも 1 つ貯められる。前の OUT 2 は今の OUT 1 と同じ）。曲線（6 回ずつ）: OUT 2・IN 2 15.3 KB/s、OUT 1 −20 B
      14.6、OUT 1・IN 1 −40 B 14.0、＋待ち行列 32 −104 B 7.3、＋16 −136 B 3.6。速さに関わらない分: ハンドシェイク 3 つを flash の
      定数に（−24 B）、デバイスの記述子を flash に置き VID・PID だけ持つ（−16 B）、IN の受け皿の番地の表をやめ（−12 B）、
      D- の EXTI の線は m_dm と同じ（−4 B）、J^K・SE0・CFGLR のクリアと出力は送信の始めで作る（−16 B）。グローバル変数
      448 → 376 B。V006 の送信の揺れ 15〜25 ns・WireSkein で全部 ok、UIAPduino の softusb・hid 合格。
      限界を探った残り（2026-12-02 夜）: スタックはライブラリの分で 276 B（1 バイトずつの echo、空きを塗って読む。SW_Handler
      48・受け皿を埋める 36・組み立て 32 B など。HPE の退避は RAM を使わない）。Stack Size に 256・384 B を足した（239ee7b1）。
      最も深いのは、SW_Handler の fill_slots → pack_frame の途中に EXTI が割り込み、su_decide → su_tx へ入ったとき（su_decide の
      入口で sp と mepc を記録して確かめた、2026-12-02）。浅くする案を 2 つ試して戻した: 受けの処理を SW_Handler から別の関数に
      分ける（静的には 144 → 96 B だが実測 276 → 280 B。元の 48 B のフレームは fill_slots を呼ぶ前に解放されていた）、pack_frame を
      fill_slots に取り込む（288 B）。RV32E で退避できるのは ra・s0・s1 だけで、各段 12 B＋局所変数なので、今の作りではほぼ下限。ACK を待つ所を flash に（-DCH32RV_SOFTUSB_INWAIT_FLASH=1、
      RAM のコード −48 B、echo 約 8 % 減: ACK に気づくのが遅れて送り直しが出る）、既定は RAM のまま。EOP をセルのループで作る
      案は試して戻した（SE0 の最初のセルを専用にしないと最後のデータのビットが 8 サイクル延び、V006 で 170 ns。専用にすると
      −32 B しか減らず揺れ 53〜55 ns）。
      **限界の表**（V003、スタック 512 B は別、グローバル変数＝.data＋.bss、コード＝RAM に置くコード）:
      | 設定 | グローバル | コード | echo |
      | 今の既定（OUT 2・IN 2） | 376 | 632 | 約 15 KB/s |
      | OUT 1 | 356 | 632 | 約 14.5 |
      | OUT 1・IN 1 | 336 | 632 | 約 14 |
      | ＋ACK 待ちを flash | 336 | 584 | 約 13 |
      | ＋待ち行列 32/32 | 272 | 584 | 約 7 |
      | ＋待ち行列 16/16 | 240 | 584 | 約 3.5 |
      その下は、受信・送信のセル（約 450 B）と状態（約 100 B）が残り、速さではなく作りを変えないと減らない。
    - スタックを測った（echo 20000 バイト × 2、空きを塗って読む）: 最大 316 B / 512 B。384 B にすれば RAM の関数（176 B）が
      入るが、UIAPduino の全スケッチの既定を減らすことになり、CMD `B` や列挙の道の深さは測っていないので入れていない。
    状態（2026-12-02 の作り直し）: 3826 B/s・転送の失敗 0（softusb の試験）。送り直しの原因は送るセルの揺れ（SysTick の待ちの
    0〜4 サイクル。+2 で列挙不能）で、行き過ぎの分の NOP で毎回同じサイクルに書いて直した。ほかに、トグルを作業の処理順で
    追っていたずれ（正しい DATA を捨てていた）、build の割り算（RV32EC は除算なし、15000→2300 サイクル）、判定を flash へ
    （RAM のコード 1408→670 B）、IN 3・OUT 4 の受け皿。同じ口の rv003usb（26 KB/s、1 取引約 0.13 ms）に対し 1 取引約 0.27 ms:
    残りは GET の初めの NAK。スタックの最深 336 B（320 以下であふれる）。8-1 の data0 の化けは読みの化けで、オプションバイトは
    正常に戻した。以前の記録: 速さは 1105〜1288 B/s（2a698d3e）。USB の ID は試作の 1209:0001 のまま（ユーザー 12-02）。
    ブートローダーへの移し方は CMD 'B' と自前のブートローダー（下）。[ch32rv] が実装して 8-1 で確かめた（2026-12-02、ch32rv
    の未リリース）: boot hid flash は b803 が無ければ SerialSoftUSB に CMD 'B' を送り、RESET なしで 10 回とも書けた（2.3〜3.2 秒。
    1209:0001 の hidraw は root しか開けないので、HID の interface を外して制御転送で送る）。flash の --reset run の前に RMVF を書き、
    PINRSTF が立っていても BL に留まらずアプリへ戻る（3 回とも）。
    IDE で書き込みからシリアルモニターまで自動でつなぐ形（2026-12-02、ユーザーの依頼、[ch32rv] が実装中）: discovery は HID シリアルの
    アプリもブートローダー（b803 / b003）と同じ `ch32rv-hid://<topology>` で出し（label「HID serial」/「HID bootloader」、
    properties.mode = app|bootloader）、書き込みはアプリに CMD 'B' → 同じ位置の b803 を待って書く、monitor はその位置の
    HID シリアルを開き、ブートローダーの間や消えた間は待ち直す。Windows / macOS は同じ VID:PID が 1 台ずつのときだけ位置を対応させる。
    ch32rv 0.47.0 で入り、同梱を上げて platform.txt の注釈を直した（2026-12-02）。UIAPduino で arduino-cli により確かめた: board list に
    「HID serial 3-2.4.2」、upload 5 回、monitor の echo、開いたままの monitor で upload（書き込みの後も echo）、最初の CMD 'B' を
    捨てる改造版からの upload 3 回（送り直しが効く）、ベンチの softusb・hid 合格。残り: Arduino IDE の画面、Windows、macOS。ブートローダーが CMD 'B' で留まるかをアプリが答える命令（HID シリアルの約束事に足す。UIAPduino なら BOOT 領域を
    softreboot の像と比べて分かる）を足すか決める（今は ch32rv が「ブートローダーの無い板はプローブで」と案内する）。
    8-1 のプローブ経由の書き込みが失敗する原因（2026-12-02、ユーザーの「深追いして」で調べた。usbmon でハブ 3-2.4 への要求と
    口の状態を記録）: `ch32rv flash` の最初の reset(HaltAtReset) で D- が一瞬落ち、ハブが port2 の切断→再接続を報告し、カーネルの
    hub ドライバーが列挙を試み（PORT_RESET を約 1 秒で 6 回）、止まったチップが答えないので口の電源を約 0.2 秒切る → USB の口が
    電源の 8-1 は POR。電源断のあった 5 回は全部失敗（RSTSCKR に POR）、無かった 2 回は成功。口の claim と ENABLE を落とすこと
    （tests/harness/uiapduino_upload.py）も usbhid を外すことも効かない。リセットせずに止めると（`dbg halt` 6 秒）ハブに何も
    起きない。ch32rv 0.48.0 の `flash --before halt` で直り、uiapduino_upload.py をそれ 1 本にした（ゼロの像と口の claim は
    やめた。softusb の書き込みが 2 回とも 1 回目で通る）。
    8-1 の flash の 0x08000146 の bit 3 が消去しても 1 に戻らない（2026-12-02 11 時に見つけた。消去 7 回とも 0xF7、ほかの
    0x0000〜0x3840 は全部 0xFF に戻る）。10 時 10 分には hid の像（その位置が 0x29）が書けていたので、その後に壊れた。その位置の
    bit 3 が 1 の像（hid の試験など）は検証で必ず落ちる。原因は書き込みの回数（開発で何千回も書いた先頭のページ）か、今日の
    書き込み中の POR か、分けられていない。板の取り替えはユーザーと決める。
    V1772 の板（CH32V003F4P6、D+ PD5 / D- PD6 に直結で D- のプルアップ抵抗なし、VDD は VBUS からダイオードだけ）へのソフト USB の
    備えは、やめた（2026-12-02、ユーザー）。V1772 は普通の V003 の板として扱い、ソフト USB は UIAPduino で使う。
    Windows で HID シリアルがほとんど「居ない」になった件（2026-12-03、ユーザーの PC、USBPcap と診断用スケッチ）: 壊れた SETUP にも
    DATA0 で ACK し、後の段を NAK し続けて Windows が 5 秒待っていた。壊れた SETUP は STALL で返すように直した。残り: ユーザーの PC では
    受信の誤りがベンチよりずっと多い（183 秒で壊れた PID 248、SETUP の CRC 誤り 3931 回中 35 回。ベンチは 8 秒で PID 3、SETUP 0）。
    trim は 13〜16 で正常、ハブ経由でも直結でも同じ。受信のセルの取り方（SYNC からの合わせ、host の送信の揺れへの余裕）を、相手の
    host を変えて調べる。2026-12-09 の V006 の送信の直し（語の切れ目のエッジの遅れ）で、V003 の分岐の数も変わった。同じ日に受信もエッジの受信に替えた（ベンチの壊れた SETUP 0）。ユーザーの Windows で V003 を測り直す。修正の版はユーザーの Windows で確かめた（2026-12-03）: 68 秒で SETUP 12674 回（毎秒約 186 回、前は約 21 回）、
    SETUP の CRC 誤り 210 回（約 1.7 %）は STALL で返して止まらず、「非常に安定」。CRC 誤りの率の高さは残る。
    UIAPduino の V006 の板が出たら（2026-12-03、ユーザー: LED は PC3 に変わった）: ボードの定義（LED_BUILTIN、USB の端子）を足す。
    例は LED_BUILTIN と variant の USB の端子で書いてあるので、そのまま使える。例の生成（sync_example_profiles.py）は `board:` を
    1 つしか持てないので、UIAPduino の例を V003 と V006 の両方でビルドする宣言を足す。UIAPduinoBootloader は V003 の板専用で
    ほかの板ではビルドを止めている: V006 の BOOT 領域の大きさとブートローダーの像を用意して、石で選ぶ形にする。SerialSoftUSB の
    CMD 'B'（0x20000780 の印と BOOT_MODE への再起動）が V006 でも同じ形で効くかを確かめる。
    残り: ch32rv の monitor の受け側、それが入った ch32rv を同梱した後に
    uiapduino_upload.py の RMVF を外せるか、送り直しの原因（ハブを通らない口で確かめる: 配線の変更）、ほかの V00x や端子（板が無く、
    ビットバングの時間は端子と石ごとに作り直し。対象はユーザーと決める）。
  - 試作の経緯（2026-12-01）: UIAPduino で列挙・hid-generic の結合が初回で通り（リセット 3 回とも）、EP1 IN と
    SET_REPORT の echo が 1000 往復で 990〜1000 成功（約 950 B/s、受信の CRC 誤り 0）。送受信の時刻は SysTick の絶対時刻
    （命令を数える 32 サイクルは配置で 30.18 にずれた）、返信は EOP から 118 サイクル、DATA を返したら割り込みの中で
    ACK を待つ、HSI はキープアライブで補正。RAM のコード約 1.2 KB（フラッシュに置くと間に合わない）。残り: PC が OUT の
    DATA を約 30% 送り直す（トグルで捨てている。理由は未解明）、Pipe / EIO（ビルドで 0.2〜5% と揺れる）。デバイスは STALL を
    一度も返していない（数えた）ので、Pipe はハブの TT が作っているとみる。ハブを通らない口か、線を見られる台が要る。
    制御転送の Feature 報告（64 バイト）にすると片方向約 4.2 KB/s（8 バイトの報告の約 4 倍）。ただし 200 往復で約 7% が失敗:
    GET の Pipe 約 4.5%、受けた 64 バイトが 16 バイト（OUT の 2 かたまり）前にずれる約 2%（SETUP の処理が OUT の最初の
    2 かたまりより後に走った形）。数え上げ（300 往復）: 受け皿ふさがりで捨てた SETUP 219、OUT の重複 772、集めかけの途中の SETUP 68。
    「SETUP の ACK は落ちない」は誤りで、重複した SETUP が捨てられて見えていなかった。PC は SETUP も OUT も約 30% 送り直しており、
    元はこちらの DATA への ACK が PC に届かないことにまとまる（ハブの TT を通らない口で確かめたい: 配線の変更になる）。
    報告に番号・長さ・CRC-16 を入れ、デバイスは CRC の合わないフレームに印を付け、host は読み戻して確かめて送り直す形で試した
    （2026-12-01、scratchpad の softusb/featrel.py と -DFEATURE_CRC）: 1000 フレームすべて届き、失われたもの 0、1 フレームあたり
    1.18〜1.29 回の送信、中身は片方向約 3.5〜3.7 KB/s。
    [ch32rv] の案（SerialDMSeq と同じ S / A / D / SYN、GET は ack まで同じフレーム、SET だけが進める、空フレーム、100 ms で居ない）で
    試作した（softusb2.cpp の SERIAL_FRAMES、host は softusb/serframes.py）: echo 20000 バイト × 4 回とも一致、D 0、片方向約 880 B/s
    （V003 の RAM で輪が 32 バイトずつ、host のフレームは 28 バイトまで。1 回のやり取りは約 14 ms）。host は最初に GET して番号を
    合わせる。残り: デバイスが受けの大きさを知らせる方法、一意な usage、ch32rv の monitor の受け側（[ch32rv] が試作する）。
  - **自動書き込みは出荷時のブートローダーのままではできない**（2026-12-01 に確かめた）。UIAPduino のブートローダー
    （BOOT 域 1920 B を読んで逆アセンブル）は、起動後に RSTSCKR の PINRSTF（bit 26）だけを見て、立っていなければすぐ
    アプリへ移る。アプリから BOOT_MODE を立ててソフトリセットしても（印を消しても消さなくても）、PD7（NRST）を GPIO で
    Low にしても、IWDG・WWDG のリセットでも留まらない。ブートローダーは低い番地の別名で走る作りで（auipc で RAM を指し、
    ベクタは番地 0）、アプリから途中へ飛び込むこともできない。
  - **自前のブートローダーで自動書き込みが通った（2026-12-02、試作）**: rv003usb の bootloader に、PINRSTF（出荷時と同じ）か
    「0x20000780 に 0xB007B007」で留まる判定を足した（起動時に消す RAM を 0x780 より下に、PID b803、HID の記述子と文字列は出荷時に
    合わせ、文字列の 1 と 3 を外して host が話した後は留まる分の 28 B を作った。GCC 14 で 1904 / 1916 B）。SerialSoftUSB の CMD 'B'
    （a551fb9a）で 0.3〜0.6 秒で b803 が出て、`ch32rv boot hid flash` が 27 回とも通った。RESET の端子の入り方（hid の試験）と、
    素のリセットでアプリへ行くことも確かめた。BOOT 域へはアプリのスケッチ（BlInstall）で書いた。[ch32rv] が `ch32rv flash bl.elf`
    で BOOT 域に書けるようにした（4a3cb5f）。ソースと像の控えは work/uiapduino/（出荷時の像 sha256 968da913…）。
    像・パッチ・MIT の表示は bootloaders/uiapduino。IDE の「ブートローダを書き込む」（書き込み装置 WCH-Link）は ch32rv で BOOT 領域に
    書く recipe にした（同梱の 0.46.0 で、OEP のプローブ経由で書けて読み戻しも一致。WCH-LinkE は後の ch32rv が要る）。
    残り: ch32rv の boot hid flash で
    SerialSoftUSB に CMD 'B' を送ってから b803 を待つ（[ch32rv] がユーザーに確認中）。in-app の書き込み（アプリの中に書き込みの
    仕組み）は測って見送った（2026-12-02、SoftUsbEcho）: RAM は .highcode 1136・.data 24・.bss 372・スタック 512 で 2044 / 2048 B、
    flash 側の USB のコード（SW_Handler 1150 B ほか）は約 2.4 KB。消し書きの間は flash から読めないので、ベクタ表（flash）と
    SW_Handler も RAM に要り、入らない。書き換えの間も自分のコードを残すには、flash の終わりに USB と書き込みのコードを固定して
    スケッチが触れない領域にする形（＝ユーザー領域のブートローダー）になり、BOOT 領域の自前の BL より劣る。
  - [ ] **UIAPduino のブートローダーを出荷時の版・UIAP の変更版・自前（softreboot）のどれにも入れ替えられるように（2026-12-02
    ユーザー）。** 書き込み装置（IDE の「ブートローダを書き込む」）と、装置なしで板だけで（アプリが BOOT 域を書く）の両方。
    - 出荷時: V1.41（2025-08-24）、https://www.uiap.jp/doc/bootloader-commit-7ae2940676df0e1dcdad906ea7b1c9fff6c0b971.bin 、
      ソースは YuukiUmeta-UIAP/rv003usb の 7ae2940 の bootloader（submodule も）。取ってきた像（1920 B、MD5 d1ca5bc3…、
      sha256 968da913…）は台から読んだ控え（work/uiapduino）と 1 バイトも違わない。
    - UIAP の変更版（V1.41 もと）: https://www.uiap.jp/doc/bootloader-md5sum-2a028642169a94897eb96066520e1411.bin（MD5 一致、
      sha256 fb4bdfb6…）。1920 B のうち 1563 B が違う（作り直し）。記述子は同じ（1209:b803、bcdDevice 1.41）。何を変えたかは
      公開の記述が見つからない（フォークの 7ae2940 の後はキーボード向けの変更だけ）。7ae2940 を作って出荷時の像と一致させてから、
      変更版と合う設定を探して違いを確かめる。
    - 板だけで書き換えるアプリの例: monte-monte/ch32_user_bootloader_flasher（MIT、2026-12-02 に読んだ）。ブートローダー経由で
      アプリとして書き、BOOT_MODEKEYR で BOOT 域の鍵を外して 64 B のページで書く（前の BlInstall と同じやり方）。書く前に今の像を
      ユーザー域の 0x08003800 に控え、同じなら書かない・控えから戻せる。端末は DMDATA（minichlink の USB 端末か WebLink）で、
      DMDATA を使えるようにするため自分の SWIO（PD1）を自分でビットバングしてデバッグモジュールの設定を書く。
    → 2026-12-02: 3 つの像を bootloaders/uiapduino に置き（出どころ・ハッシュ・MIT）、板だけで入れ替える例
      UIAPduinoBootloader（`#define IMAGE` で選ぶ、置き換えるものをフラッシュの最後の CH32RV_FLASH_STORE に控えて照合、
      IMAGE_BACKUP で戻す、結果は LED と SerialSoftUSB）を足した（ビルドのみ、9532 B）。書き込み装置ではこのコアのものを
      「ブートローダを書き込む」で、ほかは `ch32rv flash <像>` で。ボードのメニューで像を選ぶ形は試したがやめた（ユーザー:
      FQBN に入ってスケッチのビルドの設定まで変わる。入れ替えは一度きりの操作でボードの設定ではない）。
      UIAP の変更版は、出荷時と逆アセンブルで比べると起動時の PINRSTF の判定が無いだけ（どのリセットでも待つ）。
      ベンチの UIAPduino で流した（2026-12-02、[ch32rv] に断って）: softreboot → image_factory で BOOT が出荷時と一致、控えは
      softreboot と一致（印と CRC。前のスケッチの残りを控えと取り違えないように足した）、IMAGE_BACKUP で softreboot に戻り 2 回読んで
      一致。この口では書き込みが 1 回失敗し、やり直しで通った（[ch32rv] の言う電源の件）。
      変更版の動きを実機で確かめた（2026-12-02、ユーザーの指示で段 8 の 4 つの口を uhubctl でまとめて切り入れ。pyusb の
      PORT_POWER はこのハブで効かず、口 2 だけ切ってもプローブから回り込んで石が落ちなかった）: 電源投入のあと、変更版は b803 の
      まま 45 秒たってもアプリへ移らない（host が列挙している間は留まる）。出荷時と softreboot は約 2 秒でアプリ。プローブの
      リセット（--reset run）でも変更版は b803 に留まった。BOOT 域は softreboot に戻した（2 回読んで一致）。

## デバッグの経路を待たない作りに（2026-12-01 ユーザーが決定）

- 決めたこと: DMSeq・DMDATA・SDI は待たない（送りの置き場＋呼び出しのたびと SysTick 1 ms ごとの見回り）。host がいない間は捨てる。
  いる間に置き場があふれたら、空くまで待つ（UART と同じ。案 B）。RTT は外した（済）。SerialUSB の待ちは 250 ms（済）。DMDATA は
  コアに残し、ch32rv の Auto にも入れる（読むだけで形式を見分ける）。
- [ ] 残り（本流と README・debug-output・CHANGELOG は済）: [oep] に DMSeq の仕様の文面
  （D、host の要件: 閉じたらすぐ答えをやめる・答えの間隔を判定の 100 ms より十分短く）を頼む、ch32rv の版はリリース前に確かめる。

## 未実装の機能（2026-11-14 ユーザー。順番は「進める順番」の節）

機能は基本すべて作る。作らないのは特殊なもの（今は BLE だけ）で、ユーザーが決める。実装が無い・実機が無いを理由に外さない。
一覧と優先の案・試験の種類は [未実装の機能](docs/reference/unimplemented.ja.md)（184 行: 優先 1 が 47、2 が 126、範囲の判断が
10、除外 1）。確かめる機材が無いものも先に実装し、試験と配線の案を用意して「配線待ち」にする。

- [x] 優先の案をユーザーと決める。12-18 ユーザー: 今できるものは全部、順に作る。範囲の判断が要るもの（RTOS の port など）は 12-18 に「今は足さない」と決まった（上の節）。
  RTOS（12-18 に状況を調べた）: 入れない方針のまま（ユーザーも同意）。Zephyr は V003 を含む小さい石にも対応しており、小さい石が外れるわけでは
  ない（llext を使う ArduinoCore-zephyr の形だけが入らない）。Zephyr の上で作り直さない理由は、作り直しの費用と、今の機能が同じ大きさで収まるか
  分からないこと。

## テスト計画

計画は [テスト計画](tests/TEST_PLAN.ja.md)、常設ベンチの案は [常設ベンチの構成](tests/BENCH.ja.md)。

- [ ] **TST-01 現状の照合**: 計画・coverage・library 実装・runner・実行 artifact の不整合を一覧化する。
  各契約を再利用/作り直し/対象外候補に分け、理由を書く。文書上の実機確認と今回の未測定を混同しない。
  2026-10-29: test-coverage の「sleep/RTC API 未実装」「CDC/HID 等の sketch USB class 未実装」を直した。
  2026-11-14: 照合した（計 77 件）。直したもの: coverage の項目を 1 問 1 項目に（uart・spi・wire・softwire・synckit・
  selfsys を関数ごと、uart2 と route の二重数えをやめ、reset-reasons を足す）、system の watchdog と sleep を別の関数に、
  wire の取引の関数を test_wire_repeated_start に、coverage.py は系列ごとに最新の実行を出して前の最良を後ろに書く
  （回帰が見える）、DUT が「無い」と答えたスキップは `n/a:` で分母から外す、pytest の前に落ちた case は全項目の ✗、
  自己検査（selfcheck・selfbus・selfsys）は別の表。place.py は同じ相手の 2 つ目の口を not_chosen に書く。
  TEST_PLAN・tests/README・docs/test-coverage の古い記述（2026-11-05 の実機待ちの表、「新 suite では未整備」の列など）。
  残り:
  - [x] USB の項目に controller（full_speed …）と対向（S3 / P4 / Pico / PC）の軸。junit に record_property で残し、
    coverage の欄を分ける。同じ相手の口が複数ある記録で、口ごとに case を流す。→ 2026-11-20: coverage.py に「USB, by controller
    and peer」の表を足した（places.json の記録から、case が流れた口の `<controller> -> <peer>`、ハブと SS だけの線も）。残り:
    同じ相手の口が複数ある記録で口ごとに case を流すこと → 2026-12-02: 入れた。2 本目以降の口（ホスト向け・ピア向けそれぞれ）は
    `<台>-<口>` の台として解決し、その種類の case だけを流す（place.usb_more_ports、resolve の usb_port、coverage は台の選んだ口）。
    単体試験で確かめた。そういう記録の台はまだ無く、実機では未。（2026-12-02: 軸の表と口ごとの流しの両方が入ったので閉じる。2 つ目の口を持つ
    記録ができたら、最初の流しで確かめる。）
  - [ ] 計画にあって試験の無い契約: USB のコアとの共存（何との共存かを決めてから）。STALL の解除と相手のリセット後の
    再通信は 2026-11-20 に usb-ss-iso::test_usb_vendor_halt・test_usb_vendor_after_reset（PC の libusb、H417 の SS）を足して
    通った。FS / HS の DCD は PC につながる口が無く未確認（ピアの Pico / P4 にはホストの CLEAR_FEATURE とポートのリセットの
    口を足す必要がある）。
    → 12-19 調べた: Pico（Adafruit TinyUSB 3.8.0、rp2040 のネイティブのホスト）では作れない。hcd_edpt_clear_stall() は rp2040 の
    実装が panic("hcd_clear_stall") で、CLEAR_FEATURE の後にホストのトグルを DATA0 に戻せない。tuh_rhport_reset_bus() はバスの
    リセットを出すだけで、usbh は接続のときにしか列挙し直さない。CH32RV のホスト（CH32RVUsbHost）を相手にする形にする
    （USB 2.0 の口どうしの CH32RV の対向の配線待ち。デバイスの suspend の試験と同じ台）。Wire のデータの NACK・
    timeout・バスの回復・clock stretch は試験があり（wire / softwire の test_wire_data_nack ほか）、2026-11-20 に X035・V205 で
    wire・softwire とも、H417 で softwire が通った（H417 のハードの Wire は上の潰れたクロックの件）。
    → pulseIn / pulseInLong（signals::test_pulse_in）と shiftIn / shiftOut（softspi::test_shift）は 2026-11-20 に足して、
    X035・V205・H417 で通った。
- [ ] **TST-05 機材台帳と配線**、**TST-06 初回測定**（実機が要る）。

### フルテスト（2026-11-20、f90df6d3、H417 を除く 14 台）で残ったもの

直したもの: M030 の全 case がビルドで落ちた（既定の口の無い石の SDA / SCL、b7088f5c）、V003 の periph / selfcheck が 16 KB を
超えた（ecdd198b）、X315 の CCID の期待値（72377c2c）、V407 の PB1（板で PA7 とつながる。defect `pad:PB1`、`pad:` を
port_lines で除くように）。流し直して通ったもの（1 回だけの失敗）: V003 uart（IrDA / multiprocessor）、V006 selfapi の VTF
（81 対 80）、V205 / X035 signals、X035 softwire、V203RB usb-peer-host-input。

- [x] **L103 の ADC が 0 V で約 1550 を読む**（l103c8t6-pico）: selfsys の adc_pads で、DUT 自身が出力 Low にした端子が全部
  1523〜1587（PA4 は 1190）、High は 4095。selfapi の millivolts（2069 mV at 1、0 at 0）・opamp も同じ原因に見える。2 回とも
  再現。ADC の CTLR1 / CTLR2・ADCPRE・校正の値を実機で読む。
  → 2026-11-21 の実機の調べ（scratchpad のスケッチ）: コードの退行ではない。同じ EVT の板で adc_pads が通った 11-19 の版
  （ad1e2cd）のコアでも、今は同じ形で落ちる。プローブは端子を駆動していない（浮かせて 0、プルアップで 1）。TSVREFE・BUFEN・
  CFG の FIFO_EN（EVT の例は入れる）・CPU 48 MHz・ADCPRE /2〜/8 のどれでも直らない。読みは「直前の変換の値＋今の入力」のように
  見える（Low の読み = 直前の ch17 の値、ch18 の VDDA/2 ≒ ch17 の値＋2048、High は 4095 で頭打ち）。ADC を切り入れして校正し直すと、
  0・11・2048・4095 に張り付く。CFG（0x50）は 0。端子をアナログのモードにして analogRead() すれば Low は 0 と読めるが、
  analogReadVref() は 237〜3041 とばらつく。11-19 から 11-20 のあいだに、板かチップの状態が変わったとみる。
  → 同じ日の続き: 足されているのは「直前の値」ではなく、校正（CAL）が書く一定のオフセットだった。TSVREFE を切った ch17（0 V）も
  約 1500 と読み、全チャンネルが「入力＋約 1500」。CAL をかけ直すたびにオフセットが変わり（1558 → 1175 → 1330）、RSTCAL だけでは
  消えない。ハブ 7 の port 3（3-2.3 の 3、プローブごと）を切り入れしても同じ。このチップの ADC の校正が壊れたとみる。
  コアは直さない。別の L103 で、同じ試験が通るかを確かめる（ユーザーにチップの交換を相談）。
  → 2026-12-19 解決: チップは壊れていなかった。EVT の ADC_FIFO_Cmd() が校正の前に FLASH の文書に無いワード 0x4002202C の bit 9
  （「offset calibration」、鍵と 0x40022034 の bit 29 の錠の奥）を立てていて、コアはそれをしていなかった。立ててから校正すると
  0 V が 8〜12、ch18 の VDDA/2 が 2041、VREFINT が 1538。立てないと校正のたびに +530〜+1550 のオフセット。コアが校正の前に立てる
  ようにした（L103 / M103、generate.py の ADC_FLASH_OFFSET_CAL）。l103c8t6-pico の selfsys・periph・selfapi が PASS。
- [ ] **M030**: run_hardware を `--env-file tests/.env` なしで起動し、defect が効かないまま logic が PA7（板が保持している
  端子）に PWM を数秒出した（2026-11-21）。基板の確認待ち。正しい記録で流し直すかは確認の後に決める。
  12-20: 起動の穴は塞いだ。run_hardware が自分で tests/.env を読み、環境に無いキーだけを補う（uv の --env-file と同じ読み。
  36 キーすべてで値が一致）。--env-file を付け忘れても、口の記録（defect）が効く。
  12-20: M030 で selfapi を 3 回流し（平均の試作、端子は動かさない）、書き込み・起動・コンソール・ADC の読みとも正常で PASS。
  ソフトから見える範囲では石は壊れていない。板（インバーターの段・FET）の目視の確認はユーザー。
- [ ] **1 台も走らない case**: pd（pd の記録の台が無い。機材が要る。12-20 に run_hardware の places で全 21 台（書き込みなし）を見て、pd を持つ記録は 0。pd の配線は「USB PD の配線」の項目）。usb-peer 系は V103・V203C8T6・V307 に USB の線が無い。
  usb-peer-media は RP2040 の相手では走らず V407 だけ。

H417 の 2 台（2026-11-21、646c1824、h417qeu6-pico と nanoH417）: PASS 51・FAIL 7・SKIP 1。wire（既知の潰れたクロック）、
analog（PA4 / PA5 の線の揺れ、DAC2 の幅）、signals::test_complementary（break の resume()、上の既知）、usb-peer-firmware
（UF2 が 141 ブロック中 0、下の既知の項目の 4 回目）は既知のまま。新しく見えたもの:

- [x] **nanoH417 の sd のカードが応答しなくなった**: 全体の実行では SDIO の 6 件が通り、最後の test_sd_spi（SoftSPI）で
  「カードが応答しない」。その後は SDIO も 400 kHz・1 ビットのカードの初期化から通らない（内蔵 LinkE の口を 3 秒・10 秒切って
  も同じ。VIO18 は PWR_CTLR=0x0E00 で 3.3 V）。11-17 は同じ順で全部通った。カードの抜き差しをユーザーに頼む。
  → 2026-12-02 に流し直した: 1 回目は SDIO の 6 件が通り test_sd_spi だけ落ち、2 回目からは全部落ちる（11-17 の形と同じ）。
  試験の fresh_card は LinkE の口を切り入れしてカードを SD / SPI のどちらでもない初めの状態に戻す作りだが、口を 5 秒・30 秒
  切っても戻らない。今は LinkE の口がカードの電源を切れていない（板がほかの線から給電されている疑い。同じハブの 3-2.2.2 と
  .3 は OEP のプローブ）。SD の側の誤りでなく、カードの電源の経路の問題とみる。板の給電の経路を確かめるか、カードの抜き差しが要る。
  → 2026-12-19 原因が分かった: カードの電源は回路図（wuxx/nanoCH32H417 の hardware/nanoCH32H417-v1.0.pdf）で VDDIO = 3V3
  （R2 0 Ω、U2 ME6211 の LDO、入力は 5V）。DUT からは切れない。5V には SS の Type-A の VBUS も直結で、A–A のケーブルの先の
  相手（oep://80f1b2d80946/h417qeu6-h417、プローブはハブ 3-2.2 の p3）の板から給電されている。今の作りどおり p1 だけ切ると
  SDIO の後の test_sd_spi が落ちる（12-19 の全体試験と今日）。p1 と p3 を同時に 15 秒切ると、SPI に入ったままだったカードが戻り
  SDIO の 6 件が通った（その後の SPI は p1 だけの切り入れなので落ちる）。直し方の案（ユーザーの判断待ち）: (a) 機材: nano と
  相手の間の SS のケーブルを VBUS を切ったもの（下の「USB の試験の配線」の部品）にする、(b) 試験: fresh_card が相手のプローブの
  lease を取ってからその口も切る（プローブの再起動を待つ。同じプローブの x315mcu6-pico を巻き込まないよう lease が要る）。
  → 同じ日 (b) で直した（ユーザーの決定）: fresh_card が記録の usb の CH32RV の相手のプローブの lease を取り、LinkE の口と一緒に
  5 秒切る。プローブが戻って lease が取れるまで待ち、すぐ end で放す。sd が 3 回 PASS（7 件ずつ）、間に挟んだ usb-peer も PASS。

### 常駐ベンチの全台試験（2026-11-13）で残ったもの

全台を流して見つかったものの多くは直した（コア: H417 の Wire が I2C1 を取って動かなかった、SS の Video の記述子の長さ、
V20x の standby が RTC で起きない、HardwareSerial の end() が端子を AF のまま残す。試験: WCH-Link の台の OEP の線の case、
デバッグの端子、隣の線のプル、SoftSPI の速さ、logic の burst、standby の端子の幅、Pico の HID の待ち）。残りは次のとおり。

  → 2026-11-21: ひげは 20 ns 未満で DUT の出力ではない（6 本を 50 MS/s で取ると P4 の流しが溢れて測れない）。[wireskein] の
  勧めで、判定でなく取り込みでプローブのグリッチフィルタ（P4 / P4X は 25 ns だけ）をかける。sweep() と ws_capture に
  glitch_filter_ns を足し、six_step だけ 25 ns。H417・V006・V205・X315 の signals が全部通る（WireSkein の記録に
  glitch_filter_ns 25、欠落 0）。
- [ ] **I2C のクロックの試験と文書（2026-11-14、ユーザー: WireSkein の精度が上がってから測り直して決める）**: 保証は「設定より
  速くならない」（ハードは CCR の切り上げ、SoftWire は半周期を詰めない。どちらも済み）。コアの上限の扱いは案 A（頼まれたとおり
  設定し、頭打ちにしない。ユーザー）。試験の案（速さの段 20k〜3.4M、測った SCL ≤ 頼んだ速さ × 1.03、上限の 5 分の 1 以下では
  90 % 以上、上限は試験の中で一番速く頼んだ SCL、取り込み 80 MS/s）は scratchpad の wire-clock-test.patch。今の WireSkein の
  scl_hz は跳ねを含む縁から数えるので、跳ねのある線では速く出る（[wireskein] に依頼済み）。測った値（線込み）: ハードは
  1 MHz まで取引が正しく、1.4 MHz 以上で壊れる台がある（設定の High が 250 ns 前後を下回ると。Fm+ の最小 260 ns とほぼ一致）。
  試した案 C（1 MHz で頭打ち＋High 260 ns 以上）は 6 台とも 3.4 MHz まで頼んで取引が正しかった（採らない）。SoftWire の上限は
  V003 約 102 kHz、V006 79 kHz、X035 66〜73 kHz、V103 172 kHz、V205 364 kHz、V203 537 kHz。
  → 6-2 の P4 を、取り込みに入力ヒステリシスが入る版（0.0.56+c9b12b2）にしたあと（2026-11-14 夜）: SoftWire の「速い」の測り違いは
  6 か所から 2 か所に減り、SoftWire の取引は 6 回とも正しい。ハードの Wire は 20〜100 kHz でまだ 5 か所「速い」と出て（WireSkein の
  scl_hz 待ち）、ハードの取引は 20 kHz でも 6 回中 4 回崩れる（H417 の保持時間 170〜200 ns と P4 の受け手の競り）。
- [ ] **常駐ベンチの I2C の線は、規格の立ち上がりを満たさない（2026-11-14）**: どの台も SCL / SDA を引き上げるのはプローブの
  入力プルアップ（P4、約 45 kΩ）だけで、立ち上がりが数 µs（規格は 1 µs 以内）。P4 の入力の High は VDD の 0.75 倍からで、
  DUT（シュミット）より高いので、ゆっくり上がる SDA を DUT は High、取り込みは Low と読み、縁の跳ね（50〜150 ns）も細かく
  取るほど写る。取り込みの基準どおり wire を 100 MS/s にすると、X035・V205 でも WireSkein の解析だけが崩れる（DUT の答えは
  正しい）。配線は変えない（ユーザー）。試験を「速さ」（100 kHz で DUT の出す SCL の周波数・High / Low の長さ・戻り値）と
  「取引」（線が落ち着く遅いクロックで、Sr を含む読み書きを WireSkein で復号。ひげの許容はベンチの跳ねの幅で決める）に
  分けた（2026-11-14 夜）: wire.output-only は 100 kHz で DUT の SCL の周波数と NACK、wire.repeated-start は 20 kHz で取引。
  取り込みは復号の T に対して 5 MS/s（25 倍）、ひげの判定は未検査（WireSkein が spike_max_s より短いパルスを捨ててから
  読むようになったら 100 MS/s に上げる。[wireskein] に依頼済み）。X035・V205・V203 の wire、X035・V205 の softwire が PASS。
  6-2（H417）は [oep] が使用中で未確認。H417 の短い保持時間（170〜200 ns）と P4 の競りは、遅くしても残る見込み。
  → WireSkein が I2C を規格の入力どおりに読むようになった（50 ns 未満のパルスを除き、遅い縁の何度ものまたぎを 1 つの縁と
  して読み、注意 slow_edge。[wireskein] main、未リリース）。リリースされたら tests の wireskein を上げ、wire を 100 MS/s に戻して
  全台で確かめる。6-2 の core-20261114T104917Z-ba291801 の 0x13 だけは、SCL の High がプローブのしきい値に届いていないとみられ、
  読めない（[wireskein] の tests/data/i2c_bench）。
  → 12-20: wire は 100 MS/s・I2C の入力どおりの読み（WireSkein 0.0.28 から）で、wireskein 0.1.3 で X035・V205・V203・H417 の
  wire・softwire が全部 PASS（H417 のハードの Wire も）。クロックの判定（judge_clocks: 頼んだ × 1.03 以下、上限の 5 分の 1 以下では
  10 % 以内）も入っている。測った SoftWire の上限が 12-02 から 1〜2 割下がっていた（V205 300k → 270k など）。命令は同じで、
  12-03 に micros() を小さくした（呼び出しの形）分、scl_high() が立ち上がりの待ちで毎回 micros() を呼ぶのが遅くなっていた（古い
  取り込みを今の WireSkein で測り直しても 300k / 270k で、測り方の差ではない）。半周期の間は SysTick で待つように直し、7 台の
  softwire が PASS、上限は X035 74k・V006 110k・V003 158k・V103 206k・V205 429k・V203 556k・H417 1.08M（README を更新）。
  残り: 保証と試験はそろったので、文書（Wire の README の上限・保証）で足りるかをユーザーに確かめる。
  → クロックの試験（2026-11-14 夜、ユーザー: 速さを変えてハードとソフトのずれを見る）: wire.output-only が 20 / 50 / 100 / 400 kHz
  で SCL を測る。X035・V205・V003 の wire / softwire、V203 の softwire が PASS。V203 の wire だけ、SCL の縁の 50〜100 ns の跳ねを
  今の WireSkein が周期に数えて 22〜24 % 高く測る（新しい WireSkein の slow_edge の読みで直る見込み、リリース待ち）。
  → 2026-11-15: wireskein 0.0.28 に上げ、wire.output-only を 20 kHz〜3.4 MHz のはしご・100 MS/s にして 7 台で測り直した。
  クロックの判定（頼んだより速くない、上限の 5 分の 1 以下で 10 % 以内）は Wire・SoftWire とも全部通る（V203 の 22〜24 % も
  消えた）。3.4 MHz を頼むとハードの Wire は 6 台で転送が 5。ユーザーの判断: 絶対に動かない値だけエラー、設定できて動くか
  分からない値は今のまま。試験は 400 kHz まで成功を求め、それより上は記録だけ（925875b6）。残り: 6-2（H417）の取引は
  潰れたクロックで落ちる（上の項目）。
  → 2026-12-02（ユーザー: 止めたつもりはない、精度が上がっていれば測り直す）: wireskein 0.1.1 で wire / softwire を 9 台に
  流し直した。WireSkein の判定（クロックの「頼んだより速くない」「上限の 5 分の 1 以下で 10 % 以内」を含む）は全台で ok だけ
  （wire 154〜156 件、softwire 140 件ずつ、NG・unchecked 0）。I2C を両エンジンで同じ見方で読む WireSkein の改善は Unreleased で、
  0.1.1 の今の判定で足りているので、依頼は要らない。見つかったもの: (1) v003f4p6 の wire の試験のスケッチが flash に入らない
  （昨日の時点で 64 B、今日の Wire / EXTI の分で 384 B あふれた）。試験のスケッチの数字の読みを strtoul / strtol から小さな
  関数にして約 600 B 減らし、15640 B で入って wire / softwire とも合格（296 件 ok）。(2) H417（h417qeu6-pico）のハードの Wire で
  2 バイトの読み出しが最初のバイトを 2 回返す（08 f4 を 08 08）: BTF の後に DATAR を続けて読んでいた。2 つ目の前に RXNE を
  待つように直し、wire が合格。6-2 の「潰れたクロック」で落ちる 7 本にこれが混ざっていたかは、6-2 で流し直して確かめる。
- [x] **6-2（H417、PB11 / PB10、100 kHz）の wire が落ちる**: 2026-11-18 に、I2C の入力クロックを範囲内（HCLK 50 MHz、V5F 200 MHz、
  boards.txt を一時的に書き換え）にしても、試験の I2C を 100 kHz にしても、同じ 7 本が落ち、潰れたクロックも同じ割合で出た
  （範囲外の 100 MHz や速さは原因ではない）。CPU Clock の項目は EVT に無いので足さない（ユーザー）。Wire の README に注意を書いた
  （affad345）。外付けのプルアップが無いと、これ以上は切り分けられない。以下はそれまでの記録: DUT の I2C マスターは正常（2026-11-14 の見直し）。プローブの
  入力プルアップだけで、相手のいないアドレスへの送信を FREQ 60 / 50 / 40・SPEED 最速で計 1500 回、すべて正しく NACK（2）。
  落ちているのは受け手のプローブの側で、プルアップの弱い遅い立ち上がりに 50〜150 ns の跳ねが乗り（160 MS/s で確認）、P4 の
  i2c-target がそれを余分なクロックと数えて、Sr のあとのアドレスを取り違え、違うバイトを返して線を放さない（DUT は 5、
  preload_tx が unavailable）。2 MS/s の取り込みは 4.5 µs の SCL のパルスを落とすことがあり、「8 クロックで STOP」と見えた
  のはそれ（DUT の誤りではなかった）。配線は変えられない（ユーザー）。P4 の I2C の SCL / SDA のデジタルフィルタと、取り込みの
  glitch_filter を [oep] に依頼（P4 の内蔵プルアップは 45 kΩ の 1 種類、基板に切り替えの抵抗は無い、ファームでの押し上げは
  衝突の危険でやらない）。
  → 2026-11-14 夜: 375 ns のフィルタでも直らず、[oep] の結論は「線の立ち上がりが遅すぎる」（45 kΩ で規格の 1 µs を満たすには
  約 26 pF 以下が要る）。この台の I2C を 20 kHz に下げても同じ（遅い縁の雑音は残る）。配線を変えずに直す手は尽きた。直すなら
  SCL / SDA に 2.2〜4.7 kΩ の外付けのプルアップ。それまでは 6-2 の wire は既知の失敗（記録の defects に入れるかはユーザーと決める）。
  → 2026-11-14 深夜、[oep] と切り分けた: (1) 崩れたあと DUT が 5 を返し続けたのは、相手が読み出しの途中の 0 を SDA に握った
  ままだったため。コアで自動のバスクリアを入れて直した（18e19c42）。(2) 崩れのきっかけは H417 のハードの I2C が作る「潰れた
  クロック」: SCL の High が 20〜80 ns だけで、前後の Low は普通の半周期（20 kHz で 25.5 µs）。1 取引あたり約 1 割、1 を送る
  ビット（その前の Low で DUT が SDA を放したもの）に多い。RTR（2 / 61 / 63）と FREQ（4 / 8 / 30 / 60）では変わらない。
  V203・V205・X035 の取り込みには無く、H417 だけ（台は別）。P4 の target はフィルタ 0〜15・ヒステリシスのどれでも合わせられ
  ない（0 では跳ねを余分に数え、7 以上では潰れたクロックを捨てる）。I2C の規格（標準モードの High は 4 µs 以上）を外れる
  ので、H417 の石の性質として扱う。残り: 規格どおりのプルアップの台（6-2 は配線を変えない）で潰れが出るかを測る（出なければ
  遅い立ち上がりとの組み合わせ）、Wire の README に書くか決める、WCH への報告。6-2 の DUT は FREQ の診断版のまま（次の流しで
  書き直す）。
  → 2026-12-19 閉じる: 12-02 の修正（ハードの Wire の 2 バイト読み出しで、2 つ目の前に RXNE を待つ）から後は落ちていない。
  11-14〜12-02 は毎回 FAIL、その後は 12-02・12-19 の全体試験・今日の 3 回が全部 PASS。「潰れたクロック」と見えていた失敗の
  多くは、この読み出しの誤りだったとみる。線の立ち上がりが遅いこと（上の項目）は残る。
- [x] **プローブ（P4X）の I2C の相手が 1 ビット早く送る**: 5-1 / 5-2 の wire・softwire で、Sr のあとの読みの 3 バイト目などが
  左に 1 ビット寄る（[oep] の解析）。ファームの確かめはユーザーの確認待ち（[oep]）。→ 12-20 に今のプローブで流し直して出ない:
  v203c8t6（5-1）の wire 11 件・softwire 10 件、v205rct6-pico の wire 11 件・softwire 10 件がすべて合格（test_wire_repeated_start を含む。
  飛ばしたのは相手の要る arbitration_lost と softwire の controller_and_target だけ）。閉じる。
- [x] **standby から起きた DUT のコンソールが届かない（OEP のプローブ側）**: 5-1 V203 の deepSleep のあと、プローブ
  （e8f60ae84e28、0.0.55+20b7418）の console のストリームは開いたまま（is_open = true）で書き込みも受け付け、切れたことを
  知らせないので、ch32rv がつなぎ直さず黙る（[ch32rv] の計装版の trace で確認、2026-11-13）。5-1 の system はこれで落ちる。
  V205（30eda0e31108）では通る。起床のリセットで DM もリセットされ、DMCONTROL の dmactive が 0 のまま（モニターの接続を
  借りて読んで確かめた: DMCONTROL 0x00000000、DMSTATUS 0x00000c82）、プローブはそれを見ずに DATA0 を読み続けている。
  [oep] が「poll で dmactive = 0 を見たら立て直す」修正をユーザーの了承待ちで用意している。ch32rv 側は、書き込みが no_resource で断られたら
  つなぎ直すよう直した（以前は 'transfer-failed 0x0a' で終わっていた）。→ 12-20 に 5-1 の system がプローブ 0.0.70・ch32rv 0.64.0 で
  PASS（test_sleep を含む 7 件）。

## CH32H41x の V5F と V3F（2026-11-11 から）

- [x] **CPU Core = V3F の Serial の出力が乱れる（2026-12-17、h417qeu6-pico）**: 行が 2 つ混ざった形（`hello hel1000l000o`）。
  BRR は V3F・V5F の版とも 0x364 で同じ。両方の hart を読むと、V5F も同じ番地・同じ sp でスケッチを動かしていた（デバッガの
  両 hart の resume で起きた V5F が、V3F の版の `_start` からそのまま handle_reset へ進む）。crt0 の V3F の版の入口で
  PFIC_SCTLR bit 16（V5F で 1）を見て、V5F なら割り込みを切って wfi で待つようにした。直した版で出力はきれいになり、V5F は
  止まったまま、V3F の版の touchRead も通った。デバッガなしの電源投入でも V5F が起きるかは見ていない（起きても止まる）。

- [ ] **WeAct Logic Analyzer V2（2026-12-16 ユーザー: 純正の IAP のまま、各スロットに自由なアプリを書けるように）**:
  メニュー App Start（H41x 汎用、0x08000000 / 0x08006000 / 0x08052000 / 0x0809E000）とボード WEACT_LA_V2（既定スロット 2）を
  入れた。手元の 1 台（ベンチ外、CH32H417WEU6、チップ ID 0x4172053D）で確かめたこと: IAP 経由でスロット 2 に書いた像が起動し
  USBSS で列挙、1200 bps の自動リセットで IAP（fe17）に入る、FirmwareCDC（Update）での入れ替えがスロット 2 の中だけに書く
  （前後で IAP・スロット 0/1 は 1 バイトも変わらず。設定の領域は IAP がスロットの選択のたびに足す 16 B の記録だけ）。
  残り:
  - [x] ch32rv に WeAct の IAP の書き込みの経路（[ch32rv] に依頼）。fe17 は Linux で usbhid が付かず hidraw が出ないので
    EP2（割り込み）を直接。命令は消去 0x81（番地）・書く 0x80（62 B ずつ、長さ 0 で終わり）・照合 0x82・終了 0x83・再起動 0x85・
    スロットの選択 0x86。照合は番地の欄を無視して読み位置が進む（IAP に入った直後は 0x08006000）。8 KB に 0xFF で埋める。
    IAP と設定の領域（0x080EA000〜）への書き込みは断る。入り方: うちのスケッチは 1200 bps、純正のロジアナは bulk の 0xAE、
    スロット 1 の純正は 2048 baud。発見に fe17 / 5537 / 5540、udev（usb のノード）。手順を確かめたスクリプトは手元にある。
    これが入るまではリリースしない（今は書き込みのボタンで書けない）。
    12-16 に ch32rv の作業ツリー（0.60.0 の後、`boot iap flash` / `boot iap select`）で実機を確かめた: 5537 からスロット 2 に
    書いて起動（2.1 s）、スケッチの口から 1200 bps で入って `--no-activate`、0x08000000 の像は exit 2 で断る、select 0 で純正に
    戻る。[ch32rv] のリリース・同梱のあとに WEACT_LA_V2 の upload（`ch32rv boot iap flash … --device {upload.port.address}`、
    発見は ch32rv-iap://）をつなぐ。
    → ch32rv 0.61.0 を同梱し、upload をつないだ（f4d49030）。udev の規則（fe17 / 5537 / 5540）の写しも 0.61.0 に合わせた。
  - [x] VIO18 を基板のレギュレーター（PA5 の DAC2）で動かし、チップの LDO を切る（VIO18 Supply メニューと
    `CH32RV.setVio18Millivolts()`、ch32rv_vio18.c の CH32RV_BOARD_VIO18_*）。IAP は LDO を入れたまま（ストラップの 1.2 V）、
    DAC を止めて渡していた。12-16 に手元の 1 台でレジスターを確かめた（VSEL 111b、1.2 V で DAC 2606 は WeAct と同じ、範囲外は false）。
    `rgbLedWrite()` の反転（CH32RV_RGB_LED_INVERTED）: PC2 を DMA で取り込み、極性と GRB の値、T0H 330〜440 ns・T1H 770〜880 ns を確かめた。
    例 3 つ（Basic・Meter・SerialBridge）を実機で: Meter は自分で出した 1 kHz / 390.625 kHz / 6.25 MHz を測れ、SerialBridge は D13 に TX。
  - [x] 目で見る確認（ユーザー）: LED が電圧の色で明滅するか（段が本当に反転か）、KEY の色の切り替え、D0 の High が IO 電圧か（テスター）。
    12-18 ユーザー: OK。明滅の幅（色の 4〜20 %）が狭く、消えきらないので分かりにくい（動きは OK）。下を 0 % にするかは未決。
    確かめた後、スロット 2 に OEP のファーム 0.0.71 を書き戻した（noc で 96,196 B、ITCM 95,004 B、はみ出し 0）。
    同じ石の USB のシリアル番号が OEP のファーム 529c50f8ad715433、コアの CH32RVUsbDevice AD715433529C50F8（32 ビットの 2 語の順が逆）。
    コア・ch32rv・WCH-Link は UNIID1 が先で、OEP のファームだけ逆だった。[oep] が oep-probe-arduino c7bb640 で直した（次の書き込みで
    LA V2 は ad715433529c50f8 になる）。明滅は 0〜20 % に直した（87f6c206、ビルドのみ、実機は未確認）。
    PC6（D9）は WeAct が SWPMI のバイパスを入れるが、無しで入出力とも動いたので入れていない。
  - [ ] OEP の H417 ファームを LA V2 で: UHSIF のデータ線と D0〜D15 が同じ。スロットのビルド（App Start）、起動時に VIO18 を
    決めること（PA5 の DAC2 が基板のレギュレーターの電圧を決め、チップの LDO は切る。入力のしきい値も VIO18 に従う）、
    入力の前段の回路図が無いので出力にしない構成を [oep] と相談。
    試した（スクラッチ、oep-probe-arduino 0.0.69、bulk・HID・CDC・logic・counter）: スロット 2 で 72 KB、1209:4F45 が
    SuperSpeed で列挙、UHSIF の 16 本の stream は 50 MS/s まで欠落 0、100 MS/s 以上は区間を落とす。CDC への 1200 bps で IAP に戻れる。
    [oep] に 2 件を送った: Ch32.h の oepAddCdc が USBDevice.begin より前に cdc().begin を呼び、コアが既定の設定で USB を
    始めて VID/PID が 1209:0001 になる。oep-client の acquire が最初の logic（fn 1、250 kHz）しか選べず UHSIF に届かない。
    oep-probe-arduino に LA V2 の例を置くか: 12-18 ユーザー、安定して動くようなら置く。2 件は [oep] が直し（867b971 / b62b54d、未リリース）、実機で確かめた。
    50 MS/s は際（きわ）: ホストが混んでいた時間帯（load 8〜10）は版によって毎回区間を落とし、空いてから同じ版で 8 回とも欠落 0。
    関数の配置を疑って揃える試しもしたが、配置では説明できなかった。
    200 MS/s の原因（12-16、ユーザー「200Mspsで動くようにしてね」）: run が buffer＋gap＝16448 B の倍数で、毎回 64 B の短い
    パケットで終わる。ホストの URB が run ごとに 1 本で終わり、Python の完了の数が増えて追いつかない（同じ読み方で生ベンチを
    読むと 16448 B は 305 MB/s・最大 4.4 ms の待ち、23552 B は 377 MB/s・待ち 0。UHSIF の同時書き込みは無関係）。
    bufferBytesFor で buffer＋gap を 1024 の倍数（16320＋64）にすると、プローブ側は 200 MS/s×8 で止め 0・落とし 0
    （DCD の転送は最大 65 µs、約 430 MB/s）。残りはホスト: クライアントの usb-process の _Split が backlog を超えたフレームを
    捨て（1 秒で 18〜48 MB、load 5〜6）、理由を「プローブが落とした」と出していた。[oep] が直した（oep-probe-arduino 26a16d0、
    oep-client-python baa0f59 で理由にホストの分を添える、未リリース）。実機で確かめた。
    残りもホスト: (1) URB 32 KiB×480 では子の完了の処理が追いつかず、カーネルの URB が 0 本の時間が 1 秒に 171〜232 ms
    （usbmon）。256 KiB×60 にすると 0 本の時間は 0、backlog 512 MiB と合わせて 200 MS/s×8 の 1 秒が 5 回とも欠落 0。
    (2) backlog 既定の 64 MiB では本体の消費（約 107 MB/s、取り込み中のビット面への並べ替え _samples_at_once が主）が足りず
    _Split で落ちる。どちらも oep-client-python の判断として [oep] に送った。
    純正と同等以上へ（12-17、ユーザー「負荷のせいにしないで深掘りして」）: ファームは 26a16d0 のまま（16 KiB のフレーム。
    63 KiB にしても要らなかった）、クライアントだけの変更をスクラッチで試し、load 6〜8 の 4 コアで 8ch×200 MS/s と
    16ch×100 MS/s が 6 秒 6/6・10 秒も欠落 0（スプールは tmpfs。純正は 8ch×200 MS/s で 0.5 秒）。
    効いたもの（1 つずつ外して各 6 回）:
    - 子→親のパイプを生のバイトにして呼び手のスレッドで読む（writev / readv）。外すと 6/6 落ちる。GIL を手放した I/O の
      スレッドが取り戻すのに待つため（convoy）、パイプが約 140 MB/s。
    - コピーを減らす（転送のバッファから backlog へ 1 回、バッファの差し替え、フレームは memoryview）。外すと落ちる。
    - URB 256 KiB×60（外すと 2/6）。P4X のように短いパケットで区切るプローブでは逆効果なので、速さなどで選ぶ。
    - パイプの容量 1 MiB（外すと 2/6）。
    - stream の poll 0.02 秒（外すと 1/6）。
    - 生のまま書いて、終わってから numpy の 8×8 転置でビットへ（約 415 MB/s、_samples_at_once は 8 本 153・16 本 42。
      結果は一致）。取り込み中の変換は、速い転置でも 6/6 落ちる。
    要らなかったもの: switch interval。
    ディスクへのスプールは 20 秒以上で落ちる。この SSD は単体でも 4 GB の持続書き込みが 349 MB/s で落ちていき、1.4 秒止まる。
    スワップも同じディスク。測定と差分の置き場所を [oep] に送った（実装は [oep]）。acquire が TMPDIR に残すスプールを
    ベンチで 77 GB 溜めてディスクを満杯にしたので消した（後始末の要否も [oep] に）。LA V2 のスロット 2 は Basic に戻した。
    16ch×200 MS/s（400 MB/s、純正も途切れる）: この石の USBSS の bulk IN は生で約 400〜404 MB/s（UHSIF を 200 MS/s で同時に
    動かしても同じ）。フレームの頭を含めると約 401.6 MB/s 要るので、欠落 0 はこのリンクでは無理。今のファームはワイヤ上
    約 310〜333 MB/s で、残るのは 39〜74 %。原因は run を 1 本ずつしか出さないこと（完了 → loop の poll → 次の run の間、
    リンクが空く）。2 本まで出すスクラッチの版で 367 MB/s・94 % が残った（3 回とも）。8ch×200 と 16ch×100 の 6 秒は 3 回とも
    欠落 0 のまま。host test の logic-uhsif は 54/54。3 本は 16ch×200 で約 96 % だが、8ch×200 で落ちたので採らない。
    フレーム 63 KiB は悪化（リング 4 本）。RAM の空きは 411 KB で、32 本のリングは入らない。落ちた所が数千の区間になると、
    クライアントのスプールが区間ごとに 17 個のファイルを開いて詰まる。差分（runs-out-2.diff）と合わせて [oep] に送った。
    [oep] が両方を自分の形で入れた（oep-probe-arduino b7bc757、oep-client-python 8cf9502〜7b326ec、未 push）。LA V2 の実機で
    確かめた（環境変数なし、スプールは tmpfs、load 5〜9）: 8ch×200 MS/s と 16ch×100 MS/s の 6 秒は backlog 既定・512 MiB とも
    3 回ずつ欠落 0。16ch×200 MS/s の 1 秒は既定の 64 MiB で 66〜70 %（split で約 105 MB 落ちる）、512 MiB で 91〜98 %
    （落ちたのはプローブ側だけ）。SuperSpeed の機器は backlog の既定を大きくする案を [oep] に送った（判断は [oep]）。
    スプールの残りは無くなった。リリースされたら tests の oep-client を上げ、LA V2 で同じ測りをもう一度する。
    12-17: 16ch×200 MS/s の残り 7 % の原因はコアだった。writeDirect が 64512 B の切れ端に分かれ、次の切れ端を loop から出すので、
    隙間が loop の忙しさとコードの配置で変わる（同じ論理で配置だけ違う版が 15〜155 か所）。転送の長さを 32 ビットにし、USBSS は
    転送の全体を割り込みの中でつなぐようにした（CH32RVUsbDevice、maxTransfer()）。[oep] の 61e43c6 をこのコアで作ると 6 秒の
    欠落が 0（3 回、同じ形の試作で 8 回）、前のコアでは 47〜66 か所。Python の側は 512 MiB でも split_waiting_max が上限に張り付く（親の処理の限界、[oep] が対応）。
    [oep] が OepH41xLogic をこのコアに合わせる。
  - [x] 純正のホストのソフト（U3LogicAnalyzer 0.2.1）の不具合 2 つは WeAct に知らせない（12-18 ユーザー）: CLI がヘッダーの
    処理中に届いた先頭の約 30 ms を捨てる、遅い速さで 256 KB×32 本の転送が 500 ms で時間切れになり途中のデータごと捨てる。
- [ ] **H417 / H416 の USBSS のホスト（フルスペック、2026-11-14 ユーザー）**: ハードはホストにも対応（RM 27 章「USB3.0 SuperSpeed
  Host/Device Controller」、EVT の USBSS/HOST に 3 つの例: セクタの読み書き、ハブ越し、ハブ越しの USB メモリ）。CH32RVUsbHost に
  USBSS の HCD を足す: 制御・バルク・割り込み・等時、ハブ越し、USB 2.0 の機器（同じ口の 2.0 の線）の扱い。EVT のドライバは
  ソース（ch32h417_usbss_host.c 約 300 行、列挙とハブの ch32h417_enum.c 約 2400 行。`.a` は FAT の libRV3UFI だけ）。試す相手の
  配線が要る。
  決めたこと（2026-11-14 ユーザー）: SS のホストは SS だけ。同じ口の USB 2.0 の線は USBHS（SWD と同じ PB8 / PB9）で、別の
  コントローラーとして扱う（常駐ベンチでは HS は使わない見込み）。ストリーム（UAS）と 1 間隔に複数 burst の等時（Mult>0）は
  実機で試してから決める（ホストのレジスタに Stream ID の欄が見当たらない）。対向は H417 どうしの直結（片方が DCD）。
  設計の下調べ（EVT と RM、エージェント）: エンジンは TX / RX が 1 組で、端点の切り替え・ERDY 待ち・割り込みと等時の間隔は
  ソフトが組む。EVT にホストの等時の本体は無い。ERDY にデバイスのアドレスが出ないので、ハブの先の SS の機器が複数だと
  どれの ERDY か決まらない。スタックの直す所: 先にハブがあるときの速さを status の bit 9 / 10 で決めている（SS ハブでは
  bit 9 は PORT_POWER）、mps0 が uint8_t、クラスの受け口が 512 で SS の 1024 バイトのパケットがあふれる、SS ハブ（記述子
  0x2A、SET_HUB_DEPTH、ルート文字列、変化のビット）。DCD の USBSS の割り込みハンドラーは USBHS2 と同じくコアのフックへ移す
  （ホストと両方入れるとリンクでぶつかる）。段: 0 共通のヘッダーとフック → 1 リンクと接続 → 2 制御と列挙 → 3 バルクと
  ERDY → 4 burst → 5 割り込み → 6 ハブ → 7 等時 → 8 warm reset と再列挙。
  段 0 は済み（0773d83d、ビルドだけ。SS デバイスの実機の確認は次に 6-2 で）。HCD の本体は下書き中。範囲はストリーム・
  Mult>0・U1〜U3 も作る（2026-11-14 ユーザー: 基本はすべて作る）。対向の配線は下の「USB の試験の配線」。
  → 2026-11-20 初めて実機で流した（h417qeu6-h417: DUT 640eb63c が SS のデバイス、相手 A94B8F062EE9 の nano が SS のホスト）。
  usb-peer は DUT が READY を返さず落ちる。原因は電源: ホストが SS を始めると DUT が POR/PDR でリセットされる（RCC が丸ごと
  既定に戻り、RSTSCKR（H417 は 0x28）が 0x88000000 = PORRSTF + LPWRRSTF、RAM は残る）。DUT の SS を使わないスケッチ
  （runtime）ではホストを動かしても落ちない。落ちる前に DCD の割り込みは無い（足跡で確かめた）。両側の SS の PHY が動き出す
  ときに、ホストの SS の口の VBUS から取っている DUT の電源が足りない見込み。リセット後は V5F が 0 番地のまま起きず（V3F が
  起こせていない）、SWIO の端末も黙る。ホストの側は動き続け、`dev` は 0 台。→ DUT を別に給電（VBUS を切った A–A の線）
  してもらってから続ける。HCD の中身はまだ何も試せていない。
  → 2026-11-20 続き: 別給電で DUT は落ちなくなった。DUT が SS.Inactive に入ったまま、ホストは自分では Inactive を見ず
  Polling の失敗（→ Disabled）を繰り返していたので、学習に 3 回失敗するごとに warm reset を出すようにした（DUT は
  RxDetect に戻る。H417 同士のリンクはまだ上がらない）。ホストの切り分けに USB3 メモリ（16 GB）を A94B の SS の口に挿し、
  電源を入れた直後なら: リンク（0.36 秒）・LMP・列挙・SET_SEL・U1/U2 の許可・GET_MAX_LUN・MSC の BOT（TEST UNIT READY、
  READ CAPACITY のデータと CSW、NRDY → ERDY）・文字列の記述子まで 0.59 秒で通った。直したこと: 転送を終える
  パケットの EOB で流量制御に入っていた（メモリは CSW に毎回 EOB を付け、次のデータで ERDY を送らないので、毎回
  ERDY_RETRY_MS の 100 ms 待っていた）。分かった制約:
  - WCH-LinkE で接続すると（端末・read・halt）H417 の HSE が切られ、HCD は USBSS のクロックを入れ直してリンクを張り直す。
    メモリはそこで失われる。端末は SS を始める前につなぐ。
  - メモリは電源投入から短い間にホストと学習できないと SS をあきらめる（USB 2.0 に落ちる見込み）。nano の SS の口は VBUS が
    直結で USB 2.0 の線も切ってあるので、抜き挿し（または板ごと電源を切る）しか戻す手がない。usb.begin() を 0〜1 秒
    遅らせた短いスケッチではつながらず、相手用スケッチ（peer_ch32rv）では 3 回ともつながった。差はまだ分からない。
  - メモリを挿すとホストの nano がリセットされる（突入電流で 5 V が落ちる）。
  未確認: U1/U2/U3 からの復帰（LINK_TX_UX_EXIT で戻るか）、大きな読み書きと速さ、burst、割り込み・等時、ハブ、
  H417 同士。次は PPPS の USB3 ハブ（口ごとに VBUS を切れる）をホストとメモリの間に入れると、電源の順番を試験で
  決められる（上の「USB の試験の配線」の部品）。
  計画（2026-11-20）: A 見る手段と電源の順番（ホストは OEP の口の H417 にする: OEP の接続では HSE は切れない、測った。
  足跡を試験のスケッチ側の仕組みにして .noinit に置く。口ごとに VBUS を切れる USB3 ハブで相手の電源を後から入れ、学習の
  通る時間の幅を測る）→ B USB3 メモリ相手のバルクの読み書き・burst（BURST_MAX を上げる）・U1/U2/U3 の復帰・抜き挿しと
  warm reset → C H417 同士（リンク、usb-peer の各 case を SS で、割り込み、usb-ss-iso の相手で等時）→ D SS ハブ越し、
  UAS は BOT で動くことだけ、試験のハーネス（記録の usb.super_speed で usb-peer-host-* を SS で）。2026-11-20 の終わりに
  メモリは OEP 側の H417（640eb63c）の SS の口へ移した。この板は別電源で、メモリの電源を切れないので、挿したまま
  始めても SS で見えない（確認用のスケッチで RxDetect のまま）。
  → 2026-11-20 夜、SS を H417 同士の直結に戻した（ホストは OEP 側の 640eb63c、デバイスは A94B の相手用スケッチ）。
  usb-peer-host は列挙できず。ホストの足跡: 191 ms で U0・LMP（PORT_CFG_RES まで）の後、1 ms ほどで U0 と Recovery を
  何度も行き来して SS.Inactive、warm reset で約 87 ms ごとに繰り返す。ホストの de-emphasis（LINK_CFG[9:8]）を変えると:
  0x100（今の 3.5 dB）と 0x0 は Inactive に落ちる、0x200 と 0x300 は U0 を保ち、列挙・MSC の INQUIRY（CH32RV RAM disk）・
  容量・先頭ブロックの読み出しまで通る（64 ブロックの読み出しで STALL、未調査）。ただし Recovery が 1 ms に数回続く。
  デバイス側の de-emphasis（0x100 / 0x200 / 0x300）と、ホストが U1/U2 を受け入れるかどうかでは Recovery の数は変わらない
  （誤りによる Recovery）。PHY の設定は EVT のホストと同じ。メモリ相手ではホストに Recovery は無く、PC 相手ではデバイスに
  無いので、H417 同士の組み合わせの問題。→ 12-19: full swing の送信が相手の H417 の受信を飽和させていた（上の media の項、
  84262cde で両端 low swing）。次: 受信の等化（LINK_RX_EQ_EN と PHY の 0x03 / 0x0D / 0x15）を low swing の上で振る。
- [ ] **USB の試験の配線（2026-11-14 ユーザー: すぐには配線できない。USB のケーブルは入れ替えやすく、OEP の端子の線が高い）**。
  網羅の軸・相手の役割・3 台の H417 のつなぎ方の案は tests/TEST_PLAN.ja.md の「USB の網羅の軸」。要るもの:
  - H417 の 3 台目（A、LinkE で OEP に相乗り）。A の SS → USB3 の PPPS ハブ → C（6-1 の nano）の SS と USB3 メモリ（UAS）。
    A の FS → USB2 の PPPS ハブ → C の FS、Pico、LS の機器。B（6-2）の SS と FS は PC のハブのまま。
  - 部品: 外部給電の USB3 の PPPS ハブ（uhubctl で口ごとに切れるもの）、USB2 の PPPS ハブ（マルチ TT とシングル TT）、
    VBUS を切った A–A の USB3 ケーブル（nano と EVB の SS の口は Type-A で、1 番ピンは基板の VBUS に直結。両端の 5 V が
    ぶつかる）、USB3 メモリ（UAS 対応）、USB2 メモリ、LS のキーボードかマウス。
  - HS は V407 で（USBHS1 のホスト → マルチ TT のハブ → USBHS2 のデバイス・P4・Pico・LS）。H417 の HS は SWD と同じ線なので
    常駐しない。
- [ ] USB の試験の仕組み（配線の前にできる）:
  - 記録の usb に CH32RV の相手（`{to: ch32rv, port: <相手のアドレス>}`）。run_hardware が両方のスケッチを作り、相手を
    その台のプローブで書く（Pico の相手と同じ形）。2026-11-15: 記録（`controller` も）・place・run_hardware・相手の
    スケッチ 5 つ（usb_peer/*/peer_ch32rv）を入れた。ビルド（H417 の SS / FS、X035）と単体試験だけで、実機は配線待ち。
    相手のライブラリに無いもの（ホストの isochronous）の case は飛ばす（tests/peer/usb/README.ja.md）。ホストの NCM は
    2026-11-22 に入れた（usb-peer-net の CH32RV の相手も）。CH32RV が NCM のデバイスの相手（usb-peer-host-net）のスケッチも入れた（ビルドのみ）。
    2026-11-23: CH32RV の相手役は全 case にそろった（CH32RV_PEER_LACKS が空）。usb-peer-media のホスト役（PEER_MEDIA のビルド）は
    X035 などの 64 KB の石には入らない（RAM でもビデオの 2 枚のバッファを持てない）。その組では place が飛ばすようにするかは配線のときに決める。
    同じ OEP プローブの 2 つの口に DUT と相手を置いたときのモニター 2 つは未確認。
    2026-11-15: 相手の試作で見つかった穴を実装した。Pico・P4・PC が相手の回帰は V205・V407・H417 で 20 件通った（CH32RV どうしは配線待ち）。ホストの長い構成記述子（窓で読み直す）と
    切らない文字列、デバイスの MSC の複数 LUN と `setSense()`、HID の `enableOwnInterface()`。usb-peer-host-storage は
    CH32RV の相手でも流す。実機で最初に見るもの: 窓の読み直し（制御転送の途中のパケットを捨てる。USBFS・USBHS・USBSS の
    HCD で）、usb_contracts の 302 バイトの構成のインタフェースが全部クラスに付くこと、2 LUN の GET_MAX_LUN と
    lba 13 の 02/3A/00、host_input の 2 つ目の HID（ライブラリのキーボード）。
  - junit に controller・相手・ハブを残し、coverage の USB の項目をその軸で分ける（TST-01 の残りと同じ）。
  - PC の libusb のベンダーの試験（Python、pyusb）: ストリーム、等時の Mult・任意のパケット数、burst、0 長、STALL と
    CLEAR_FEATURE、サスペンドとリモートウェイクアップ、LPM / U1 / U2（sysfs）。B（6-2 の SS）で今すぐ流せる分から。
    2026-11-17: 等時の Mult は usb-ss-iso（tests/instrumented/usb/test_usb_ss_iso.py、スケッチ usb_ss_iso）を入れた
    （DCD は 1 間隔を 1 chain、記述子は superSpeedBurst()）。ビルドだけで、6-2 で未実行。
    2026-11-20: 同じスケッチにベンダーのバルクを足し、STALL と CLEAR_FEATURE（test_usb_vendor_halt）、ポートのリセット後の
    再通信（test_usb_vendor_after_reset）、パケットの前後・burst・0 長（test_usb_vendor_bulk_sizes: 1〜65536 バイトの往復、
    64 KiB は 10 ms）を入れ、H417 の SS で通った。残り: ストリーム、サスペンドとリモートウェイクアップ・LPM / U1 / U2
    （sysfs への書き込みに root が要る）。
  - デバイスの試験用のスケッチに、ストリーム・Mult・burst の窓・STALL を起こす命令を持つベンダーの機能を足す。
    → 2026-11-20: usb_ss_iso にベンダーのバルクと STALL の要求を足した（Mult は等時の代替設定）。残りはストリーム。
  - ハブの抜き差しを PPPS の口の電源で起こす道具（今の power の case の uhubctl を、相手の機器にも使う）。
    → 2026-11-20: usb-ss-iso::test_usb_vendor_after_unplug（DUT の親のハブの口を uhubctl で切り入れ、3 回とも SS で 4.7 秒で戻り
    往復が通る、H417）。ピアの機器（Pico・P4）の側は、今の配線ではハブを通らないので未。
- [x] L103 は今ベンチに無い（2026-11-18、ユーザー: 後日 OEP で配線し直す）。その間はビルドだけ。配線ができたら、今日のコアの
  変更（RTC のアラームの割り込みでの読み直し、休止、`Serial.baudRate()`）を selfsys・system で確かめる（ほかの 9 系列は通った）。
  → 12-20 閉じる: L103 は l103c8t6-pico（OEP）で台に戻った。12-18 の全台試験で selfsys の test_rtc・test_rtc_alarm と system が PASS（selfsys の
  test_adc_pads の失敗は ADC の校正の件で、12-19 に直してから selfsys は PASS）。
- [x] H417（6-2）の uart.formats の 115200 7O1 で、DUT が何も受けなかったことが 1 回（2026-11-17、core-20261116T223121Z-dc183e78。
  流し直しは通った）。2026-12-02 に h417qeu6-pico の uart を 2 回流して 2 回とも合格（WireSkein 全部 ok）。再現しない。 12-20 にも 3 回とも合格。
  12-20 に負荷で詰めた: 8 つの条件（9600・115200・1 Mbaud の 8N1、8E1・8O1・8N2・7E1・7O1）を 6 周、1 回の取り込みで続けて、
  受信 48 回すべて 16 バイトとハッシュが一致、WireSkein 289 件すべて ok（h417qeu6-pico と v006k8u6 の両方）。閉じる。
- [x] V407 と P4（ホスト）の usb-peer で、DUT の `end()` のあと P4 が「S3 DISCONNECTED」を出さないことが 3 回に 1 回
  （2026-11-17、core-20261116T225416Z-463912b5。P4 のログは「USB HOST: EP command error: ESP_ERR_INVALID_STATE」）。HID の既定を
  1 ms にした直後の回。EspUsbHost の切断の扱いか DUT か切り分ける。2026-11-18 に 3 回流して 3 回とも通った
  （core-20261117T230649Z-d1480d04、…231209Z-c23c13b9、…232050Z-0ad7806c）。再現しないので、次に出たら P4 と DUT の両方の
  ログを取る。
  2026-12-02 に 3 回中 1 回、別の形で落ちた（test_usb_peer_device の MIDI）: S3 は返ってきた音を「MIDI_SENT 1」より先に出す
  ことがあり、試験は MIDI_SENT を待つ間にその行を読み捨てて、次の待ちが時間切れになっていた（試験の誤り）。順を問わず両方を
  待つ形（device_peer.command_both・host_peer.host_both）にし、HIDV と、ホストの試験の MIDI も同じにした。直した後、V407 の
  usb-peer 3 回と usb-peer-host-classes 1 回が合格。切断の件はこの 6 回では出ていない。 12-20 に V407 の usb-peer を 3 回流して 3 回とも合格。
  12-20 に負荷で詰めた: `end()` + `begin()` の抜き差しを 60 回続けて、P4 の DISCONNECTED・CONNECTED と DUT の mount の増加が
  毎回そろった（本体の試験も合格）。閉じる。
- [ ] suspend・resume・リモートウェイクアップの試験をピアで作る（2026-11-17、ユーザー: 実転送以外の試験はすべてピア）。
  PC 相手の usb-power はやめた（power/control に root が要り、udev のルールが要った）。ホストの側は済んだ（2026-11-18）:
  CH32RVUsbHost に `suspend()` / `resume()` / `suspended()` / `onRemoteWakeup()`、HCD の portSuspend を USBFS（3 つの
  配置）・USBHS2・USBHS1 に足した。USBFS の resume の K は BASE_CTRL の SYS_CTRL 11（ホストモードで K を出す。01 は SE0）。
  SOF の再開だけ・低速の bit・GPIO では RP2040 が起きなかった（V205 で測った）。usb-peer-host-power が V205（USBFS と
  Pico）・V407（USBHS2 と P4）で通る。USBHS1（V30x）は RM の TX_BUS_SUSPEND / TX_BUS_RESUME の読みでビルドだけ
  （「software で 10 ms 上げる」の読みが推定）。残り: デバイスの側（DUT の CH32RVUsbDevice が眠らされる）は
  usb-peer-power の case にした（上の「進める順番」の 1。DUT は usb_contracts）。眠らせるピアは CH32RV（CH32RVUsbHost）しかない
  （Pico の TinyUSB と EspUsbHost にはホストの suspend が無い）ので、CH32RV どうしの対向の配線（TEST_PLAN「USB の網羅の軸」）を待つ。
  2026-11-18 に [EspUsbHost] / [EspUsbDevice] に確かめた: EspUsbHost は arduino-esp32 3.3.x（ESP-IDF 5.5.5）の公開 API に root port の
  suspend が無く、esp-usb 1.1 / 1.2（IDF 6 系、arduino-cli では差し替えられない）で可能になる。ユーザー: いまのところ EspUsb 側では
  対応しない。EspUsbDevice（デバイス）は suspended() / remoteWakeup() があり、usb-peer-host-power で使っている（コールバックは無い）。
- [ ] USBSS の等時 Mult>0（3a26cf6f）の usb-ss-iso: Mult 0・1・2（bMaxBurst 1）の IN と OUT の 6 つは H417 で通った
  （2026-11-17、core-20261117T113755Z-a6e137fd、どの間隔もそろった）ので、Mult>0 はハードで動く。48 パケットの代替設定は
  usbfs の ENOMEM（1 回 8 MiB）で、試験を 1 回 2 MiB に直した。残り: 同じ試験が通る回と全部落ちる回がある。落ちる回は
  最初の代替設定の切り替え（SET_INTERFACE）が "Other error" になり、以後の転送が status 1 / submit -1 で続けて落ちる
  （core-20261117T113920Z-40375c22）。通った回は直前のイメージが USB を使わないもの、落ちた回は USB を使うもの
  だった。DCD の SET_INTERFACE と等時のエンドポイントの開き直しを、再列挙の直後に追う（usbmon は root が要る）。
  → 2026-11-20: SET_INTERFACE の失敗は 3 回とも出なかった。代わりに IN の Mult>0（alt 2〜4）で、間隔の 2〜4 % が一部の
  パケットだけで来て落ちる（in[2] の部分 8〜58 / 512、errors 13〜144。in[1] は部分 0 で通る）。11-17 に通った版（7e9ccc6）の
  コアに今の試験で流しても、1 回目は in[2]・in[3] が通り、2 回目は in[2] の部分 14 で落ちたので、コードの退行ではなく回ごとの
  ばらつき（二分探索では決まらない）。DUT の in_submitted が間隔の数より少ない（505 / 512）ので、DUT が次の間隔を出しそびれて
  いる見込み。→ 同日、スケッチの iso に IN の完了の間隔と、完了から次の submit までの時間を足して測った: submit し直しは
  最長 3〜10 µs で間に合っている。部分の間隔の数（14〜16）と、完了の間隔が 1.5 間隔を超えた数（14〜16、最長 246〜424 µs）が
  そろうので、チェーンが 1 間隔で出切らずに次の間隔へまたがっている（ソフトの遅れではない。Mult 0 では起きない）。PC とは
  SS のハブ 2 段を通る。残り: usbmon（root）でホストが各間隔に何パケット求めたかを見る、ハブを通さない口で比べる（配線）。
  → 同日さらに、部分の間隔とその前後のパケットの頭（通し番号と何番目か）を記録して確かめた: 部分の間隔はどれも、前の間隔が
  ホストの誤り（status 1）で、その間隔に同じ番号の最初のバーストが入り、残りが次の間隔に来たもの（Mult が出されていない形
  ではない）。試験はこれを iso_in_spilled として部分から外した。外すと部分は 0。残るのはホストが見る転送の誤りそのもので、
  Mult 0 でも 800 間隔に 35〜149 と回ごとに大きく変わる（同時に別の台の試験でホストの USB が混んでいた回が多い）。次は
  usbmon（root）で誤りの種類を見る、ハブを通さない口で比べる（配線）。
  → 2026-11-21 usbmon（root は要らない。scratch の usbmon_iso.py で等時の記述子まで記録）: 誤りは IN だけの -71（EPROTO、
  xHCI のトランザクションの誤り。取り逃しの -18 ではない）で、間隔の 0〜2.4 %（alt 1: 0〜0.4 %、alt 2: 0.2〜1.2 %、alt 3:
  0.9〜2.4 %、alt 4: 2.4 %）。OUT は 2 回とも 0。-71 の間隔は短いか 0 で返る（部分の間隔の正体）。残り: ハブを通さない口で
  比べる（配線）。
  → 同日の夕方に V5F で HSE と HSI を交互に 2 回ずつ流すと、部分の間隔はどれも 0〜3（in[2] 0〜2 / 512）で、昼の 8〜15 より
  ずっと少なかった。時計の源ではなく、時間帯（ホストの負荷やハブの先の他の機器）で変わっている。
- [x] V205 の signals::test_timer_sync が「区間の端しだいで判定が変わる」で未判定になった（2026-11-20）。WireSkein が直した
  （区間の両端の、組を探す窓の中の相手のいない縁を数えない。wireskein aab7eb7、0.0.33 から）。0.0.33 が出たら上げて V205 の
  signals を流し直す。→ 12-20 に wireskein 0.1.2 で流し直し、test_timer_sync を含めて signals が PASS。
- [x] H417（h417qeu6-pico）に 9 本（PA4・PA5・PB0・PB1・PD15・PE9・PE11・PE13・PF8）を足して流した（2026-11-20）。
  - analog の test_dac・test_dac_both・test_adc_dual・test_adc_injected_dual が、値が揺れて落ちる（2〜7 %、2 回とも）。
    PA4 / PA5（DAC1 / DAC2）にプローブの線がついてから。DAC の出力バッファ（BOFF=0、有効）が線の容量を駆動して
    発振している見込み。確かめ方: 線の側のプローブの端子の設定（入力・プルなし）を確かめ、DAC を 1 つの値に止めて
    取り込みで波形を見る。直らない配線なら、DAC の自己試験は線の無い DAC の端子で、とする。
    → 12-20 に h417qeu6-pico の analog が PASS（5 件、test_dac・test_adc_dual などを含む）。
  - signals の test_complementary（break）: PA6 を TIM1_BKIN にして Low → High に戻した後、resume() で MOE が立たない
    （RESUME 0。BRKSTATE は latched 1・端子 1）。CH3N の PB1 に線がついて初めて走った組（TIM1 CH3 PE13 / CH3N PB1 /
    break PA6、route 1）。H417 の TIM1 には AUX の BK_SEL（BKIN1 / BKIN2 / 両方、DFSDM）があり、BKIN2 は PA5 / PE6 /
    PA12。次は失敗した状態で TIM1 の AUX・BDTR・INTFR を OEP で読み、BKIN が何を見ているかを決める。
    → 直した（2026-11-21）: resume() は効いていた（後で BDTR=9c00、MOE 1。AUX=0 で BKIN だけ）。MOE を書いた直後の読み返しが
    古い値で、resume() が 0 を返していた（H417 400 MHz、1 回読み直すと 1。break を保ったままだと 10 万回読んでも 0）。読み返しを
    最大 64 回に。h417qeu6-pico の test_complementary が通る。
  - periph の test_hsadc（PF8）: プローブの PWM の始まりの過渡（約 10 周期が別の duty）で落ちていた。PWM を区間の前に
    始めて通る（add84fc9）。プローブの側は [oep] に伝えた。
  - wire の 7 件は前からの「潰れたクロック」（外付けのプルアップの台で測り直す）。software-serial と spi は 1 回目だけ
    落ちた（spi は裏のフルテストと重なって取り込みが欠けた回も）。
    → 12-20: spi は 6-2 で contract を含めて通る（hw_cs は ch32rv の monitor の件で、修正版待ち）。software-serial は 2 回中 1 回 PASS。
    落ちた回は最初の `ssbegin` の返事が 3 秒の待ちより遅れて届いた（dut.log には SSBEGIN 1 がある）。そのとき、ハブ 3-3.3.3 の
    口 2 の低速の機器が列挙の失敗を続けていた（3 分で 752 行）。USB の列挙が 1 回 5 秒止まり、broker が 1 秒おきに出入りしていた
    （[ch32rv] の観察）。その機器を止めた後（下の V006 の項目）は 3 回とも PASS（1 回 47 秒 → 21 秒）。wire は別の項目で追うので閉じる。
- [ ] V208 はベンチから外し、今後も置かない（2026-11-20 ユーザー）。BLE は対応しない。ほかの周辺は V20x の V203C8T6（OEP）と
  V203RBT6（Ethernet、4-3）で見る。V208 だけのもので、実機で確かめられずビルドだけになるもの: (1) Clock Source の HSE
  （32 MHz の水晶から作る PLL、boards.txt の CH32V208.build.clock_hse_defines）、(2) variants/CH32V208 の型番ごと
  （CBU6・GBU6・RBT6・WBU6）の既定の端子。
- [x] **softspi の test_shift が、モードの判定だけで落ちる**（V103 は 11-21 の bc で 1 回、V006 は 11-22 に 3 回中 2 回）: バイトは
  全部正しく、WireSkein の判定が mode 0 ではなく 3（cpol 1）。shiftIn() は SCK の High の間に digitalRead() が入り、High と
  Low の長さが近いので、極性の決め方が揺れるとみる。shiftOut / shiftIn は delayMicroseconds() を使わない。試験の側で極性を
  固定して渡すか、[wireskein] に cpol の決め方を聞く。
  → 2026-11-25: V103 で再び（full-20261124-icf、LSBFIRST の区間、decoded_mode 0・cpol 1）。[wireskein] に report を添えて
  cpol の決め方を聞いた。→ [wireskein] が直した（CS が無いときは、最初の変化の前と最後の変化の後の SCK の水準がそろえば
  それを CPOL にする。Python と Rust の verify の両方）。この run を読み直して ok。次のリリースで上げて確かめる。
  → 2026-11-25: wireskein 0.0.38 を取り込んで softspi を 2 回: V103 は 2 回とも PASS（mode の NG は出ない）、V006 は 1 回目 PASS、
  2 回目に test_shift の LSBFIRST で「mosi None」（PD7 の縁 8 つは f0 fa c0 と合って見える。[wireskein] に run を送った）。
  → [wireskein] が直した（CS が無いとき、解析が外した名指しの線を標本の辺で直に読む）。両方の run を読み直して ok。次の
  リリースで上げて V006 の softspi を確かめる。
  → 2026-12-02: wireskein 0.1.1 で V006 の softspi が 3 回、X035（x035c8t6-pico）が 4 回合格（test_shift の判定は全部 ok）。
- [x] **全台の試験（2026-11-25、`--combo all` の 17 台、full-20261125-combo）**（12-19 の全台試験で置き換え。そこで残った失敗は「進める順番」の 5 と各項目で追う）: 387 PASS・12 FAIL。既知: L103 の ADC（selfsys・
  selfapi）、H417 6-2 の wire、X035+S3 の usb-peer-host-media、nanoCH32H417 の sd（test_sd_spi）。M030 の selfsys は試験の誤り
  （AWU の最初の休止は LSI を測る分だけ長い。最初に一度眠ってから測るように直し、508 ms → 200 ms で通った）。残り 6 件は
  流し直して通った（rr1126-*）: V006 periph と H417 selfcheck（書き込みの前で 300 秒の打ち切り）、X035+S3 usb-peer（S3 の MIDI が
  来ない）、X315 spi（test_spi_three_wire、250 kHz・プルダウンで receive() が c0000000）、H417 usb-ss-iso（抜き差しの後 ENODEV）。
  - [x] V006 signals::test_timer_pulse_in が `TPULSEIN -49`（timerPulseIn() が負の幅、流し直しでは通った）。**直した（2026-12-02）**:
    原因は桁あふれでなく読む順。開始の印を見てから値を読むまでに割り込みで遅れると、次のパルスの開始が上書きし、終わりは前の
    パルスのまま（負の幅）。終わりを読むのが遅れて次のパルスが始まっていると、古い開始のまま数パルス分の幅にもなった。毎回、
    最新の終わりと最新の開始を読み、開始が先なら幅、後なら次の終わりを待つ形にした。再現の手（V006 だけ、配線なし: PD4 を
    TIM1 の割り込みで 27 µs ごとに反転、tick の hook で 120 µs の空回り、scratchpad の tpi/PulseRace）: 前の作りは 58711 回中
    1701 回が範囲外（負 1650、135 µs など）、直した後は 2 回（17 µs）。反転の割り込みを少し重くすると 9 回（4・21 µs）に
    増えたので、試しの信号の側とみる（timerPulseIn が呼ぶたびに端子を入力にし、反転の割り込みが出力に戻すまで浮く）。V006 の signals が合格（WireSkein 全部 ok）。
- [ ] **モニターの mix（ユーザー、2026-11-25。仕様は調査の後で決める。名前は仮称、`auto` などを検討中）**
  - 決まったこと（2026-11-26、ユーザー）: WCH-Link ではモニターを開くときに再起動する（石ごとの副作用を気にしない）。郵便受け系は
    DMSeq → SDI → DMDATA の順に試す（DMDATA は安全に区別できれば残す。外すことも検討中）。WCH-Link の SDI は LinkE の転送を
    使わず、ch32rv が DATA0 を DMI で読む経路を既定にする（auto でなくても `source=sdi` の本来の経路。転送の経路は明示して選べる形で
    残す）。Link の SDI 転送の設定は勝手に変えず、無効と仮定する（RAM だけの設定で電源で消え、ch32rv も終わるときに切る。変える
    人はほとんどいない）。取り合いが分かれば警告と `monitor sdi off` の案内。→ [ch32rv] が作る（半日ほど）。
  - 区別の試験（本番の経路）: OEP（WeAct X035、プローブの sdi / dmdata / dmseq）で 3 つの各スケッチを 3 回ずつ、9 回とも正しい
    1 つだけが読めた。試しの間もスケッチは止まらない（正しい経路を閉じた後、DMSeq / DMDATA の出力が PC の返事を待つ間だけ遅く
    なる）。WCH-Link は ch32rv の転送無しの SDI ができてからやり直す（LinkE の転送で代用した回は参考: 9 回とも正しかったが、転送を
    有効にすると SDI 以外のスケッチで UART が止まったり、出所不明の文字が出たりした）。SDI と DMDATA は語の低 byte の bit 7 で
    分けられる（[ch32rv]）。
  - WCH-Link の本番の経路（2026-11-26、ch32rv 6da9dd6 リリース前: `--source sdi` が転送無しで DATA0 を DMI で読む、LinkE の転送は
    `sdi-forward`）: V307 LinkE で 3 つの各スケッチを 3 回ずつ DMSeq → SDI → DMDATA の順に試し、9 回とも正しい 1 つだけが読めた
    （12 行ずつ、化け無し）。違う経路では dmseq-no-console / sdi-no-console がはっきり出る（DMDATA は黙る）。試しの間もスケッチは
    止まらない。uart と sdi を同じ Link で同時に開いて、12 秒で両方 24 行ずつ届いた（転送では UART が止まっていた）。: IDE で source を選べないので、既定を「取れるものは一緒に
  取る」mix にしたい。受信はどこから来たか区別しなくてよく、送信は届く相手だけでよい。同じ仕組みで排他の組は、取れるほうを
  取る。利用者への推奨は UART か DMSeq だが、mix はできるだけ広く取る。
  - 組は 3 つ（[ch32rv]）: UART 系（OEP の fixture-uart、WCH-Link の CDC）、郵便受け系（SDI・DMDATA・DMSeq は Debug Module の
    DATA0/1 を使い、同時には 1 つ）、RTT（RAM のリング。poll のたびに hart を止める）。
  - LinkE の SDI の転送は Link の設定（`monitor sdi on`）で、有効にすると LinkE が DATA0 を約 30 µs ごとに読んで 0 を書き戻し、
    出力を UART と同じ CDC に流す。DMSeq / DMDATA の語を横取りし、CDC を読まずにいると溜まった SDI が UART の byte の代わりに
    届いた（LinkE 2.22）。mix では SDI の転送は切ったままにし、ch32rv が DATA0 を DMI で直接読んで SDI の書き方も解く。
  - OEP（実験、WeAct の X035F8U6 / oep-1451、常駐外）: monitor を 3 つ同時に開き、fixture-uart・dmseq・rtt が 15 秒で 30 回ずつ
    欠けずに届いた。送信も uart / dmseq の両方向で届いた。郵便受け系の仕組みを間違えて開くと黙るだけで target は止まらず、後から
    正しい仕組みで続きが読めた（順に試して見分けられる）。OEP の attach は target を止めず副作用が無い。RTT は ch32rv が host 側で
    riscv-dm の上で読む（OEP のファームには無い、要らない）。
  - WCH-Link（実験 2026-11-26、ユーザー: 壊しても再起動でよい）:
    - V307（LinkE 一体型、既定の 144 MHz）: uart（CDC）を開いたまま dmseq で attach しても、uart は化けずに続いた（37 行）。dmseq も
      同時に読めた（24 行）。attach のクロックの組み直しは、既定の設定と同じ先なので効かなかったとみる（別のクロックの項目は未）。
    - V103（Link 一体型）: ch32rv は attach で s1 が壊れることを知っていて、attach の後にスケッチを再起動する。uart では BOOT が出直し
      て数え直し、化けずに続いた。dmseq も再起動の直後から読めた。「attach してから再起動」はもう入っている。
    - デバッグの経路を 2 つ（dmseq と rtt）別のプロセスで同時に: 2 つ目は Link を取れず何も受けない。WCH-Link で両方を取るには、
      ch32rv の 1 つの monitor が同じ接続から両方を読む形にする必要がある。
    - LinkE の SDI の転送（`monitor sdi on`）を有効にすると、CDC には SDI の出力だけが届き、UART の出力は 1 行も届かない（UART の
      橋渡しが止まる）。切れば UART が戻る。なので WCH-Link の mix で SDI を取るなら、転送は切ったまま ch32rv が DATA0 を DMI で
      読んで SDI の書き方を解く形（今は無い）。
  - そのほか: 書き込んだイメージから使うコンソールを知る手（ELF のインスタンスの記号 `SerialSDI` などは LTO の後も残る。
    begin() の中の非 ALLOC の印 `.ch32rv.console` は使ったときだけ残り、flash / RAM は増えない）。mix を ch32rv で作るなら、
    今は 1 つの monitor で 1 つの stream なので、ブローカーへの流れを並べる形になる。
- [ ] **Arduino IDE 2 で Monitor Source が効かない（上流 arduino/arduino-ide#2988、2026-11-25 に出した）**: IDE は monitor の設定を
  全部 `pluggable-monitor-settings.json` に、メニューの値を含まない鍵で保存し、boards.txt の既定（メニュー）より優先する。
  画面で変えられない source も保存されるので、メニューを変えても再起動しても効かない（ユーザーが Windows の IDE で確かめた）。
  回避は docs/guide/debug-output.ja.md に書いた。モニターの `chip` は渡すのをやめた（同じ理由で、型番が残ると照合で開けなくなるため）。
  上流が直したら、回避の記述を外す。
- [ ] （旧）常設のベンチに、工場の ISP（USB）での書き込みを試す台が無い（2026-11-25、カバレッジの不足）: 常設の DUT の USB は、
  PC か相手（S3・P4・Pico・CH32RV）につながっていて、BOOT（X035 は PC17 を High）や NRST をプローブから操って ISP に入れる
  配線の台が無い。WeAct の X035F8U6（oep-1451 の先）は常設の外の一時的な機材で、ISP に入れる線も無い（[oep]、2026-11-25）。
  常設の機材でどう組むか（どの台の USB を PC に出し、BOOT / NRST をどの線で操るか）をユーザーと決める。V003 の USB の
  書き込み（UIAPduino の HID）は常設の v003f4u6-uia で流している。
- [x] **X035（x035c8t6-s3）の usb-peer-host-media が通らない**（2026-11-25、この組み合わせで初めて流した）: S3 が USB の
  機能（UAC / UVC）を出さず、DUT からは S3 の USB JTAG/serial（303a:1001）だけが見え、S3 の出力も 1 行も無い。esp32 4.0.0 /
  EspUsbDevice 3.4.0 でも、3.3.13 / 3.3.0 でも同じなので、依存の更新ではない。同じスケッチの P4 の profile（V407）は通る。
  S3 の側のスケッチが起動で止まっているかから見る（S3 の UART0 の出力が取れるか）。
  → 2026-12-02: 原因は 2 つ。(1) S3 のスケッチの device.begin() が ESP_ERR_INVALID_SIZE（S3 の口を開いてリセットして読んだ）:
  S3 の OTG の FIFO は 256 語（置けるのは 242）で、EP0・音声の IN・受けの FIFO と 512 バイトの映像で約 247 語。S3 だけ映像の
  パケットを 480 バイトにした（12.5 fps、試験は 10 以上）。(2) X035 の USBFS のホストはパケットが 64 バイトまで（RM、ハードの
  限界）で、FS の 48 kHz の音声の 98 バイトを開けない（audioInputStart() が TransferFailed）。DUT のスケッチに `hostpkt`
  （CH32RV_USB_HOST_MAX_PACKET）を足し、試験は流れのパケットが入らなければ理由を付けて skip する。X035+S3 は SKIP、
  V407+P4 は合格。
- [x] **tests/unit/network の DHCP の試験がまれに落ちる**（2026-11-25）: 単体試験の全体の実行で test_dhcp_client が 1 回、
  test_dhcp_server が 1 回（別の実行）。どちらも全体の出力の末尾しか残しておらず、どの確認が落ちたかは分からない。その後、
  ベンチの試験で負荷がかかる中で dhcpc / dhcps を 12 回ずつ（scratch の dhcp_loop.py: 一度だけビルドして net_driver を
  繰り返す）、単独の pytest で 2 回流して、一度も落ちない。次に落ちたら、pytest の出力を全部残して、落ちた項目と
  sketch_output を見る。
  → 12-19: 一度ビルドして dhcpc / dhcps を 8 並列で繰り返すと再現した（200 回中 8 回、ほぼ ping）。落ちた回は返事が番号順に
  途中まで届き、残りは ping が終わった後だった（リンクの捨てた数 0、DUT の送ったフレームの数は成功した回と同じ）。iputils の
  ping は返事が 1 つ来ると -W を使わず、最後の送信から RTT の 2 倍しか待たないので、DUT が一瞬止まると末尾を落とす。-w 10
  （50 個そろうか期限まで）にした。同じ回の udp_echo の 0/300 は、0.5 秒より遅れた返事がソケットに残り、以後 1 つ前の返事と
  比べていたため。一致するまで古い返事を読み捨てるようにした。直した後は 240 回で ping・udp_echo は 0 回。
  残り: tcp_host_to_sketch が約 970 回中 3 回（どれも dhcpc）、「DISCARD」を 120 秒待って切れた。スケッチは DISCARD を出さず、
  ホストの ss -a に接続が TIME-WAIT も含めて残っていない（DUT からの RST とみられる）。試験のスケッチを 2 つ直した: echo は
  `if (!c) continue;`（bool は connected()）で相手が閉じた接続を手放さず、CLOSE_WAIT が溜まって lwIP が後の試験で枠のために
  殺していた（ERR_ABRT が 1 回あたり約 3.4 件 → 0）。discard は「接続を持っているか」を `!discardClient` で見ていて、読み終えた後に
  FIN だけが別の口の pump で届くと、DISCARD を出さずに次の accept() に置き換えていた。直した版と計測入りの版で 1400 回は一度も
  止まらなかった（計測では置き換えの場面も起きず、ERR_ABRT は毎回 discard の後）。止まった回の裏付け: ホスト→DUT のフレームの
  数（1279〜1281）は正常な回の discard の後（1273）に 120 秒の待ちの数件を足した数で、データと FIN は全部届いていた。ss に
  TIME-WAIT が無いのは、Linux の TIME-WAIT が 60 秒で、ss を取ったのが 120 秒後だから。DUT が DISCARD を出さずに閉じる経路は
  前の書き方の置き換えだけで、直した版はそこを塞いだ。次に止まったら駆動部が ss とリンクの数を残す。
- [x] **V006 の softspi::test_spi_peripheral で 1 ビット違う**（2026-11-25、softspi-ws038-2）: mode 0 MSBFIRST で、プローブが
  読んだのが a05a7979、DUT に渡したのが a05af979（4 バイト目の最上位ビットが 0）。1 回目は通った。前に同じ形の記録は無い。
  再発したら、取り込みでその SCK の縁と MOSI を見る。
  → 2026-11-25 再発（softspi-ws039-2、wireskein 0.0.39 で 3 回中 1 回）: mode 0 LSBFIRST で 0ab1b6aa が 0ab1b7aa。2 回とも
  「4 バイト目の、最初に送るビット」（MSBFIRST の bit 7、LSBFIRST の bit 0）が違う。バイトの境目の最初のビットで、MOSI が
  SCK の縁に近すぎる（セットアップの時間が足りない）疑い。取り込みでその縁の前後の MOSI と SCK の間隔を測る。
  softspi の test_shift（mode・MOSI の読み）は 0.0.39 で 3 回とも ok、V103 の softspi は 3 回とも PASS。
  → 2026-12-02 に softspi-ws039-2 の取り込みで測った（SCK PC2・MISO PC0・MOSI PD7・CS PB4、40 MHz、mode 0 LSBFIRST の区間）:
  ふつうのバイトの境目は、MISO が SCK の立ち上がりの 3.3〜3.6 µs 前に変わる（50 kHz の半周期 10 µs のうち、DUT の境目の処理が
  約 6.5 µs: follow() から戻り、試験の transfer() の呼び出しを経て次の最初のビットを出すまで）。落ちた境目（b1 の最後の 1 から
  b6 の最初の 0）は、MISO が立ち上がりの 0.62 µs 後に変わっていた（最後の立ち下がりから約 21 µs、ふつうより約 14 µs 遅い）。
  割り込み 1 回の分（ベンチのコンソールの SysTick の見回りは、host が読む間 1 回 26 µs）が境目に入ったとみる。1 バイトずつの
  transfer() では避けられない（境目の処理の間はスケッチのコード）。直し方の候補: peripheral の transfer(buf, n) を、次のバイトの
  最初のビットを前のバイトの最後の立ち下がりの直後に出す形にする（境目もバイトの中と同じ余裕になる）、境目の処理を短くする、
  README に「1 バイトずつでは、半周期から約 6.5 µs と割り込みの長さを引いた余裕しか無い」と書く。試験をどちらで呼ぶかは要検討。
  → 2026-12-02: transfer(buf, n) を続けて追う形にし（SoftSPI::follow_block）、README に余裕を書き、試験は両方の形を流す。
  V006 の spi・softspi が合格（WireSkein 48 件すべて ok）。1 バイトずつの形は割り込み次第で今後も起こりうる（API の性質）。
  → 2026-12-02: X035 では 1 バイトずつの形が 50 kHz で 2 回中 1 回、2 バイト目の最初のビットで落ちた（境目の余裕は約 0.2 µs）。
  試験は SoftSPI の 1 バイトずつの形を 10 kHz（SOFT_BYTEWISE_HZ）で確かめ、transfer(buf, n) は 50 kHz のまま。X035 で 3 回、
  V006 で 1 回合格（WireSkein 全部 ok）。
- [ ] **USBSS の IN の流れで、まれに 1〜9 パケット（1 KB 単位）が化ける**（2026-11-22、上の測定の途中で見えた）: Vendor の
  writeDirect() で 32 KB を続けて送り、PC の libusb の非同期 8 本で読むと、5 秒（約 7 万ブロック）の回のうち、化けたブロックが
  0〜2 個出る回がある。共有 SRAM（ヒープ）のバッファでも DTCM のバッファでも出て、出ない日（10 回ずつ 0）もある。化けは
  パケットの境目から 256〜3072 語。もう 1 つ: PC 側が転送を取り消した直後に、DCD の IN が終わらないまま止まった（done が
  増えず out=1、ループは動く）ことが 1 回。どちらも配置とは関係が見えない。PC 側の取り消しで再現するかから調べる。
  scratch の ssdtcm（スケッチと host.py）。
  → 2026-11-25: 原因が分かった。リンクの誤りで再送されたパケットを、コントローラーが 384 バイト（ときどき 416）先から読み
  直す。既定の先読み（USB_CONTROL の DMA_MODE=0）では、同じ chain の残り（16 パケットのうち再送の位置から最後まで）も
  ずれる。DMA_MODE=1 では再送の 1 パケットだけになるが、IN は 407 → 350〜380 MB/s。ブロック n の語 k を n×8192+k にした
  32 KB の writeDirect() を libusb の非同期 8 本で読んで照合（scratch の ssbulk）。化けたブロックは de-emphasis 6 dB で
  45 万に 1、3.5 dB で 47 万に 24（訓練ごと 0〜15）。「出ない日」はリンクの誤りが少ない訓練だった。ドライバでは検出も
  直しもできないので docs/guide/usb.ja.md にハードの不具合として書いた。残り: WCH には NLP の報告に返事が来たら追加で知らせる（12-18 ユーザー。結論はハードの不具合のまま、ドライバでは回避できない）、
  bMaxBurst 0（1 パケットのバースト）で消えるかは未確認（速さは大きく落ちる見込み）。
- [x] **サイズと速さの確認（2026-11-22）**:
  2026-11-22 サイズの確認（v0.9.0 と今、同じ道具、V003・X035・V203・V307・H417 × 7 本）: 変わったのは X035 の Serial を
  使うスケッチの +48 B（送信を割り込みに戻した分）だけ。11-12 の版とは SystemInit の +8〜14 B（f88f34e3、正しさの修正）。
  ch32rv_div.S を関数ごとのセクションにして、V00x で割り算を使うスケッチが 116〜124 B 減った（V003 の Serial の hello
  2148 → 2024 B、735145bd）。候補: X035 の digitalWrite() は 54 サイクル（V205 は 11）。毎回の RCC のクロックの読み書きと
  PWM の確認、フラッシュの待ち 2 の命令の取り込み。速さが要る用途が出たら、clock enable を pinMode() 側に寄せるかを測る。
  → 2026-11-22 に部品ごとに測った（X035C8T6 48 MHz、scratch の dwparts、1 回あたりのサイクル、ループ込み）: 54 は端子が定数で
  LTO が展開した形の値で、関数として呼ぶ普通の形は 134。石の側は GPIO の BSHR / BCR の書き込み 1 回 約 4、RCC の読み 約 4、
  読み書き 約 7 で、残りは命令の取り込み（48 MHz でフラッシュの待ちは 3、CH32X035RM 20.3.1。キャッシュ無し。命令 1 つ
  約 5 サイクル）。案と値: (a) 今のまま 134。(b) RCC の読み書きを外す（起動時に全ポートのクロックを入れる形）118。
  (c) digitalWrite() を CH32RV_RAMFUNC で RAM に 60（RAM +160 B）。(d) (b)+(c) 54。命令の数を詰めても数 % で、効くのは
  RAM に置くことだけ。X035 は RAM 20 KB で 160 B は 0.8 %。V003 の 2 KB には重い。採るかはユーザーと決める（系列ごとに
  待ちの数と RAM で分けるか、全系列でやらないか）。
  → 2026-11-22 ユーザー: digitalWrite() は RAM に置かない。置くなら別の関数を用意して、それを使ったときだけ。今は不要。
  → 2026-11-22 やり直し: 上の「v0.9.0 と今」は、ライブラリの例が sketch.yaml の 0.9.0 の profile でビルドされていて（`--fqbn` より
  sketch.yaml が勝つ）、例の行は両方 0.9.0 だった。sketch.yaml を外して組み直した（23.1.6-1、5 系列 × 7 本、scratch の tccmp.sh）:
  V003 は -84〜-124 B（割り算の分割）、X035 は +48 B（Serial の送信の割り込み）、H417 は +64 B 前後と .data -4 B（V5F の DTCM の
  配置で、写す・消すループが 1 つずつ増えた）、V203 / V307 の AnalogRead -88 / -92 B、I2CScanner は V203 / V307 +32 B・X035 +80 B・
  H417 +116 B。23.1.5-3 と 23.1.6-1 は、同じ 35 本で .bin がバイトまで同じ。
  → 2026-12-02: 判断（digitalWrite() は RAM に置かない）と比べ直しが済んだので閉じる。I2CScanner は今の版で V203 が
  6300 / 376 B（v0.9.0 は 7436 / 560、同じ 23.1.6-2 で組み直した）で、11-22 の増え方はその後になくなっている。
- [x] V006 の uart::test_uart_formats の 1 Mbaud 8N1 で、DUT が 1 バイトも受けなかったことが 1 回（2026-11-21、
  rerun-20261121-oep060、oep-client-python 0.0.60 に上げた直後）。続けて 2 回流すと通る。2026-12-02 に 3 回流して 3 回とも合格
  （WireSkein 全部 ok、SysTick を一番遅いレベルにした後）。再現しないので、次に出たら記録を残す。 12-20 にも 3 回とも合格（12-19 の全台試験の FAIL は別の形、受信エラーの試験の誤りで直した）。
  12-20 に負荷で詰めた: 8 つの条件（9600・115200・1 Mbaud の 8N1、8E1・8O1・8N2・7E1・7O1）を 6 周、1 回の取り込みで続けて、
  受信 48 回すべて 16 バイトとハッシュが一致、WireSkein 289 件すべて ok（h417qeu6-pico と v006k8u6 の両方）。閉じる。
- [x] X035 の softspi が 5 回中 2 回、1 ビット化ける（2026-11-20、PA13 の線を足した日）: shiftOut / shiftIn の LSBFIRST が
  モード 3 と読まれた、SPI のモード 2 LSBFIRST で 1 ビット違い。残り 3 回は通った。線を足す前の頻度と比べる。
  → 2026-11-21: 3 回流して 3 回とも通った。→ 2026-12-02: 4 回中 1 回落ちたのは peripheral の 1 バイトずつの形（上の項目、試験を
  直した）。直した後 3 回とも合格。
- [x] V205 の usb-peer-host-input が 3 回に 1 回、Pico の答えが「PD KEY 0」で落ちる（2026-11-15、core-20261114T151528Z-87219abd。
  流し直し 2 回は通った）。どの手順の何を待っているかを見て、DUT と Pico のどちらかを切り分ける。2026-11-18 にログを
  読んだ: キー 47 の押下は DUT に届き、離した報告を Pico が 2 秒送れなかった（DUT のホストが割り込み IN を取りに来ない）。
  直前に LED の SET_REPORT。同じ日に 3 回流して 3 回とも通った（core-20261117T235358Z-cc0546ec ほか 2 つ、USBFS の HCD の
  suspend の変更の後）。次に出たら DUT の割り込み IN の再開を追う。2026-12-02 にも 3 回とも合格。 12-20 に 6 回続けて合格（ch32rv 0.64.0）。
  12-20 に負荷で詰めた: LED の SET_REPORT（Caps Lock の入れ切り）・キー 4 と 47・ゲームパッドを 150 周（SET_REPORT 300 回、
  報告 450 回）続けて止まらず、本体の試験も合格。同じ日に `setKeyboardLeds()` が LED の無い NKRO（ID 4）にも SET_REPORT を
  送っていたのを直した（直前の SET_REPORT はこれ。Pico は受けるので落ちる原因ではなかった）。閉じる。
- [ ] USB の未実装（docs/reference/unimplemented.ja.md の 6・7 章）のうち、試験の相手に要るもの: デバイスの LS（FS の DCD の低速）、
  USBSS デバイスのストリーム（Mult>0 は 2026-11-17 に実装、ビルドのみ）、LPM（L1）。V103 と第 1 世代 USBHS のホスト、HS ハブの先の split、H41x の USBHS の
  ホストは 2026-11-17 に実装した（ビルドのみ）。配線待ち: V103 の USB の口 → Pico、V307 の USBHS（HSE の板）→ P4、V407 の
  USBHS1 → USB2 の PPPS ハブ（マルチ TT とシングル TT）→ Pico・P4（記録の `hub`）、H417 の USBHS → P4（SWD が外れるので
  単発、起動待ちのイメージで）。表は tests/TEST_PLAN.ja.md の「ホストのコントローラーの配線待ち」。
- [x] **H417 の V5F で、分岐予測の NLP（corecfgr bit 15）が 32 ビット命令の上半分を 16 ビットのジャンプと読んで飛ぶ（12-17）**:
  usb-classes が h417qeu6-pico で落ちる（変更前のコアは MSC のファイルの段で止まり、転送を 32 ビットにした版は起動直後に落ちる）。
  仕組み: USART の割り込み処理 0x200a81a8 の探索ループを抜けた直後、0x200a81d0 の `addi a1,a1,0x2b8`（0x2b858593）の上半分 0x2b85 を
  0x81d2 から始まる `c.jal +0x570` と読み、0x200a8742（printNumber の中）へ実行が移る。ra は書かれず、後段でも取り消されない。
  printNumber の後始末が古い値を ra にして ret で .bss へ飛ぶ。そこを同じ値を作る `auipc a1,0x1d; addi a1,a1,0xec`（上半分 0x0ec5）に
  書き換えるだけで PASS 相当（落ちずに USB の処理を回す）。飛び先は上半分の値で決まり、printNumber の中身を変えても同じ所へ飛ぶ。
  引き金は割り込まれた側の Print::write のループで、16 バイト行の 2 バイト目（0x86d2）にある `c.jalr a2`。NLP がその「行の 2 バイト目で
  飛ぶ」記録を、ハッシュしたアドレスで別の行（0x81d0）にも当て、命令の境目を見ずにそこの 2 バイトを解読する。scratch の再現
  （nlp/genreal.py、NlpVar）: 同じページの位置関係（割り込み処理 0x1a8・ループ 0x6b8）で約 99.99 % の割り込みが誤って飛ぶ。両方を
  0x80・0x800 ずらしても起きる。片方だけ（0x2 / 0x80 / 0x100〜0x400、別ページの同じ位置）ずらすと 0。`c.jalr` を行の 0 バイト目から
  始まる 4 バイトの `jalr` にすると 0。命令の並びと位置だけ（教える側なし）、教える側だけ（下位 12 ビット一致の `ret`／各種の分岐）では 0。
  I-cache（切る・SRAM 領域から外す）、GHR（bit 14）、入れ子を止める（INTSYSCR）は効かない。Outliner を切って通るのは配置が変わるため。
  直し方の候補（NLP は切らない、ユーザー 12-17）: V5F を圧縮命令なし（C・Zca・Zcf・XW を外す）で作る。全命令が 4 バイト境界に並ぶので、
  NLP の記録は常に本物の命令の頭を指す。アプリとコアだけ外した試作（clang の target-feature、ランタイムと crt0 の 16 ビット 262 個は残る）で、
  usb-classes の実機試験 PASS（NLP あり）。CoreMark（400 MHz）: 今 1,335 回/秒、NLP を切ると 1,030（−23 %）、圧縮命令なしで NLP あり
  1,273（−4.7 %）。コードは約 3 割増え（usb-classes 46,736 → 59,992 バイト、CoreMark 6,628 → 8,804）。穴を残さないには、ch32rv-toolchain に
  圧縮命令なしの V5F 用ランタイム（multilib）、boards.txt で V5F の選択だけ -march から c を外す（V3F はそのまま）、.S も同じ -march。
  H415 / H416 の V5F も同じ。WCH にはユーザーがメールで知らせた（12-18、再現キットは work/v5f-nlp-repro、EVT + 普通の GCC）。返事が来るかは分からない。
  12-17: ツール → V5F Branch Erratum（`v5ferratum`）を入れた。既定 `noc`、`nlpoff`（corecfgr 0x123733E0）、`none`（何もしない）。
  12-18: ch32rv-toolchain 23.1.8-1 の rv32imaf/ilp32f で、noc は V5F の -march から C と XW を外す形にした（crt0 のベクタ表の
  `.option rvc` も push / pop に）。usb-classes と CoreMark の ELF で 16 ビット命令 0。h417qeu6-pico: usb-classes は noc / nlpoff が
  PASS、none が FAIL、usb は 3 つとも PASS。CoreMark 1,272.0 / 1,052.8 / 1,335.3 回/秒。残り: WCH の返事（ユーザーが報告）。
  NLP の衝突の条件（ハッシュの式）を詰める実験は見送り（12-18）: 分かっても圧縮命令ありで危ない並びを避けるにはツールチェーンでの
  配置後の修正が要り、割り込みやタイミングの条件も残るので、仕組みで起きない noc に代わらない。WCH から条件や回避が来たら見直す。
  LA V2 の OEP ファーム（noc、96,196 B）を [oep] が 16×200 MS/s で測り直した: 6 秒 × 5 回のうち 2〜5 回目は欠落 0（約 399 MB/s）、
  1 回目だけ 4 回（計 0.79 %、最大約 41 ms。直前に CDC から describe を読んだ後、原因は未調査）。
  返事で NLP の条件（ハッシュの式など）が分かれば、既定を見直す。
  → 12-20 に閉じる: 対策（V5F Branch Erratum の既定 noc、ツールチェーン 23.1.8-1 で 16 ビット命令 0）が入り、usb-classes・usb が
  通っている。WCH から条件や回避の返事が来たら、新しい項目で既定を見直す。
- [x] **H41x の V5F で、ITCM に置くコードを明示できるようにする（12-18 ユーザー）**: 明示の印は前からある `CH32RV_RAMFUNC`
  （.highcode）。v5f/sections_loadcode.ld は最初の版から .text* を先に置いていて、ITCM が溢れると印付きが真っ先に共有 SRAM へ
  回っていた（文書の「先頭に優先」と逆）。12-18: .highcode を ITCM の先頭にし、入りきらなければリンクのエラー（ユーザー: 印を付けた
  ものだけ保証してはみ出したらエラー、ほかは保証しない・警告も要らない）。MutualTlsClient に印付きの関数を足して ITCM 0x200a025c
  （直す前は共有 SRAM）、160 KB の印付きはエラー。参考: MutualTlsClient の共有 SRAM に回るコードは noc で 90 KB（圧縮命令ありで 35 KB）。
  利用者向けの印は CH32RV_RAMFUNC だけでよい（12-18）。コアの共通コード（USB など）に付けるのは、大きいスケッチで遅くなる例を
  測ってから。付けるなら V5F のときだけ CH32RV_RAMFUNC になるコア内部の 1 行のマクロで、公開しない（ほかの系列で RAM を食うため）。
- [x] UHSIF 200 MS/s を PC へ流す余裕を広げる。V5F の試作では 120 秒で崩れ 11 か所、ITCM に置いた既定の形では 30 秒で
  91 か所（USB は 407 MB/s まで、必要 400 MB/s）。USB の割り込みと送り出しの処理の置き場所、リングの深さ、ITCM に入れる順番。
  12-17 に LA V2 で測り直した生の bulk IN は 400〜404 MB/s（64 / 128 KB の転送を完了の割り込みから続けて出す形、UHSIF を
  200 MS/s で同時に動かしても同じ）。16 本の 200 MS/s は余裕が 1 % 以下で、長く欠落 0 は望めない。OEP の形では送り出しを
  2 本積むと 367 MB/s（上の WeAct LA V2 の項）。
  12-17: 転送の大きさで上限が決まる。16 KB は 156〜176 MB/s、64 KB はおおむね 361〜384、192 KB 以上は 406〜415 MB/s（UHSIF を
  同時に動かしても同じ）。コアが writeDirect を 1 本で出すようになり、OEP の形でも 6 秒の欠落 0 になった（上の LA V2 の項）。
  長い取り込み（30 秒以上）はスプールが tmpfs に入らないので、ディスクのスプールで測り直す。
  12-20 済（コアとプローブの側）: [oep] が LA V2 の 16×200 を wireskein 36010007 で測った（欠落だけ数える --keep losses と
  ディスク保存）。30 秒は 2 回とも欠落 0。120 秒は 1 回目が欠落 14 回（合計 311.6 ms、4 か所に固まる）で、そのときホストの USB の
  戻りが最大 313 ms 止まっていた（プローブ側は送る場所がないだけ）。2 回目は 20.7 s 付近で 8 回のあと 63 秒で usbfs のメモリ
  上限（ホスト全体 16 MiB）の取り合いで書き込みが ENOMEM。欠落はホストの USB が止まる回だけで、プローブのリング（228480 B、
  約 0.57 ms 分）は余裕の範囲で動く。30 秒より長く欠落なしで流せるかはホスト（他の USB、xHCI、usbfs の上限）と wireskein の側で
  決まり、wireskein の直しは [oep] が [wireskein] に頼んだ。
- [ ] H417 の HSADC（高速 ADC）を常駐ベンチで試す配線を足す（2026-11-14 ユーザー、あとで）。試験は periph の hs-adc（VDDIO の
  PF8〜PF10 に、プローブのラベル付きの線が要る。PC0〜PC3 は VIO18 なので使わない）。
- [ ] 常駐ベンチに USB PD の配線を足す（2026-11-14 ユーザー）。CH32RV のボード 2 台の CC の線どうしと GND をつなぐ（または両方の
  USB-C を C-to-C でつなぐ。そのときは VBUS もつながるので、ソース側が 5 V を出さない作りにする）。組み合わせは確認の薄い系列から
  （V205 PA0 / PA1、H417 PB3 / PB4、L103 PB6 / PB7、X035 PC14 / PC15 など）、ユーザーと決める。今は pd の記録を持つ台が無く、
  シンクを実機で確かめたのは X035（充電器）だけ。
- [ ] 上の配線ができたら、USB PD を CH32RV のボード同士で確かめる試験（ユーザー: ボード同士がいちばん良い）。片方を
  USBPDSource（VBUS の切り替えは何もしない形でよい）、もう片方をシンクにして、交渉（Source_Capabilities → Request →
  Accept → PS_RDY）を両側から見る pd-peer の case と、相手の口を書く記録の欄を足す。
- [ ] （優先度低、2026-11-14 ユーザー）UHSIF のスレーブのモード（外のマスターがクロックを出す形。WCH の FPGA 型・SoC 型）。
  レジスタは非公開だが、`libUHSIF.a` の中身は大部分が表（`UhsifTransition_Slave_FPGA` / `_Slave_SOC`、`UhsifWavedata_Slave_*`、
  `UhsifRegValue`）なので、取り出して docs/dev/h417-uhsif.ja.md の読み方で解読できる見込み。未確認は外部クロックの設定（w1 の
  21:14、RCC のクロック源）と出力の向き。実機で確かめるには外からクロックとデータを出すマスターが要り、6-2 のプローブの線は
  UHSIF の端子（VIO18 の PD / PE）にほとんど届いていない。今は文書で未対応と書いている。
- [x] H41x の HSEM・IPC の公開 API と V3F の周辺（2026-11-17、ビルドのみ）: `CH32RV.hsem*()` / `ipc*()`（ch32rv_multicore.h）、
  V3F の関数は割り込み有効、共有レジスタ（RCC・ポートの設定・AFIO・EXTI）はコアのロック（HSEM 31）、例 DualCoreMessages。
  実機: selfapi の test_cores_hsem・test_cores_ipc・test_cores_v3f_serial を H417（CPU Core = V5F と V3F）で。HSEM の 1 ステップの
  ロックの読みの値（RM は 0、EVT は LOCK | CID）を test_cores_hsem の raw で記録する。→ 2026-11-20 に h417qeu6-pico で、
  V5F の版は 4 件（hsem・heap・ipc・v3f_serial）、V3F の版は hsem・ipc が通った（V3F の版の heap と v3f_serial は対象外）。raw は
  どちらも 00000000（RM の読み）。IPC の往復は 4.75 µs。残り: V3F を外から止める仕組み、CPU Core = V3F のときに V5F を 2 つ目のコアにする形（今は眠ったままで IPC は false）。
  → 2026-11-22 V3F を外から止める仕組みを調べた: RM（CH32H417RM V1.8 の RCC・PFIC・CPU の章）にも EVT（EXAM の全例）にも、
  片方のコアだけをリセットする・止める手段は無い（チップ全体のリセットだけ）。止めるなら協調型だけ: V5F が IPC の割り込みを
  V3F に送り、V3F の IPC の処理がスタックを捨てて待ちに戻る（V3F が割り込みを切っていると効かない。V3F が持っている HSEM と
  コアのロックは手放させる必要がある）。arduino-pico の idleOtherCore()（相手を RAM の中で待たせる一時停止）の形もある。
  どの形にするか（止める・一時停止・作らない）はユーザーと決める。
  → 2026-11-22 ユーザー: 今は作らない（必要が出たら作る）。arduino-pico の idleOtherCore() が要るのはフラッシュの書き換えのためで、
  H41x は RAM から動くので当たらない。残る場面は loop1() が動いている間の deepSleep()（Stop は 2 つのコアがそろって入らないと
  効かない）で、実機の振る舞いを見て、文書に「loop1() を待ちに戻してから眠る」と書く。
  → 済み: 11-22 に実機で見て（V3F が loop1() にいる間はストップに入らず、1.5 秒の休止で millis() が 2888 ms 進んだのを RTC で
  補正）、CH32RV の README に「V3F の関数を戻してから眠る」と書いた。V3F が主のときの V5F の 2 つ目のコアは 4.7 で追う。
- [ ] BOOT 域のブートローダー（DFU）から起動したときに V5F が動くことを実機で確かめる（入口は 0x08000400 で渡している）。
- [ ] 低消費電力（lightSleep / deepSleep）、`CH32RV.restart()`、WDT、フラッシュへの書き込み（CH32RV_FLASH_STORE、DFU）を
  V5F で確かめる。2026-11-13: restart()・WDT と CH32RV_FLASH_STORE（flash）は V5F で PASS。2026-11-14: lightSleep()・deepSleep() は
  それまで H41x では未対応を返していた（selfsys は skip）。RTC（F1 型。BDCTLR は 0x24 でビットの位置が違い、BKP のデータ
  レジスタが無いので RAM に置く）とストップ（V3F も待機中はストップ）を入れ、nano で V5F・V3F とも selfsys（RTC、200 ms の
  lightSleep）が通り、2.5 秒の lightSleep で石がストップに入ってクロックを立て直すこと、deepSleep のあとタイマーの起床で
  再起動することを確かめた。残りは端子での起床（system の case、6-2）と DFU。→ 端子での起床は、h417qeu6-pico の system::test_sleep
  （V5F）の「lightSleep pin」が 2026-11-18 に通っていた（core-20261118T004906Z-41e5c45d、プローブが PD4 を動かして起床）。
  残りは DFU（BOOT 域のブートローダーは USB 2.0 の口で、この台の USB は SS の線だけ: 配線待ち）。

## Clang だけにする（2026-11-12 に方針を決めた）

GCC を外し、ch32rv-toolchain（clang と lld、picolibc、compiler-rt、libc++、GDB）だけにする。中間の状態（両方を選べる、
裏で GCC を使う）は作らない。部品を ch32rv-toolchain で先に作り、揃ったらコアを一気に切り替える。選んだときに測ったことは
docs/dev/toolchain.ja.md。

- [ ] I2C の FREQ の範囲は 4〜60 MHz（全系列のリファレンスマニュアル。V00x / M030 は 8〜48）。F1 型（V20x / V30x、L103 / M103、V103）と V205・V407 / V467 は、CPU Clock の項目ごとに APB1 を分周して 60 MHz 以下にした（2026-11-12）。タイマーは自分のバスのクロックで数える（`ch32rv_timer_clock_hz()`）。X315・H417・M030 はペリフェラルのバスを分周できない（I2C が HCLK で動く: 240 / 100 / 72 MHz）ので、H417 の EVT と同じく FREQ を上限（60、M030 は 48）で頭打ちにした。X315 / M030 の EVT は HCLK の MHz をそのまま書いて欄からはみ出させている。この 3 系列で I2C が実際に通信できるかは、相手をつないで確かめる。63 MHz を超える APB1 で I2C を実機で試したことはまだない。→ 2026-11-20 に見直し: H417（I2C が HCLK 100 MHz、FREQ 60 で頭打ち）は、h417qeu6-pico の wire で test_wire_output_only・10bit・general_call・slave が通る（2026-11-18 の結果）ので、通信はできる。落ちる 7 件は上の「潰れたクロック」（外付けのプルアップの台で測り直す）。X315・M030 はベンチの線が無い。→ 12-20: h417qeu6-pico の wire が 11 PASS・1 SKIP（wireskein 0.1.3）で、落ちていた件も通る。H417 は確認済み。残りは線の無い X315・M030。
- [ ] L103 / M103・V205 の lightSleep() は停止モード 1（LPDS=0）で入る（2026-11-12）。LPDS=1 の停止モード 3 は FLASH_LP を先に決める必要があり、決めずに入ると戻らなかった。モード 3 の小さい電流を使うなら、FLASH_LP を設定して消費電流を測ってから。
- [ ] リリースの版で、もう一度全部の系列を流す。
- [x] Windows の ch32rv-toolchain が 251 MB（ツールが別々の実行ファイル）。要るツールだけにするか、ハードリンクにできるか。
  → 2026-11-22: 23.1.5-3 の zip（267 MB、展開 706 MB）の目次を範囲取得で読んだ: bin/ が 254 MB。clang の同じ実行ファイルが
  clang・clang++・clang-cl・clang-cpp の 4 つ（各 80 MB、詰めて 31.6 MB）、lld が lld・ld.lld・lld-link・ld64.lld・wasm-ld の
  5 つ（各 49 MB、19.6 MB）。ch32rv-toolchain の b420834 で、Windows の版から clang-cl・clang-cpp・lld・lld-link・ld64.lld・
  wasm-ld を外した（コアも README も使わない。clang は ld.lld を名前で探す）。詰めて約 142 MB、展開で約 356 MB 減る見込み。
  ハードリンクは zip に入らず、Arduino の展開も Windows ではリンクを作れないので採らない。Windows で作り直して smoke が
  通るか（release.yml）と、コアのビルドの確認は、次のツールチェーンのリリースのとき。
  → 12-20: 同梱の 23.1.8-1 の Windows の zip は 126 MB（index の size）。main の CI の install-test（windows-latest: 取得・インストール・
  コンパイル）が 38f8f45e で成功。

## PIOC（CH32X035、CH32V205、CH32H41x）

- [ ] PIOC の実用的なサンプルを増やす（ユーザー、2026-11-19）。PiocWs2812 を足した（2026-11-19。データは loadSram() で SRAM に、
  タイミングは clockHz() から。H417・X035・V205 で pioc::test_pioc_ws2812 が WireSkein の rgb_led で通る）と PiocUartTx（共有
  レジスタで 24 バイトずつ。9600〜1M bps、pioc::test_pioc_uart_tx が WireSkein の uart で通る）と PiocIrNec（NEC の送信、
  38 kHz の搬送波。pioc::test_pioc_ir_nec が WireSkein の ir で通る）と PiocPulseIn（パルス幅の測定。プローブの PWM の fixture を
  IO0 に plan して pioc::test_pioc_pulse_in）、PiocUartRx（プローブの UART の fixture の TX を IO0 に plan して
  pioc::test_pioc_uart_rx）、PiocSpiTx（SPI の送信、IO0 に SCK・IO1 に MOSI。H417・V205 で pioc::test_pioc_spi_tx が
  WireSkein の spi で通る。2026-11-20）と PiocIrNecRx（NEC の受信。PIOC が 1 フレームを 32 ビットに読み解く。プローブの
  spi-controller が MOSI に受光モジュールの出力の形を出し、H417・X035・V205 で pioc::test_pioc_nec_rx が通る。2026-11-20）を足した。
  PiocOneWire（1-Wire のマスター、DS18B20 の温度。端子を開放ドレインにする `setOpenDrain()` を足した。H417・X035・V205 で、
  デバイスの無い線で pioc::test_pioc_onewire が WireSkein の onewire で通る。2026-11-20）も足した。残り: 実際の DS18B20 での確認（部品が要る）。
  PiocDmx（DMX512 の送信: ブレーク 92 us・MAB 12 us・250 kbit/s 8N2、32 チャネルを 40 Hz。H417・X035・V205 で
  pioc::test_pioc_dmx が WireSkein の dmx512 で送ったとおりの 3 パケットを読む。2026-11-23）も足した。
  CH32RVPioc の `_pads` が int8_t で、X035 の PC7（135）を負に読み、end() が端子を戻していなかったのも直した。どれも自前で書き起こす（EVT のコードは持ち込まない）。
  README の「使い道と限界」に沿って、PIOC に向いた用途を選ぶ。
- [ ] PIOC の L2 以降のマクロ（待ち時間、構造化、部品、雛形）は設計してから入れる（ユーザー、2026-11-19）。置き場はコアでなく
  アプリ側: スケッチのプロジェクトのファイルとして持ち、版の差や環境の差を無くす（ユーザー、2026-11-19）。案は
  work/pioc-handoff-20261119/macro-spec.ja.md。SFR の名前を C++ と共有する形（#define）もそこで決める。
- [ ] PIOC のエミュレータと pytest の pioc-sim:// は後で検討（ユーザー、2026-11-19。引き継ぎ資料の 5 章）。
- [ ] 代表ユースケース「X035 の USB PD シンクと PPS の操作画面」。PD の充電器・画面・ボタンが要る。

## 永続化

決めてコアに入れた（PERSIST-01、[フラッシュへの保存](docs/guide/flash-store.ja.md)）。

- 残り（必要になったら）: キーと値の保存、内蔵フラッシュ上のファイルシステム（大きい系列だけ）、書き込みツールの既定の消去範囲。

### 作り直し（2026-12-09 ユーザー: 今の API は全部なくしてゼロから。下の層から実験して進める）

案: 1 階 生のフラッシュ（番地、BOOT 領域・オプションバイトも、決まりは関数で返す）、区画（範囲と決まり。外の保存先も同じ形）、
2 階 容量管理（追記の仕組み 1 つの上にキーと値・構造体など）。確保はメニューで固定する区画（実際の石の末尾から）を推す。
1 階の実験（12 系列、スケッチで書いてプローブで読み直し。scratchpad の flx/）:
- 2 B の通常の書き込み（CTLR.PG）は V003・V103・V20x・V30x・V4x7・X315・H417 で効く。EVT にページの書き込みしかない X035・L103・
  V205 は、1 ページに 2 B ずつ続けて書くと隣まで化ける（X035 で 127 個中 126 個、先頭の消えたままの 2 B も。最初の 6 B だけの
  試しでは見えなかった）。V00x・M030 も下のとおりページだけ。4 B の通常の書き込みはどの系列でも何も書かれない。
- 0xFF の系列は、ページの残りを 0xFF にして同じページを何度も書ける。ただし回数に上限: X035・V006 は 20 回あたりから 1 ビットの
  化け（16 回まで 0、2 回ずつ）、64 回で 24〜35 語。V003（16 回）・V103（16 回）・L103・V205（64 回）は 0。
- M030 は 1 語の中を 2 回に分けて書くと化ける（2 B ずつで 32 語中 7 語、ページを 2 回でも 2〜5 語）。語ごとの ECC と見る。
  1 ページを 1 回で書くのだけが確か。
- 0xE339 の系列（V20x・V30x・V4x7・X3x5・H417）は、ページを重ねて書くとページ全体が壊れる。2 B ずつは 1 ページに 128 回でも 0。
  書いた 2 B のビットを後から 0 にするのは、V203・V307 は読めたが V407・X315・H417 は化ける（使わない）。
- 書いた直後にスケッチから読むと古い値が返る: V103・M030（プローブで読むと正しい）。WCH の EVT は消去・書き込み・バッファ
  への書き込みのたびに `*(volatile uint32_t *)0x40022034 = *(volatile uint32_t *)((addr & ~3) ^ X)`（V103 は X=0x1000、
  M030 は 0x100）で読みの経路を流している。コアの ch32rv_flash_ops.h にはこれが無い。足すと V103（8 回）・M030（3 回）とも
  古い値 0。コアの ch32rv_flash_ops.h に入れた試作（消去・BUF_LOAD・書き込みの後に流す）でも、コアの関数だけのスケッチで
  V103・M030 とも 2 回ずつ 0（外すと 8 ページ中 2）。増えるのは V103 +48 B・M030 +44 B、ほかは 0 B。入れた（12-10 合意）。
  run_hardware の flash は 3-1 の V103・M030 とも PASS。
- 1 階をコアに入れた（12-10）。公開するのは消す単位 1 つずつの `ch32rv_flash_erase_unit(addr)`（消して読み直す）・
  `ch32rv_flash_read_unit(addr, data)`・`ch32rv_flash_write_unit(addr, data)`（消して 1 単位を全部書き、読み直して比べる）と定数 CH32RV_FLASH_UNIT_SIZE（ERASE_SIZE と WRITE_SIZE の大きいほう。関数・確保・例はこれで扱う。ERASE_SIZE・WRITE_SIZE も残す）・CODE_START・BOOT_START・BOOT_SIZE、`CH32RV_FLASH_ADDR()`。範囲の関数、2 B の書き込み、
  消さずに書き足すこと（REWRITES）は入れない（ユーザー: フラッシュは保守的で単純に。2 B は EVT に FLASH_ProgramHalfWord がある
  V003・V103・V20x・V30x・V4x7・X3x5・H41x だけで、X035 では続けて書くと隣の語が化ける。消さずに 2 回書くと 0xFF の系列は AND、
  0xE339 の系列はページ全体、M030 は 2〜5 語が化け、書く手順は真を返す）。Update と DFU は内部の
  erase_unit と内部の internal/ch32rv_flash_pages.h（1 ページ書く）を使う（UF2 は 256 B ずつ順不同に来るため）。
  費用は erase_unit だけ +188〜252 B、read_unit だけ +88〜108、erase_unit と write_unit で +488〜580、write_unit を 1 か所で呼んで +348〜424 B、番地を実行時に決めて +352〜428、何単位もくり返して +408〜504（範囲の形は +468〜600、
  旧の erase_page＋write_page は +328〜420）。FlashSettings は V003 で −176 B・X035 で −96 B、RAM は 1 単位分増える（組み立て用）。
  1 回の時間は V003 6.0 ms〜X315 20.9 ms・H417 約 22 ms（読み直しを含む。4 KB / 8 KB の系列は全ページ書くので前の 1 ページの値より長い）。
  run_hardware の flash（units 15 段・far 6 段）は V003・V006・X035・L103・V103・V203・V205・V307・V407・X315・H417（6-3）・M030 で
  PASS（V307 は zero-wait の外の 224 KB の端の 2 単位も）。millis() は書く間も進む（V003 で 6.0 ms に 6）ので、文書の「1〜2 しか進まない」を消した。
  V205 の BOOT 領域 0x1FFF0C00 の 1 ページを、前の形のときにコアの関数で消す・書く・消し戻すが通り、BOOT 領域の全体は前後で一致。
  ブートローダーの例 4 つは自前のレジスタの操作をやめてコアの関数で書く（約 300〜400 B 小さい）。10-1 の V006 と 8-1 では前の形の
  ときに同じ確認をした（write_unit では流し直していない）。
- 2 階を入れた（12-11 合意）。`CH32RV_FLASH_STORE(T, name)`（型で確保。union ch32rv_store_<name> { unit[n]; T value; }、used、
  `.ch32rv_store.<name>` を SORT_BY_NAME で名前の順、同じ名前はリンクで止まる）と `CH32RV_FLASH_READ` / `CH32RV_FLASH_WRITE`
  （型が T でないと C・C++ ともビルドが止まる。WRITE は単位ごとに len 付きの write_unit を呼ぶので 1 単位の RAM が要らない）。
  1 階は `ch32rv_flash_unit_t` を受ける形と、引数の数で選ぶ `write_unit(addr, data, len)`（1 単位まで、そろい不問、len が届く
  ページだけ書き残りは消えたまま）。FAR_STORE も (T, name) に。`used` が無いと、読むだけの領域が LTO で 0 に畳まれて区画ごと
  消えていた。例 FlashSettings / TwoBanks は READ / WRITE（V407・X315・H41x で RAM 4〜8 KB 減、flash +32〜128 B）、ブートローダーの
  例 4 つは 1 階を直接（控えの印は len 付きで 8 B だけ書く）。run_hardware の flash（units 22 段、far 6 段）は V003・V006・X035・
  L103・V103・V203・V205・V307・V407・X315・H417（6-3）・M030 で PASS。H417 の write_unit が 22.4 → 26.2 ms（読み直しをバイト
  ごとにした）。ブートローダーの例は 12-16 に実機で確かめた（ch32rv 0.60.0、プローブで書き込み、erase chip で控えを消してから）:
  8-1 で UIAPduinoProMicroBootloader と SoftUsbBootloader、10-1 で WeActCH32V006F8U6Bootloader と SoftUsbBootloader が、
  BOOT 領域を rv003usb の像に入れ替え（softreboot / led_pc4 を控え、len 付きで印と CRC）、IMAGE_BACKUP で元に戻して読み戻しが一致。
  WeActCH32V003F4U6Bootloader は板が無く、同じコードの UIAPduino で代える。両方の台は BOOT・アプリの領域とも元どおりに戻した。
- 2 か所に交互に書く形を入れた（12-16 合意）。`CH32RV_FLASH_STORE_DUAL(T, name)`: 2 組の [世代 4 B、CRC-32 4 B、T]、同じ
  READ / WRITE（union の ch32rv_kind_ の大きさでビルドのときに振り分け。READ は bool に戻した。名前を分ける案と 12 系列で同じ
  バイト数）。先頭の単位は内部の ch32rv_flash_write_unit_parts（8 B と T の頭を 1 ページずつスタックで組み立てる）。1 か所より
  +228〜252 B。FlashSettingsTwoBanks は手書きの版より +32〜96 B（CRC-32）。run_hardware の flash（dual 11 段: 空、交互、壊れた
  組、切れた書き込み、世代の一周、1.5 単位）は 12 台（units と同じ）で PASS。1 回の消去は約 34 回。
- ESIG の容量: X315 は読めない（0xE339）。V203 は zero-wait の大きさ（64）、H417 は 960。
- v103r8t6-evt で、プローブで書いた直後の実験のスケッチがページの書き込みの所で止まり、デバッグも NRST も届かなくなった。
  3-2.4 port 4 の電源の切り入れで戻り、その後は同じスケッチが最後まで走った。止まった後、電源を切り入れるまでは、開始から
  0〜30 ms でフラッシュを書くと止まり（100 ms 以上と、電源の投入からは通る）、切り入れた後は 0〜30 ms でも 8 回とも通った。
  開始の遅延ではなく、止まった後に残る状態と見る。最初に止まった原因は未調査。
  12-10 には 3-1（v103r8t6-ch549、Link 434A124C5596）も、StaleProbe を書いて走らせ読み終えた後に Link へ応答しなくなった
  （port 1 の切り入れ直後は応答し、接続の再起動でまた止まる）。切り入れてすぐ空のスケッチを書いて戻した。同じ手順を修正の前後で
  2 回ずつ試したが再現しない。
- V006 は 2 B ずつの書き込み（1 語を 2 回）で、64 語中 48 語のビットが余分に 0 に落ちる（M030 の ECC と違い fault しない。
  落ちたビットは書いた値の部分集合）。V006 は 1 ページを 1 回で書くのだけにする。その範囲をプローブで 32 B 以上まとめて読むと
  fault 0x03（1 語ずつと 24 B までは読める）。[ch32rv] では再現せず、読むたびにビットが揺れる不安定なセルの上の現象（ch32rv は
  直さない）。ページを消して書き直したら、同じ読み出しが通った。
- V006 の書き直しの回数の境目（30eda0e343c6、各 4 ページ）: 16 回で 1 語が 1 回、22〜28 回で 0〜8 語、32 回で 1〜5 語、40 回で
  4〜7 語。X035 より弱く、16 回でも化けうる。上の層は V006・X035 とも 1 ページの書き直しを 8 回までにする（前の 8 回までは 0）。
- X035 で 1 ページを書き直す回数の境目（4-1 の x035c8t6-pico、前と別の石、ページ 64 語、各 4 ページ）: 18 回までは 0、20〜32 回で
  ときどき 1〜10 語、40 回で 6〜15 語。前の石と合う。上の層は 1 ページの書き直しを 16 回までに抑える（余裕を見るならもっと少なく）。
- BOOT 領域（プローブで読むだけ）: V003 は 0x1FFFF000 の 1920 B。V006・X035・L103・V205 は 0x1FFF0000 の 3328 B（V205 は全部
  0xFF）。V103 は 0x1FFFF000 の 2 KB（0x1FFF0000 は main flash の写し）。V203・V307・V407・X315 は 0x1FFF8000 の 28 KB（9〜15 KB
  の符号の後は 0xE339）。H417 は 0x1FFF0000 の 56 KB（符号 11 KB）。M030 は見当たらない（0x1FFFF000 に 0xFF の 768 B、IAP は
  main flash に置く）。
- BOOT 領域をスケッチから書く（1 ページを消す → 模様を書く → 消す → 元を書き戻す。前後にプローブで BOOT 領域の全体を控えて
  比べた。scratchpad の flx/BootWrite・flx/BootSave）。書けるのは V003・V006（例のブートローダー）、X035・L103（0x1FFF0C00、
  工場のコードのページ）、V103（0x1FFFF400、128 B）、V205（全部 0xFF）。どれも KEYR・MODEKEYR だけで、BOOT_MODEKEYR は要らない。
  コアの erase_one()・write_one() を番地で呼べばよい。V203・V307・V407 は書いても黙って無視される（BOOT_MODEKEYR を足しても同じ）。
  X315・H417 は BOOT_MODEKEYR で STATR の BOOT_LOCK（ビット 15）は外れるが、高速ページでも 2 B の書き込みでも書けない。M030 には
  BOOT 領域が無い。ch32rv（プローブ）の書ける系列と同じ。V205 は ch32rv の表から漏れていたので [ch32rv] に伝えた。
  どの石も BOOT 領域は控えと一致（元のまま）。
- オプションバイトの DATA0・DATA1 をスケッチから書く（ほかの 6 つはそのまま。scratchpad の flx/OptData）: V003・V006・X035・
  L103・V103・V203・V205・V307・V407・X315 の 10 系列で効いた。書く時間は 1.2〜34 ms。書いた直後にスケッチから新しい値が
  読める（V103 だけリセットまで古い値）。OBR にはリセットで入る。全部 0xFF に戻し、保護なし。
- M030 のオプションバイトは 0x1FFFF300（EVT の OB_BASE）にあり、16 バイトの高速ページで書く。コアは 0x1FFFF800 を読み書きして
  いて、Reset Pin のメニューと ch32rv_option_user_set() が効いていなかった。直した（12-10、実機で USER の 1 ビットを変えて戻した）。
- H417 でオプションバイトを書くと、RDPR だけ 0xE339 のまま残り、読み出し保護が掛かった（ほかの 7 つは書けた）。原因は OPTPG を
  立てた直後に fence が無いこと（V5F が RDPR への書き込みを CTLR への書き込みより先に出す）。6-1 で fence なしは再現し、fence
  ありは DATA の書き込み 7 回と、コアの ch32rv_option_user_set() で USER のビット 6 を 2 往復、すべて保護なしで通った。コアに
  入れた（12-10）。空の flash の H417 に OEP で書けなかったのは、走っているコア 1 のせいで、ch32rv 76f0f3a で直った（未リリース）。
- CH32RV_BOOT_HOLD_MS=1000 の待ちが 1 秒よりずっと長かった（V003 で 5 秒超、X035 で 20〜25 秒）。リセット時の HCLK は HSI でなく、
  V00x は /3、X035 は /6 の 8 MHz（リセット中に接続して CFGR0 を読んだ）で、くり返し 1 回が 7〜15 サイクルだった。SysTick で
  リセット時の HCLK（HSI / リセット時の HPRE。V103 は HCLK/8）を数える形に直した（12-10）。12 系列で 0.9〜1.3 秒。

### 容量の数値を取れるように（2026-12-09 ユーザー: フラッシュ・RAM・スタック・空きなど使えそうな数値を定数と getter で、文書とクラスで分かりやすく）

12 系列の実測（scratchpad の flx/MemProbe、既定のメニュー）:
- ESIG の FLACAP と型番の容量: V003・V006・V103・V203（zero-wait の 64K）・V205・X035・L103・H417（960K）は型番どおり。
  V307VCT6 は 288K（リンクは Split の既定で 256K、全体は 480K）、V407WEU6 は 576K（リンクは 512K）、M030G8R7 は 16K（型番は 64K、
  device-data の未解決）、X315 は読めない（0xE339）。石の容量を ESIG だけで返すと 4 系列で違う。
- boards.txt の upload.maximum_size / maximum_data_size が、H417QEU6 で 512K / 512K（リンカーは 960K / 896K）。IDE の表示がずれる。
- RAM の境目はリンカーの記号で全部取れる（_end、_heap_end、_susrstack、_eusrstack、sbrk(0)）。H417 は _data_vma・FLASH_FAR が無い。
- setup() の中の SP は、スタックの上端から 12〜48 B（RV32E は 12〜16）。64 B の配列を持つ関数を 5 段で +64 B。
- 実際に消して書ける終わり（flx/EdgeProbe、スケッチから消して書き、プローブで読み直し。終わりの先は例外・断り・先頭の写し）:
  V003 16K、V006K8 62K（62〜64K は消す・書くが WRPRTERR）、V103R8 64K（先は先頭の写し）、V203C8 224K、V205RC 256K、
  V307VC 480K、V407WE 992K（988K まで書けて 992K で例外。リンクは 512K、ESIG は 576K）、X035C8 62K（V006 と同じ）、
  X315MC 480K（476K まで読み書きでき、480K から先はプローブで読めない。リンクは 192K）、L103C8 64K、H417QE 960K（先は先頭の写し）、
  M030G8 64K（ESIG は 16K だが 16K ごとの折り返しは無く、先は 0x00000003）。V407・X315 にも zero-wait の外がある
  （今の CH32RV_FLASH_FAR_SIZE は V203・V30x だけ）。読む速さ（16 KiB を 8 回、1 語あたりのクロック、既定のクロック）:
  V407 は 512K まで 3.5、その先 19.4（200 MHz）。X315 は 192K まで 4.0、その先 35.6（240 MHz）。V307 は 256K まで 3.4、
  その先 18.2。V203C8 は 64K まで 3.4、その先 34.2（144 MHz）。zero-wait の境目はリンクの大きさと同じで、ESIG の 288K・576K
  とは合わない。V407・X315 にも FAR を足せる（作り直しの中で）。
- H417 の upload.maximum_size が 512K なのは生成器の意図どおり（コードを RAM に写すので RAM で頭打ち）。
- 実機から容量を測る（12-10 ユーザー: 型番や表からでなく、実機から正確に）。終わりの先を CPU で読むと、V003・V006・X035・L103・
  M030・V203C8・V205・V307・X315・V407 は load の例外（mcause 5）、V103 は先頭の写し（64K ごと）、H417 は例外にならず 1 つ前に読んだ
  値が返る（こだま）。試作（flx/SizeProbe）: イメージの終わりから消す単位ごとに、例外・こだま（先頭の 2 語を読んだ直後に同じ値）・
  [0, n) がそっくり同じ写し、のどれかに当たった所を終わりとする。12 系列とも実測の書ける終わりと一致（16・62・64・224・256・480・
  992・62・480・64・960・64K）。時間は 0.13〜3.4 ms（V103 は写しの比較で最長）、関数は約 130 B（例外を受けるハンドラーは別）。
  資料の容量（device-data の code_flash_total_bytes）とも 12 系列で一致、ESIG は V307・V407・M030・X315 で違う。
- getFlashChipSize() は実機で測る形にした（12-10 合意、ch32rv_flash_chip_size()）。run_hardware の flash.chip で 12 系列とも
  PASS（測った大きさの直下の 1 単位を消して書いて読み直す）、Stack Check オンでも V003・V307・V103・H417・V407 で同じ値、
  あふれのリセットも V003・V307・H417 で効く。ESIG の生の値を返す関数は置いていない。
- RAM の終わりの先（flx/RamScan）: H41x 以外の 11 系列はリンクした RAM の終わりが石の終わり。先は load / store の例外、V103 は
  書いたものが消える。H417 は ITCM の下（0x200A0000 未満）が例外、共有 SRAM の上（0x20180000 から）は共有 512K の写しで、
  キャッシュのため 1 語の書いて読むでは写しと分からない（領域をそっくり埋めると分かる）。資料は H415・H416・H417 とも 896K。
- 12-10 合意（ファミリーで同じで事前に確かめたものは定数、石ごとのものは表の誤り・抜けに備える）で getter を足した:
  getRamChipSize()（H41x 以外は実測: リンクの終わりから 1K ごとに読み、1 語を書いて戻し、例外・消える・先頭の写しで止まる。
  H41x は 896K の定数）、getRamSize()（リンクした RAM、V5F は ITCM+DTCM+共有）、getMaxAllocHeap()（picolibc 1.8 の malloc の
  規則から確保せずに求める。V5F は HSEM のヒープの鍵の中）、getFreeStack()。例外を受ける処理は ch32rv_fault_probe.c に分けた
  （load と store）。実機: 12 系列と H417 V3F・Stack Check オン（V003・V103・V307）で、7 つのヒープの状態すべてで malloc(max) が
  通り malloc(max+1) が失敗。V307 を 32K でリンクして（RAM Split の書き換えを外して）石の 64K を測れた。費用は呼んだときだけ
  （getRamChipSize 約 210 B、H41x 8 B、getMaxAllocHeap 約 190 B、getRamSize 12 B、getFreeStack 20 B）。
  注意: RAM Split のメニューを付けたスケッチは起動時に option bytes を書き換える。試しで別の Split を書いたら既定に戻す。
- 文書 docs/guide/memory.ja.md と例 SystemInfo（すべての大きさを表示）を足した。
- ヒープの最小の空き（ESP の getMinFreeHeap）の試作（scratchpad の minheap-proto.patch）: 確保する関数を常に --wrap し、
  getter を呼んだときだけ確保のたびに空きを数える。V003・V307 で、最小の空きが途中のいちばん少ない値と一致した。
  呼ばなくても 0 B にはできない: lld はリンカースクリプトの PROVIDE / DEFINED からはアーカイブを引かず、`__wrap_malloc` を
  定義するファイルは --wrap の参照で必ず引かれる。weak のフックの形で、malloc を使うスケッチが呼ばなくても +56 B（V003）・
  +60 B（V307）、呼ぶとさらに +84 B。12-10 ユーザー: 呼ばないときにも費用が増えるなら不要。入れない。
- option bytes の Split の今の設定を返す getter は、getRamChipSize() が今の分け方の RAM を実測するので要らない（推奨）。

## examples

例を足すときの決まりは [examples のビルド規則](docs/dev/examples-build-rules.ja.md)。

- [ ] WeActCH32X035OledTouch（PD の一覧とタッチの操作）の実機の確認: ビルドだけ。WeAct X035 の板・SH1106・PD 充電器（PPS あり）・タッチの線 3 本で、一覧、固定の要求、PPS の 0.1 V 刻み、断られたときの表示、タッチの閾値（1/8）を見る。
- [ ] SH1106 の TinyGFX の 2 例（I2COledSH1106TinyGFX・WeActCH32X035OledSH1106TinyGFX）の実機の確認: 文字のクラスと棒の描画がページで分かれて共存するか（棒を送っても 0〜5 行目の文字が消えない、経過秒の S がちらつかない）。ビルドだけ。
- [ ] 実機での確認がまだのもの: 第1弾（UART の操作、PWM の波形、ハードウェアの I2C の対向通信・相手不在・復旧、外部 SPI Flash の ID）、
  第2弾（ボタンの押下・長押し・解放、可変抵抗と PWM、USB の再接続時の中立、ゲームパッドの軸・両端・中立帯を PC の確認画面で）。
- [x] V103R8T6（d39e、CH549 の Link）が休止の試験の最初の休止から起きず、デバッガも応答しない（2026-10-28）。Link では電源を切れず、
  ハブの口の電源でも戻らない。手で電源を入れ直してから、RTC（LSI の測定・アラーム）を調べる。それまで V103 は RTC の系列から外している。
  → 12-20 閉じる: V103 は RTC の系列に戻っている。12-18 の全台試験の v103r8t6-evt（OEP）で system と selfsys の test_rtc_alarm（休止から
  アラームで起きる）、selfsys の test_rtc、selfexti の test_rtc_alarm_line、selfcheck の test_rtc_clock（LSI の測定）がすべて PASS。
- [ ] まだ無い例（下の表 A）: `PeripheralRoutes`（配線が要る）、`TlsClient` は既存の HttpsGet（CA の検証・時刻・誤りの表示）が示している。
  2026-11-20: `MidiChannelsAndReceive`・`UsbNcmNetwork`（Network）・`PpsVoltageControl`（CH32RVUsbPd）・`HostHidReports` / `HostHubDevices`（CH32RVUsbHost）・`UsbReconnect` / `VendorBulkPeer`（CH32RVUsbDevice、後者は PC の PyUSB のスクリプトと組）を足した（ビルドだけ）。→ VendorBulkPeer は 2026-11-20 に H417 の SS で 3 つの段とも通った（PC 側のスクリプトの再開の段を直した: 一度に書くとまた止まる）。FirmwareVendor・FirmwareBootMode も足し、FirmwareVendor は H417 の SS で入れ替えと断りを確かめた。同日、H417 の SS で FirmwareCDC・MidiEcho・CompositeCdcMidi・UsbReconnect・ReconfigureVendor・MscCdcBlocks・MidiChannelsAndReceive も確かめた（直したもの: CDC / ベンダーの受信の輪を 1 パケットまで広げる、firmware_cdc.py の再試行、vendor_bulk_peer.py の再開）。残り: UART を使う例（UsbConsole・UsbBringUpCheck・DescriptorDump。この台の Serial の端子にプローブの線が無い）と UsbNcmNetwork（ネットワークの設定に root）、ホストの例（HostHidReports・HostHubDevices）。
  `MutualTlsClient`（NetworkClientSecure、クライアント証明書、手元の Python のサーバーと組）は CH32V307 で確かめた。`AdcBlockStatistics` は既存の AdcStreamStats（最小・最大・平均・
  取りこぼし）、`SensorConsole` は既存の ButtonBlinkConsole（周期・ISR からの通知・コマンド）が同じことを示すので作らない。2026-11-19: `RgbLed` は既にあった。`SerialBridge`（CH32RV）・`I2CEeprom`・
  `SoftI2CRegisterRead`（Wire）・`SpiSharedBus`・`SoftSpiDevice`（SPI）を足した（ビルドだけ確認。部品・配線での動作は未確認）。
- [ ] 応用の候補: ESP32 の HTTPClient / WebServer や EVT の MQTT を参考にした HTTP 取得・小さな Web server・telemetry、
  SDK の ETH↔UART 中継、audio 録音、camera 表示。TCP / TLS があるだけで HTTP / MQTT の公開 library もあるとは扱わず、
  library の採用とメモリ・接続復旧を先に確認する。
- ESP32のWi-Fi / BLE / ESP-NOW / Matter / Zigbee / OpenThread / RainMaker、ULP、専用のOTA / provisionerは、
  同名例をそろえるためには追加しない。CH32の`EVT(CH32V20x):BLE`も含め、対応ハードウェア・通信stack・公開APIの
  採用を先に判断し、必要な用途が決まったら別項目にする。
- EVTのFreeRTOS / RT-Thread等のOS移植、CoreMarkやボード固有の製品デモは、一般向けexamplesへ一括で取り込まない。
  OS向けのqueue / semaphoreの題材はTaskKit / SyncKitの実行モデルで学べる形へ直し、計測や内部検証は`tests/`側へ置く。

### 比較元と選び方

- このコアの `libraries/*/examples` と公開ヘッダを確認し、同じ機能の例がある場合は、その例で扱わない使い方を候補にした。
  `tests/` の検証コードは参考にできるが、配線・操作・結果を説明する利用者向け examples の代わりとはしない。
- 表中の `ESP:` は、指定された
  `~/.arduino15/internal/esp32_esp32_3.3.12_feadd113249efafd/libraries/` からの相対パス。
  `EVT(CH32系列):` は `~/dev_wch/CH32系列/EVT/EXAM/` からの相対パスで、例のディレクトリを示す。
  調査した SDK は CH32V003 / V006 / V103 / V20x / V205 / V307 / V407 / X035 / X315 / L103 / M030 / H417。
  同じ機能が複数の SDK にあるときは代表例だけを記す。これは全系列で利用可能という意味ではない。
- **A は既存 API で例を組み立てる候補、B は公開 API・ドライバ・ライブラリの採否や拡張も先に検討する候補。**
  SDK に例があるだけで、Arduino の API があるとは扱わない。実装側の検討は
  [未実装の機能](docs/reference/unimplemented.ja.md) と対応付け、着手時にソースと対象ハードウェアで確かめる。
  サポート状況・測定値・版ごとの制約はこの一覧へ複製せず、各ライブラリの説明へ集約する。
### A. 既存 API を使って追加する例

| 機能 / スケッチ案 | 既存例に足りない使い方・例で示すこと | 比較元・参考例 |
| --- | --- | --- |
| PWM：`PwmFrequency` / `RgbLed` | `analogWriteFrequency()`で周波数とdutyを別に設定し、同じタイマを共有するピンへの影響を観察する。RGB LEDの配線、反転、明るさ補正を示す。 | `ESP:ESP32/examples/AnalogOut/ledcFrequency`、`ESP:ESP32/examples/AnalogOut/ledcWrite_RGB`、`EVT(CH32V003):TIM/PWM_Output`。LEDC専用APIは移さない。 |
| 複数UART・ピン経路：`SerialBridge` / `PeripheralRoutes` | UART同士の双方向中継と送信詰まりを扱う。`begin(..., rx, tx)`・`setPins()`・`setRoute()`で、選べる経路と不正な組合せを示す。Wire / SPIにも同じ考え方を展開する。 | `ESP:SPI/examples/SPI_Multiple_Buses`、各公開ヘッダのピン経路API。必要な周辺回路数はビルド条件で絞る。 |
| I2C master：`I2CRegisterRead` / `I2CEeprom` | `I2CScanner`の次に、レジスタ番号を書いて`endTransmission(false)`から`requestFrom()`する読み取り、返却長とNACKの確認、EEPROMのページ境界と書き込み完了待ちを示す。 | `ESP:Wire/examples/WireMaster`、`EVT(CH32V003):I2C/I2C_EEPROM`。 |
| SPI実機通信：`SpiFlashId` / `SpiSharedBus` | `SPILoopback`の次に、外部SPI FlashのID等を読み、CS、mode、周波数、ビット順を説明する。複数CSを持つ同一バスと、複数SPIバスを区別し、機器ごとにtransactionを組む。 | `ESP:SPI/examples/SPI_Multiple_Buses`、`EVT(CH32X035):SPI/SPI_FLASH`。最初のFlash例は消去・書き込みを行わない。 |
| ソフトウェアバス：`SoftI2CRegisterRead` / `SoftSpiDevice` | スキャン・ループバックだけでなく、同じ部品をWire / SPI版とソフトウェア版で使う。ピン選択、共有GND、pull-up、CPUを使う転送の違いを比較する。 | 既存 `SoftI2CScanner` / `SoftSPILoopback`、上のI2C / SPI実機通信例。 |
| USB MIDI：`MidiChannelsAndReceive` | MIDIチャンネルとUSB cable番号を区別し、受信メッセージでLED等を操作する。constructorでcable数を設定し、送信先cableを明示してPC上の複数portと対応付ける。 | `ESP:USB/examples/MIDI/MidiMultiChannel`、`ESP:USB/examples/MIDI/ReceiveMidi`、既存 `MIDI` / `MIDIController` / `MIDIInterface`。 |
| USBの継続動作：`UsbReconnect` / `VendorBulkPeer` | 既存のevents例・Host切断通知を踏まえ、送信待ちの扱い、切断後の状態破棄、再接続後の再開まで示す。Vendor転送はPC側の短い送受信例と組にし、部分転送と送信詰まりを再現する。 | `ESP:USB/examples/USBVendor`、既存 `SerialEvents` / `USBVendor` / `VendorBulk` / `DeviceInfo`。単なる通知表示を増やすものにはしない。 |
| USB Host HID：`HostGamepad` / `HostHidReports` | `onGamepad()`で軸・ボタンを読み、consumer / system controlやraw reportを機器ごとに識別する。既存Keyboard / Mouse例の外にあるreport descriptor、output / feature reportの用途も示す。 | `ESP:USB/examples/USBHostGamepad`、`ESP:USB/examples/USBHostHIDCombo`、既存HostのHID公開API。 |
| USB Hostの複数機器：`HostHubDevices` / `HostComposite` | hub経由の接続、複合機器の複数interface、機器ごとのaddressとportを表示し、片方を抜いても他方を扱える例にする。VBUSの供給条件、対象とするhub構成をREADMEに書く。 | `ESP:USB/examples/USBHostCDC_MSC_HID`、既存 `DeviceInfo`と`getDevices()` / `getHubInfo()`。 |
| USB PD：`PpsVoltageControl` | `ListProfiles`・`CycleVoltages`の次に、PPSの範囲を確認して`requestProfile()`へ電圧・電流を渡す。拒否、PPSのない充電器、抜き差しを扱う。入力処理を状態機械にしても、契約要求API自体は待つ呼び出しである点を説明する。 | `EVT(CH32X035):USBPD/USBPD_SNK`、既存PD例と公開API。電圧が実際に変わるので、負荷と基板の許容範囲を先に明示する。 |
| ネットワーク導入：`EthernetDhcp` / `UsbNcmNetwork` | `Network`の入口として`ETH`またはUSB NCMでリンクとIP取得を確認し、固定IP、DHCP、切断・再接続、待ち時間の上限を示す。`UsbNetworkPing`の手作りARP / ICMPから、IPスタックを使う例へつなぐ。 | `ESP:Ethernet/examples/ETH_LAN8720`、`EVT(CH32V307):ETH/DHCP`、既存 `UsbNetworkPing`。ESP32向けPHY設定ではなくCH32側の接続方法で書く。 |
| TLS：`TlsClient` / `MutualTlsClient` | `NetworkClientSecure`でCA検証、ホスト名、接続前の時刻確認、エラー表示を示す。次段階でクライアント証明書を扱い、証明書・鍵の寿命と保管先を説明する。固定の外部サービスや期限付き証明書への依存を避け、ローカル相手の準備手順を付ける。 | `ESP:NetworkClientSecure/examples/WiFiClientSecure`、既存`NetworkClientSecure`の公開API。通信路とメモリの実機確認を前提にし、未検証の組合せを動作済み例として配らない。 |
| 取り込みデータの利用：`AdcBlockStatistics` / `LogicPulseDecode` | `HsAdcStream` / `LogicStream`の取得APIを使い、平均・最小最大やパルス幅の解析へ進む。取得側と処理側を分け、バッファの所有期間、処理落ちの検出、停止・再開を示す。 | 既存 `HsAdcRead` / `HsAdcStream` / `LogicBurst` / `LogicStream`、`EVT(CH32H417):HSADC/HSADC`。 |
| タスク・同期の応用：`SensorConsole` | 個々のプリミティブの例から、周期計測・コマンド受付・表示の組合せへ進む。ISRから通知して、短い処理を順に進め、キュー満杯時にも止まらない例にする。 | `ESP:ESP32/examples/FreeRTOS/Queue`、既存TaskKit / SyncKit例。FreeRTOSのスレッドモデルを移すのではなく、このコアの実行モデルで構成する。 |

済み（表から外した）: `ButtonDebounce` / `AnalogInputToPwm`、`SystemInfo`、`ResetReason` / `WatchdogRecovery`、`InternalAnalogRead`、`PwmFrequency`、`SerialLineReceiver` / `SerialPacketReceiver`、`I2CRegisterRead`、`I2CSlaveRegister`、`I2CTimeoutRecovery`、`SpiFlashId`、`ServoPulseControl`、`ButtonKeyboard` / `ButtonMouse` / `AnalogGamepad`、`EthernetStatus`、`TcpEchoServer` / `UdpEcho` / `HttpGet`、`NetworkTime` / `MdnsWebServer`、`LogicPulseDecode`。

### B. API・ドライバ・ライブラリ整備と組にする例

ここは「SDKにあるのに例がない」機能を見落とさないための候補。採用を決めたものから公開APIを設計し、
Arduinoのピン指定・タイマ所有・割り込み・転送バッファの規約に合わせる。
SDKの初期化をそのまま貼り付けて、コアの管理する周辺回路を上書きするスケッチにはしない。

| 機能 | 追加したい例と先に決めること | 比較元・参考例 |
| --- | --- | --- |
| ADCのハードウェア連携 | タイマ / 外部入力による開始、injected変換、analog watchdogのしきい値通知、dual ADC。トリガ・DMA・タイマの取得と解放を定義する。 | `EVT(CH32V307):ADC/TIM_Trigger`、`EVT(CH32V003):ADC/AnalogWatchdog`、`EVT(CH32V307):ADC/DualADC_RegSimul`。 |
| ADC前段・OPA・CMP | 入力増幅、比較器のしきい値、比較結果の割り込み・PWM停止。入力電圧範囲、出力経路、対応するアナログ回路のAPIを決める。 | `EVT(CH32L103):ADC/ADC_PGA`、`EVT(CH32V006):OPA/OPA_PGA`、`EVT(CH32V006):OPA/CMP_BKIN`。 |
| DAC | 直流出力からタイマ同期の波形出力・DMAへ進む。PWMとの違い、更新率、バッファの寿命を示す公開APIを用意する。 | `EVT(CH32V307):DAC/DAC_Normal_OUT`、`EVT(CH32V307):DAC/DAC_DMA`、`EVT(CH32V307):DAC/DualDAC_SineWave`。 |
| タイマ出力・同期 | one-pulse、output compare、複数タイマ同期、相補PWM・dead time・break。周期callbackは既存`TimerResource`を入口にし、簡易Tickerが必要かは別途判断する。 | `ESP:Ticker/examples/TickerBasic`、`EVT(CH32V003):TIM/One_Pulse`、`EVT(CH32V003):TIM/ComplementaryOutput_DeadTime`、`EVT(CH32V003):TIM/Synchro_Timer`。 |
| 低消費電力タイマ | LPTIMの低電力中の周期起床、PWM / one-pulse。通常タイマ、`millis()`、復帰後の時間の関係を定義する。 | `EVT(CH32L103):LPTIM/LPTIM_LP_WakeUp`、`EVT(CH32L103):LPTIM/PWM_OnePulse_SingleMode`。 |
| UARTの高速受信 | DMA + idleによる可変長受信、二重バッファ、エラーの通知。受信callbackの実行文脈、未処理データの所有権を先に決める。→ 2026-11-17 実装（ビルドのみ）: `setRxBufferSize()`・`setTxBufferSize()`（ESP32 の名前）のバッファを DMA が運ぶ。callback は今の`onReceive()` と同じく loop() の後、受信の DMA は循環で、あふれたら古いものから上書きして UART_BUFFER_FULL_ERROR。例は SerialDmaBuffers。二重バッファの公開 API は作らない（バッファは Serial のもの）。 | `ESP:ESP32/examples/Serial/OnReceiveError_BREAK_Demo`、`EVT(CH32V307):USART/USART_DMA`、`EVT(CH32V307):USART/USART_Idle_Recv`。 |
| UARTの専用モード | RTS / CTS、RS-485の送信方向制御、half-duplex / single-wire、同期転送。外付けtransceiverと電気的な接続を分けて説明し、必要なAPIを選ぶ。 | `ESP:ESP32/examples/Serial/HardwareFlowControl_Demo`、`ESP:ESP32/examples/Serial/RS485_Echo_Demo`、`EVT(CH32V003):USART/USART_HalfDuplex`、`EVT(CH32V307):USART/USART_SynchronousMode`。 |
| ソフトウェアUART | 短い送受信と他処理との共存。採用するライブラリ、タイミング制約、受信割り込み・タイマ競合を検討する。 | `EVT(CH32V003):APPLICATION/SoftUART`。 |
| SPIの専用モード | slave受信とmaster側の対になる例、DMA、hardware NSS、half-duplex、CRC。既存SPI APIの拡張か別APIか、対応範囲を決める。 | `EVT(CH32V003):SPI/SPI_DMA`、`EVT(CH32V003):SPI/FullDuplex_HardNSS`、`EVT(CH32V003):SPI/1Lines_half-duplex`、`EVT(CH32V307):SPI/SPI_CRC`。 |
| I2Cの追加モード | DMA、10 bit address、PEC、必要なら複数master。通常Wireとの相互運用・未対応時の扱いを決め、ニーズのあるモードから例にする。 | `EVT(CH32V003):I2C/I2C_DMA`、`EVT(CH32V003):I2C/I2C_10bit_Mode`、`EVT(CH32V307):I2C/I2C_PEC`。 |
| I3C | controllerによる機器列挙・転送、対応する場合のIBI / target。I2Cの例と分け、専用driverと公開APIを検討する。 | `EVT(CH32V407):I3C/I3C_DMA_Controller`、`EVT(CH32H417):I3C/I3C_Controller_Check_ZeroIBI`、`EVT(CH32H417):I3C/I3C_DMA_Target`。 |
| CAN / CAN FD | 2台での送受信、filter、bus-offからの復帰。transceiver・終端抵抗と対応形式を説明する。共通`HardwareCAN`の型だけでなく実際のdriverが必要。 | `ESP:ESP32/examples/TWAI/TWAItransmit`、`ESP:ESP32/examples/TWAI/TWAIreceive`、`EVT(CH32V307):CAN/Networking`、`EVT(CH32L103):CAN/CANFD`。 |
| I2S / SAI / DFSDM | tone出力、mic収録、codec loopback、デジタルfilter。USB Audioの生成データと区別し、DMAとaudio bufferのAPIを設計する。 | `ESP:ESP_I2S/examples/Simple_tone`、`ESP:ESP_I2S/examples/Record_to_WAV`、`EVT(CH32V307):I2S/I2S_DMA`、`EVT(CH32H417):SAI/SAI_Play`、`EVT(CH32H417):DFSDM/DFSDM_I2S_Audio`。 |
| ファイルシステム・SD | ファイル作成・追記・読み戻し、ディレクトリ、取り外し、満杯時の扱い。SPI / SDIO / SDMMC / eMMCのblock転送と、ファイルシステムの採用を分けて決める。 | `ESP:SD/examples/SD_Test`、`ESP:LittleFS/examples/LITTLEFS_test`、`EVT(CH32V307):SDIO/SDIO_SD_FATFS`、`EVT(CH32H417):APPLICATION/FATFS_eMMC`。既存`MSCSdCard`はファイル操作の例ではない。 |
| USBストレージとファイルの共有 | Host MSCからファイルを読む、SDをDevice MSCとして公開する際の所有権切替。PCとスケッチが同時に同じFSを書き換えない構成を決める。 | `ESP:USB/examples/USBHostMSC_Test`、`ESP:SD_MMC/examples/SD2USBMSC`、既存 `MSCBlockDump` / `MSCSdCard`。FSとHost側block deviceの接続が前提。 |
| 更新・bootloader連携 | ファイルからの更新、USB DFU / Firmware MSC、失敗時の復旧。書き込み範囲、イメージ検証、boot手順を確定してから例にする。 | `ESP:USB/examples/FirmwareMSC`、`ESP:Update/examples/SD_Update`、`EVT(CH32V003):USART_IAP`。既存`DfuRuntime`による更新側への移行と、実際の書き換え処理を区別する。 |
| 外部メモリ | QSPI FlashのID・読み出しからmemory mapへ、FMC / FSMCのSRAM / SDRAM、PSRAMへ進む。起動時設定・リンカ・DMAが参照できる領域を決める。 | `EVT(CH32V205):QSPI/QSPI_FLASH`、`EVT(CH32H417):QSPI/QSPI_MemoryMap`、`EVT(CH32H417):FMC/SDRAM_16bit_DMA`、`EVT(CH32V407):PSRAM/PSRAM`。 |
| カメラ・表示 | DVPからのframe取得、SPI LCD、LTDC表示、GPHAによる描画。sensor / panel driver、frame bufferとメモリ要件を定義し、その後USB Videoへ実映像を渡す応用を作る。 | `ESP:ESP_Video/examples/dvp_camera`、`EVT(CH32V307):DVP/DVP_TFTLCD`、`EVT(CH32V103):SPI/SPI_LCD`、`EVT(CH32H417):LTDC/LTDC_Display`、`EVT(CH32H417):GPHA/GPHA_M2M_WithLCD`。既存`VideoCamera`はテスト画像の例。 |
| 精密な波形入出力・PIOC・ARGB | WS2812、IRの送受信、1-wireを題材にし、PIOC実行codeや専用driver、DMA / タイマとの関係を整理する。ESP32 RMTのAPIの移植とは分ける。 | `ESP:ESP32/examples/RMT/RMTWrite_RGB_LED`、`EVT(CH32X035):APPLICATION/WS2812_LED`、`EVT(CH32X035):PIOC/PIOC_NEC`、`EVT(CH32X035):PIOC/1_Wire`、`EVT(CH32X315):ARGB/Gradient`。 |
| CRC・乱数・hash | CRCの既知データ検算、RNGの失敗処理、採用した暗号libraryによるhash計算。`random()`と鍵生成用乱数を混同しない公開窓口を検討する。 | `ESP:Hash/examples/SHA2`、`EVT(CH32V307):CRC/CRC_Calculation`、`EVT(CH32V307):RNG/RNG`、既存 `RandomNumbers`。CRC周辺回路だけで暗号hashを実装できるとは扱わない。 |
| 電源・保護・診断 | PVD通知、電源低下からの復帰、WWDG、Flash / RAM ECC診断。通常のIWDGやリセット理由の例と分け、保護設定の寿命と回復手順を設計する。 | `EVT(CH32V003):PWR/PVD_VoltageJudger`、`EVT(CH32V003):WWDG`、`EVT(CH32M030):FLASH/FLASH_ECC`、`EVT(CH32H417):ECDC/RAM_Block`。 |
| clock・RAM実行・高性能コアの資源 | clock出力・校正、RAM実行、cacheとDMAの整合、IPC / HSEMによるコア間データ交換。コアの起動・クロック設定との境界、共有メモリと同期APIが前提。単独コアのTaskKit例で代用しない。 | `EVT(CH32V003):RCC/MCO`、`EVT(CH32M030):RCC/HSI_Calibration`、`EVT(CH32X035):RunInRam/RunInRAM_Select`、`EVT(CH32H417):CPU/ICache`、`EVT(CH32H417):CPU/IPC`、`EVT(CH32H417):CPU/HSEM`。 |
| 特殊な高速・専用インタフェース | UHSIF転送、SerDes、SWPMIの最小通信と相手側の例。必要なボード・相手機器が用意できる用途から、専用driverとAPIを検討する。 | `EVT(CH32H417):UHSIF/UHSIF_SLAVE`、`EVT(CH32H417):SerDes/FullDuxTrans`、`EVT(CH32H417):SWPMI/SWPMI_SwpCard`。 |

済み（表から外した）: 通常 ADC の連続取得（CH32RVAdcStream）、タイマ入力（CH32RVTimerInput）、RTC、sleep / standby、フラッシュへの設定保存（`FlashSettings`）、touch 入力（`TouchRead`）。

## USB

- [ ] **H417 6-2 の usb-media（SS のオーディオ）**: 等時のパケットが 125 µs ごとなのに FIFO が 4 パケット（0.5 ms）だった
  のを 4 ms にし、試験もパケットの数を速さに合わせた。「スピーカーの再生のあと固まる」は試験の正規表現の誤りだった
  （AUDIO の 5 つの数に合っていなかった。OEP 越しの core 1 の dbg regs で、loop が回っていることを確かめた）。今は 3 回中
  2 回通る。残り: マイクのランプが 200 ms に 0〜5 か所、4 サンプル（1 パケット）だけ戻ってまた進む形で途切れる。同じパケットを
  2 回送った形。USBSS の等時の IN は task から 1 パケットずつ準備するので、125 µs に間に合わない瞬間に前のバッファーが送り
  直されている疑い。直すなら、オーディオが chain（最大 16 パケット）で先の数パケットを並べて準備する形にする。
  → 2026-11-14 の続き: 原因は 2 つだった。(1) USBSS は等時 IN の完了を DMA がデータを読む前に知らせることがあり、1 面の
  送信バッファーを次のサンプルで上書きしていた（重複の形）。オーディオの送信を 2 面の交互にして消えた。(2) 残りは「ホストが
  Transaction Error（-EPROTO）と報告する 0 バイト＋1 パケット分の抜け」で、間のハブの GET_PORT_ERR_COUNT と完全に相関する
  リンクのビットエラーだった（起動ごとのリンクの学習で、悪い回は毎秒数十）。デエンファシスを EVT の 0x300 から 3.5 dB に
  し、等時の IN で ERDY_AUTO と EOB_MODE を外して（RM・EVT どおり）、悪い学習は 30 回中 0、抜けは 1 回あたり約 0.1 に
  なった。試験は、ホストがエラーと報告したパケットの所だけ抜けを許す（1 % まで、数は audio_capture_bad_packets）。
  残り: 準備が遅れた瞬間の競合（loop に 150 µs の待ちを入れると増える）は、2 段の予約（Core の transfer と全 DCD）が要る。
  begin() は成功するのに lastError が DescriptorTooLarge のまま残る件は直した（9f24011b。インターフェースを開く走査の打ち切りを
  Video が失敗と読んでいた。6-2 で usb-media のあと None）。
- [x] **6-2（H417）の SPI の線でビットが化ける（11-13 から）**: 原因の 1 つは直した。CS が SCK の隣の線で、SCK の縁を拾って
  Low の途中に短い High が入っていた（softspi で 40 ビットが 16 + 23 に割れる）。CS をプローブの上で SCK からいちばん遠い空き線に
  して直った（8004aa8c）。残り: spi の契約で、9 区間のうち 1〜3 区間で 3〜4 バイト目からの MISO が線の上で化ける（DUT は線の
  とおりに読んでいる、WireSkein）。モード・ビット順によらず、1 ワード目の後から崩れて MOSI のバイトが混じる形が多い。プローブの
  spi-target の既知の問題（[oep]、2026-11-14）: DMA を使わない形で、送りと受けが同じバッファ W0〜W15 を使う競合が一番の候補。
  DMA の形は configure で panic して、まだ試せていない。arm のあとの待ちは効かない（[oep] の数え直しで 0 ms と 50 ms が同じ程度）
  ので外した。SCK のグリッチフィルタも効果なし。
  → 2026-11-14 夕: 原因は CS の 12.5 ns 以下のひげ（[oep]）。spi-target の CS のフィルタ（25 ns）は oep-probe の main に入った
  （次のリリースから）。その版で DUT の読みは 2 回とも正しく、残りは取り込みの解析だけ。oep-client-python に取り込みの
  glitch_filter_ns が入った（f667aa5、未リリース）ので、リリースされたら ws_capture.stream に 50 ns を渡し、6-2 と他の台で確かめる。
  → 12-20: フィルタ無しで spi の test_spi_contract は 6-2 で 2 回とも合格（DUT の読みも WireSkein も OK）。oep-client 0.0.68 の
  glitch_filter_ns=50 を渡すと、プローブ（今のファーム）が「logic の configure の項目 0x13 は取り込めない」と断るので戻した。
  → 12-20: 断られたのは値のほう（[oep]: P4 / P4X のパッドのフィルタは 25 ns だけ。0 か 25 以外は 0x13）。spi 契約の RATE の
  取り込み 9 つに 25 ns を渡し（取り込みの capture.json に 25 が残る）、6-2 の spi 11 PASS・2 SKIP、v203c8t6 の spi 8 PASS・
  5 SKIP、6-2 と v003f4p6 の softspi 6 PASS・7 SKIP。
  同じ 2 回で test_spi_hw_cs が落ちた件は試験ではなく ch32rv 0.64.0 の不具合: `ch32rv arduino monitor` を開いている途中で閉じると
  約 21 秒残る。その間に開いた次の monitor の fixture UART が unavailable（0x04）で止まる。case で即 SKIP する試験（test_shift）の
  次の試験がこれで落ちていた。arduino-cli monitor を 3 つ並べるだけで 3 回とも再現した（M2 の残りが消えるのを待てば通る）。
  [ch32rv] が 2 つとも直した: monitor は開いている途中でも EOF ですぐ終わる。broker は、去るクライアントが plan した
  fn を、ほかのクライアントがまだ使っていれば外さない（probe の plan は broker の 1 つの session を全員で共有していて、去った M2 が
  fixture UART を外すと M3 の TX まで外れていた。これが unavailable の正体）。6-2 で、0.64.0 では再現し、新しい版では 3 回とも通った。
  リリースの前にコアの経路で確かめた（[ch32rv] の bbb838f を CH32_TEST_CH32RV で差し替え）: 6-2 の spi が 2 回とも全部通る
  （11 PASS・2 SKIP。test_spi_hw_cs は NSS の PF4 がプローブの線に無いので SKIP。12-19 より前と同じ）、softspi も PASS。
  1 回の時間は 146 秒 → 49〜61 秒。ch32rv 0.65.0 で解決（bbb838f と同じ）。同梱を 0.65.0 にし、同梱の版で 6-2 の spi が
  11 PASS・2 SKIP（53 秒）。
  6-2 の softspi は 12-20 に全部 PASS（12-19 の全台試験の test_spi_slave・peripheral の失敗は、同じ日に直した EXTI のベクタの分）。
- [x] **X035 の USB ホストで、Pico の HID の 2 つ目のレポートを 2 秒読みに来ないことがある**（usb-peer-host）。ホストは押下を受け
  取っている（`H CONSUMER 233 p`）のに、相手の送り終わり（ACK）が 2 秒来ない形。相手の待ちを 2 秒にした後で 1 回（11-14 04:48）、
  そのあと 18 回続けて PASS（14 回のくり返しを含む、2026-11-14）。HCD のトグル違い・NAK・無応答・ポーリングの止まりを数える計測
  （割り込み IN の結果の種類ごとのカウンタと `hcddbg`）で 14 回回したが出なかった。次に出たら同じ計測で、止まった 2 秒に何が
  増えるか（トグル違い: ホストの ACK が届いていない、NAK: 相手側、増えない: ホストがポーリングしていない）を見る。 12-20 に 6 回続けて合格。
  12-20 に負荷で詰めた: キー 2 つの押し離し・マウス・コンシューマの押し離し・LED の SET_REPORT を 150 周続けて、2 つ目の
  レポートの取りこぼしは 0（本体の試験も合格）。閉じる。

CH32RVUsbDevice / CH32RVUsbHost は自作のスタック（[ADR-0012](docs/adr/0012-usb-stack.ja.md)）。全系列のドライバはあり、実機で確かめたのは X035、H417、V407（HS）。

- [ ] 新しい系列の実機確認（ベンチの DUT の USB 端子を配線してから）。HSI から作る 48 MHz の精度、V103 の EP4〜7 の
  自動トグル、HS の PHY と HSE。第2世代 USBHS（V467、X305、V205）と X315 の USBSS はビルドだけ（V407 は HS で確認済み。X315 の USBHS は 2026-11-20 に Pico と usb-peer / usb-peer-host が通った。HS ではなく Pico の FS）。
- H417:
  - [ ] USBHS のドライバ。PB8 / PB9 が SWD と兼用なので、デバッガを外した状態での確認が要る。
  - [ ] UART ISP（PB6/PB7）: ソフトのリセットでは入らなかった（docs/dev/h417-bench.ja.md）。電源の入れ直しは未確認。入れるかどうかは別に決める。
  - OEP の probe にする件は、コアの側は入れた（84b57b0）。oep-probe-arduino への依頼は 2026-10-21 に dev-oep のセッションへ送った（向こうの状況は未確認）。
  - [ ] UHSIF（docs/dev/h417-uhsif.ja.md）: CH32RVUhsif と CH32RVLogicCapture の `begin(CH32RVLogicUhsif::Data, rate)`。SRAM へは
    200 MS/s まで抜け無し。PC へ USB SS で流すと 133 MS/s まで抜け無し、200 MS/s は約 1 割落ちる（USB の処理が
    100 MHz の V3F、2026-11-11）。残り: H417 の V5F への移行のあとに測り直す、CH32RVLogicCapture に PC へ流すための
    深いリング、速い信号での確かさ、外部クロック・トリガー・出力・8 / 32 ビット幅、自動の試験。
  - [ ] WeAct LogicAnalyzerV2（CH32H417、https://github.com/WeActStudio/WeActStudio.LogicAnalyzerV2）で、このコアの
    スケッチを動かす。入手予定（2026-11-11 時点）。どちらの形にするかは未定。
    - 入力の D0〜D15 は UHSIF の PORT16〜31（RM の表 9-33）。GPIO の DMA ではなく UHSIF で取り込んでいる。WeAct は WCH の
      `libUHSIF.a` を使うが、このコアでは自前のレジスタ設定で取り込めた（上の UHSIF の項）。
    - **案 A: ユーザー領域（slot 2）に乗せる。** WeAct の IAP（0x0〜0x6000）が、電源を入れるたびに slot を選んで飛ぶ。
      ロジアナ（slot 0）と DAP（slot 1）は残る。要ること:
      - リンク先を 0x09E000（V3F は 104 KB まで。V5F の分を使わないなら 304 KB）にするボードの定義。
      - CH32RV_FLASH_STORE を slot の中に置く。今は FLASH の末尾で、WeAct の設定の領域（0x0EA000〜）と予約の領域を壊す。
      - VIO18 の内部の LDO を触らない（外の電源で 1.0〜3.3 V を作っている。例のアプリは VSEL_VIO18_MODE5）。
      - PC6 は SWPMI の TBYP を立てる。
      - 抜け道をコアの側で持つ: KEY（PE1）の 2 秒長押しで 0x2017FFF0 に `0x736C7400 | slot` を書いてリセット、
        CDC のボーレート 2048 で `0x69617021`（IAP に入る）。RAM の末尾 16 バイトは空ける。
      - 書き込みは WeAct の CLI ツール（`-f <bin> -b 0809E000`）。IAP の手順は非公開。H417 の SWD は USB 2.0 の線
        （PB8 / PB9）と兼用で、アプリも SWD を切るので、実際には使えない。
      - IAP の領域、特に 0x5FF4 の UID の写しには触らない（不一致で IAP が自分を消す）。
    - **案 B: チップ全体を乗っ取る。** フラッシュも RAM も全部使え、このコアの普通の書き込み経路（DFU、USB）で回せる。
      要ること:
      - SWD で書く。PB8 / PB9 が USB 2.0 の線なので、評価ボードと同じく線を切るなどの手が要る。
      - 元に戻せるように、最初に SWD でフラッシュ全体（960 KB）を読んで保存しておく。WeAct のリポジトリにあるのは
        各 APP の bin だけで、IAP の bin は無い。同じチップへ書き戻すなら UID の写しも一致する。
    - 判断の材料: PC 側アプリ（U3LogicAnalyzer）の調査が wireskein の docs/instruments/weact-u3-logic-analyzer.ja.md
      にある（2026-11-11）。sigrok の改変版（GPL-3.0）、USB は 1a86:5537 のバルクで、生のサンプルが流れる。保存は普通の
      .sr で、WireSkein で読める。ファームの更新は HID（1a86:fe17）。
- **USBSS の host（H417）を実装する**（2026-10-28 にユーザーの依頼。後回し）。常設ベンチ（tests/BENCH.ja.md 7 章）で、SS の試験を
  H417 どうしで組むために要る（DUT が device のとき相手の H417 が host、DUT が host のとき相手の H417 が device）。
  - 材料: EVT `USBSS/HOST/Host_SS_Access_Sector`（ほかにハブ経由の 2 例）。`Common/ch32h417_usbss_host.c` がリンクの初期化と
    LMP の割り込み（PORT_CAP → PORT_CFG → PORT_CFG_RES で接続、RX_DET で切断、warm reset で初期化し直し）、
    `ch32h417_enum.c` の `U30HostCtrlTransfer` が SETUP / データ / STATUS の各段（`UH_TX_CTRL` / `UH_RX_CTRL`、
    シーケンス番号と burst の数、NRDY のあと ERDY を待って送り直す、STATUS の前に 1 ms の待ち）。ソースで読める
    （`libRV3UFI.a` は U ディスクのファイルシステムで、使わない）。
  - 要るもの: (1) 新しい HCD（`CH32RVUsbHcd` の 2 つ目。今は USBFS だけ）。リンクの割り込み、転送、シーケンス番号、
    ERDY / NRDY。(2) host の列挙の SS 対応（EP0 の 512 バイト、BOS、SET_SEL、SET_ISOCH_DELAY、エンドポイントの
    companion 記述子と burst、速さの値 SuperSpeed）。(3) USBHS の host（SS の口の USB 2.0 側。今は無い）は別の項目にする。
  - 確かめ方（2026-10-28 に決定）: 作る間は市販の USB 3.0 のメモリで手作業の試験（host の MSC クラスで読む。EVT と同じ形）。
    安定したら、H417 どうしのピア試験にする（H417 は 2 台を追加で確保中）。H417 の HS の線を切り離す部品も確保中で、
    切り離せば SWD で書き換えられる（SS の口を挿したままでも DFU に頼らない）。
- [ ] ファイルシステム（docs/dev/filesystem.ja.md）の残り: FAT を NOR に載せる摩耗分散の層、
  littlefs の設定（block_cycles、媒体の大きさ）を変えたときの値。
- [ ] IP（docs/dev/network-stack.ja.md）の残り: V317 の実機。V203RB は WCH-Link 一体型のボード（wchlink://BC5F4B9807F7）で eth が通った（2026-11-13、tests/.env の記録、今の `OEP_PORT_MEMO_<serial>`）。V208 の USB(ベンチの暫定配線では PC につながっていない)。
  V307 のチップのリビジョン 0x20 の回避策。対象の系列の USB デバイスのドライバで NCM を実機で確かめる。HTTP サーバー、MQTT / HTTP のクライアント。
- [ ] スタックの予約（Stack Size メニュー、既定は RAM の 16 分の 1、2026-11-14）より深く使うコードは、ヒープを黙って上書きする（Stack Check メニューを On にすると、はみ出しでリセットし、次の起動の resetReason() が panic になる）。TLS は、セッションの間 `_sbrk` に sp から 6 KB の余白を求めさせて直した（2026-11-03。V307 の 224k_96k の MAC エラーは、きれいなメモリー不足に変わった。H417 の HTTPS はそのまま通る）。ほかに深いスタックを使うライブラリが出たら、同じ `ch32rv_heap_stack_margin` を使う。
  V307 の eth の試験の HTTPS は、224k_96k でも 192k_128k でもメモリーが足りない（試験のスケッチが大きい）。HttpsGet・MutualTlsClient は
  192k_128k で通る（2026-11-20 に lwIP の送信用のヒープを 20 KB にしてから）。試験のスケッチを収める工夫（`MBEDTLS_SSL_IN_CONTENT_LEN` の縮小と
  max_fragment_length）は、必要になったら。

- [x] EspUsbDevice との差の残り（Info の例 3 本は 2026-11-20 に済み: UsbBringUpCheck・UsbConsole を移植、DescriptorDump は既にあった。MidiEcho・CompositeCdcMidi・ReconfigureVendor・MscCdcBlocks・FirmwareCDC も移植。FirmwareHTTP（ESP の WebServer と
  HTTPUpdateServer に頼る）の代わりに、HTTP から取ってくる Update の HttpUpdate を足した（V307 で確かめた）。AudioPlayback（形を複数）はこちらが 1 つの形なので AudioSpeaker で足りる。CdcConsole と VendorEcho は
  SerialUSBEcho と VendorBulkPeer が同じことを示す。M5 と P4 の例は板に固有）:ホストの Audio / Video / Network、複数リスナー、キュー、64 ビット LBA、CCID の追加 API。
  → 2026-11-20: 例を数え直した。EspUsbDevice の 45 本のうち、こちらに無いのは M5 の 3 本・P4 の 2 本（板に固有）、AudioPlayback・CdcConsole・
  VendorEcho・FirmwareHTTP（上の理由）、UsbNetwork（Network の UsbNcmNetwork）だけになった（FirmwareVendor・FirmwareBootMode を足した）。
  複数リスナーとキュー: 12-18 に作ると決定（ほかの判断待ちの確認が全部済んでから作業に入る）。デバイス側にも CH32RVUsbHost と同じ形のリスナー（add*Listener / removeListener、1 つの
  出来事に 4 つまで、足さなければ費用 0）を足す。合わせる相手は自前のホスト側で、EspUsbDevice のキューと専用タスク（RTOS 前提、RAM を使う）は
  入れない。64 ビット LBA は 2 TB を超える媒体が要る。
  → 2026-12-17: CCID の公開関数は EspUsbDevice（b544557）と同じ並びで差は無かった。64 ビット LBA は EspUsbDevice の MSC も 32 bit
  （begin(uint32_t blockCount, ...)、read10 / write10）なので、合わせる元が無い。残りはデバイス側のリスナー（12-18 に決定、作業はほかの確認の後）とホストの等時。
  → 2026-12-18: デバイス側のリスナーを入れた（207424b3・efcb9c7d）。バス・制御要求・CDC の 2 つ・キーボードの 2 つ・ベンダー HID の 2 つ・MIDI。
  使わなければ 0〜4 B、X035 で最初の 1 つが flash 約 460 B・RAM 約 170 B。x035c8t6-pico と h417qeu6-pico で usb-peer / usb-peer-input /
  usb-peer-classes / usb（h417）が合格。試験の途中で、まとめた HID で ID を宣言する custom にキーボードの ID 1 が付き、LED が custom に渡る既存の
  不具合を見つけて直した（宣言した ID を使う、ID の無いものは空き ID、重なりは begin() が ReportIdConflict）。残りはホストの等時だけ。
  → 12-20: 「ホストの等時」は 11-20 の一覧（ホストの Audio / Video / Network）の書き写しの残りだった。ホストの Audio（UAC1 / UAC2）・Video は
  11-22 に入り、usb-peer-host-media（音の取り込みと再生、ビデオの受け取り）が 12-19 に V407 で PASS。差は残っていないので閉じる。
- ホストで未対応（等時のオーディオ・ビデオは 11-22 に実装済み）: ハブ越しの低速デバイス（PRE PID の実機確認）、split の CLEAR_TT_BUFFER、第 1 世代 USBHS の split。V103（旧 USBFS）と
  第 1 世代 USBHS（V30x）のホスト、HS のハブの先の FS・LS（split）は 2026-11-17 に実装（ビルドのみ）。第 2 世代 USBHS の
  ホストは V407 で HS を確認済み（2026-11-11）。
- [x] ESP への修正依頼（12-19 に [EspUsbDevice]・[EspUsbHost] へ送った。直ったら CH32RV との対向で確かめる）: EspUsbDevice（EspUsbDeviceCcid.cpp:29-33）と EspUsbHost
  （EspUsbHostCcid.cpp:31）の CCID のメッセージ番号が CCID 1.1 の 6.1 節と違う。正しくは Escape 0x6B・IccClock 0x6E・T0APDU 0x6A
  （ESP はどちらも Escape を 0x6e、デバイスは T0APDU 0x6b・IccClock 0x6a）。ESP どうしでは通るが、Pico の TinyUSB や PC の
  CCID ドライバーとは Escape が通らない。こちらのデバイスは 2026-12-19 に直した（27283874、ホストは最初から 0x6B）。
- [x] usb-peer-host-input を ESP32-P4（HS）でも流す（2026-12-20）。相手は host_input/peer_s3（EspUsbDevice 3.4.0、Pico の
  descriptor0 をバイト単位で同じに展開）。IN が 6 本要るので P4 だけ（S3 は 4 本で飛ばす）。HID に割り込み OUT が無いので
  output は SET_REPORT で届く。v407weu6-yd-p4 で 3/3 PASS、回帰に v205rct6-pico・nano H417（CH32RV の相手）で PASS、
  P4 の usb-peer-host も PASS。途中で見つけた CH32RVUsbHost の不具合を直した: `setKeyboardLeds()` が LED の output の無い
  NKRO のコレクション（ID 4）にも SET_REPORT を送り、EspUsbDevice の STALL で boot キーボードに届く前に false を返していた。
  storage は MSC の複数 LUN が向こうで保留なので Pico と CH32RV の相手だけのまま。
- UIAPduino のソフトウェア USB（rv003usb）をアプリモードでも動かす件は、未実装の機能の「ソフト USB の残り」。

## USB PD ソース（CH32RVUsbPd）の実機確認

（2026-10-28）PD の試験は基本は手作業。常設ベンチに置くなら X035 どうしで、片方の CC の抵抗を外してソースにし、シンクとソースのピア試験にする（tests/BENCH.ja.md 7 章）。

ソース（`USBPDSource`、`CH32RVUsbPdSource`）は実装済み（ビルドとフレームの単体試験まで）。残りは実機での確認。
- X035 どうしの対向（シンク `USBPD` ⇔ ソース `USBPDSource`）。ソースにする WeAct の板は CC の 5.1 kΩ（R4 / R5）を
  外す（回路図では SB2 / SB3 で PC14 / PC15 につながる Rd。実物で確認）。試験のスケッチは両方のコールバックを
  登録して明示的に true を返す。
- 確かめること: Rd の検出と向き（表裏）、固定と PPS の契約、Get_Source_Cap、Soft_Reset / Hard_Reset、PPS の途絶
  （15 秒）、Reject（名乗っていない電流）、取り外し、コールバックが false を返したとき（VBUS: 接続しない、電圧:
  Hard Reset で 5 V に戻る）。
- 実際の電圧が出ているかは範囲外（基板側の仕事）。

## 系列で限られているもの

[ペリフェラル対応表(family別)](docs/reference/peripheral-support.ja.md) の ○ / ◐ の中身と、[未実装の機能](docs/reference/unimplemented.ja.md)。

- [x] V20x の zero-wait でない flash（12-20 閉じる: 残りだった V203RB / V208 の Flash / RAM Split を 5ddb794b で入れた。2026-12-04 ユーザー: 状況を調べて TODO に。ch32fun の examples_v20x/extendedflash が使って
  いる）。調べたこと:
  - データシート（CH32V20x_30xDS0、表の注 1）: 表の flash の容量は zero-wait の領域（R0WAIT）。zero-wait でない領域は、V203RB が
    480K − R0WAIT、ほかの V203 が 224K − R0WAIT。例えば V203C8T6 は 64K + 160K、V203C6 / F6 は 32K + 192K。V203RB と V208 は
    オプションバイトの USER[7:5] で zero-wait を 128 / 144 / 160K に選ぶ（device-data の memory_configs.csv。V208 の全体の大きさは
    データシートの注に無く、ch32fun も V208 を V203RB と同じ 352K の EXT にしている）。
  - RM（CH32FV2x_V3xRM 32.1・32.2）: 消去の関数は zero-wait の領域に置くこと。120 MHz を超えるときの flash の操作は HCLK を半分に
    する手順が要る。zero-wait でない領域からの実行の遅さは ch32fun の例が測る（SysTick で同じ関数を比べる）。
  - ch32fun: リンカの EXT（V203 の C8 系は 0x08010000 から 160K、C6 系は 0x08008000 から 192K、RB 系は 0x08020000 から 352K）に
    `section(".external")` で関数を置き、像を 2 つに分けて書く（cv_flash_ext）。
  - このコア: boards.txt の upload.maximum_size は zero-wait の容量だけ（V203C8T6 は 65536、V203RBT6 は 131072）。リンカに EXT は
    無い。Flash / RAM Split のメニューは V303・V307 にだけあり、V203RB・V208 には無い。
    12-20 済: V203RB・V208 に Flash / RAM Split（128K+64K 工場・144K+48K・160K+32K、USER [7:5]、起動時に合わせる）を入れた。
    V203RBT6（4-3、WCH-Link 一体型）で memory と flash のケースが 3 つとも PASS、getRamChipSize() の実測が 32768 / 49152 / 65536、
    far が 327680 / 360448。最後に工場の 128K+64K に戻した。V208 はビルドのみで far は 0（全体の大きさが不明）。
    ついでに既存の不具合: 分割メニューのある板で、分割の無い型番（V303CBT6 / RBT6、V407KEU6）の flash_far_size にメニューの値が
    入っていた（型番の行に無いキーはメニューが決める）ので、型番の行に 0 を書くようにした。X315 も zero-wait だけを使う
    （docs/reference/support-status.ja.md）。
  - 2026-12-04 実験: V203C8T6 で 224K の終わりまで読め（その先は読み出しが失敗）、V203RBT6 で 480K の終わりまで読めた。
    スケッチから消して書けた（ch32rv の書き込みは「flash の範囲の外」と断る）。データの読み出しは 1 語 9.3 クロック（zero-wait
    は 1.5）、そこに写したループの実行は約 36 倍遅い（144・96・48・8 MHz でクロック数は同じ）。→ データの置き場として
    `CH32RV_FLASH_FAR_STORE` / `CH32RV_FLASH_FAR_SIZE` / `ch32rv_flash_far_size()` を入れた（リンカの FLASH_FAR、
    ch32rv_flash の範囲を延ばす。flash のケースで V203C8T6・V203RBT6 が通る。160K を端まで書けた。書き込み直しで残る）。
  - Erase All（`ch32rv erase --all`）では外も消える（V203C8T6、2026-12-04）。
  - 定数を置く `CH32RV_FLASH_FAR_CONST` を入れた（2026-12-04）: 8 KB の表を V203RBT6 の 0x20000 に置き、WCH-Link で書いて
    スケッチが食い違い 0 で読めた（同梱の 0.50.0 も、[ch32rv] の 164d42e も WCH-Link では書ける）。OEP の経路は [ch32rv] の 164d42e
    で窓が広がる。OEP（V203C8T6）でも、[oep] の修正版のプローブ（遅い lw の後の read_block の fault を直したもの。0.0.67+9f2c41b、ほかのプローブは 537a414 のまま）と 164d42e で、
    外側の 8 KB を含む像が verified で書け、スケッチが食い違い 0 で読めた（同梱の 0.50.0 は「outside the flash window」で断る）。
    → 同梱を ch32rv 0.51.0 に上げ、文書を「OEP のプローブはファームウェア 0.0.68 以降」に直した。常駐のプローブは [oep] が
    全部 0.0.68 に焼き直した。同梱の 0.51.0 で V203C8T6 の OEP から外側の定数を含む像が verified で書け、スケッチが食い違い 0 で
    読めた。flash のケースも通る。
  - 残り: 
    ~~V203RB / V208 の Flash / RAM Split のメニュー~~（12-20 済、上の記録）。
    推奨案（12-20、合意済み・5ddb794b で実装）: V30x と同じ作りで、V203RB / V208 に Flash / RAM Split を足す。項目は zero-wait 128K（工場）・144K・
    160K（USER[7:5]、device-data の memory_configs.csv）。各項目で upload.maximum_size を zero-wait の大きさ、flash_far_size を
    480K − zero-wait にし、起動時に USER を照らす今の ramsplit_user の仕組みをそのまま使う。V208 はベンチに無いので V203RBT6 で
    確かめる。
  - 12-19: Split の無い型番などを調べた。V205 はデータシートの「zero-wait」が CPU のクロックの話（40 MHz まで待ちなし）で、
    別の領域は無い（全体 256K）。V30x は 256K+64K の型番と V317 だけ（注 1）で、既に入っている。V407 / V467 は 992K のうち
    zero-wait の残り（1.4.2。KEU6 は 480K で全部 zero-wait、parts.csv の code_flash_total_bytes）→ FLASH_FAR に入れた。
    flash の試験に CH32RV_FLASH_FAR_CONST の 4 KB の表（書き込みの道具が書く）の段を足し、V407（480K）・V203C8T6（160K）・
    V307VCT6（224K）・V203RBT6（352K）で PASS。V208 はベンチに無い。
  - V30x の Split のある型番も入れた（2026-12-04）: V307VCT6 で 0x08077FFF までスケッチから消して書け、0x08078000 への書き込みは
    例外（読み出しはその先も消去後の値に見えるが、フラッシュではない）。メニューの項目ごとに 480K − flash。flash のケースが通る。

- [ ] X305 / X315 の Wire（プルアップの配線が要る）と、既定以外の route。V205 は常駐ベンチの v205rct6-pico（PB9 / PB8）で wire の 3 件が通る（2026-11-14）。V205 は LinkE の接続で s0 が壊れるので、結果はリセットごとに 1 回だけ読む。
- [ ] V20x / V30x の ADC の校正値（EVT の Get_CalibrationValue）。V307 ではその値が 1728 で、当てると VDD が 2.64 V になり不自然（当てない今は 3.19 V）。外部の電圧計と照合して決める。
- [ ] クロック: H41x と X305 の CPU Clock のメニュー、HSE、USB を各項目で確かめること。→ 2026-11-17: H41x に CPU Clock（V5F / V3F が 400/100・200/50・25/25 MHz。F_CPU は CPU Core の選ぶコアのもの）、X305 に X315 と同じ 240 / 20 MHz、M030・X3x5・V4x7 に Clock Source（HSE）を入れた（ビルドのみ）。実機で selfcheck（time_rate・clocks・clock_source）とselfsys を各項目で流すこと。→ 2026-11-14: H41x（CPU Clock のメニューは無く、CPU Core × Clock Source）は nano で V5F / V3F × HSE / HSI の 4 つとも selfcheck・selfsys が PASS。USB は nano に相手が無いので未確認。→ 2026-11-20: h417qeu6-pico の USB SS（PC）で、V5F / V3F × HSE / HSI の 4 つとも usb-ss-iso のベンダーの 3 件（halt・
  ポートのリセット・大きさ）と等時の alt 1〜3 が通る。48 パケットの alt 4 / 5 は V3F（100 MHz）で間隔が空になる・短くなるものが出る。
  （H41x の CPU Clock のメニューは今は 400 MHz の 1 つだけ。）X305 はベンチに無い。L103 の 72 / 96 MHz にも OEP probe（P4X、0.0.67）から接続できる（2026-12-01、[oep]）。
  → 12-20: Clock Source = HSE（crystal）を実機で: V407（v407weu6-yd-p4、25 MHz）は selfcheck・selfsys が PASS、test_clock_source が
  on_hse 1・HSERDY 1、200 MHz で時間の進みも合格。M030（CH32M030G8R7-PMSM）は水晶が立たず HSI で動いた（on_hse 0 を正しく返し、
  time_rate は合格）。板の回路図（EVT の Electric_Fan/DOC_SCH、部品は C・JP・K・P・Q・R・U だけ）に水晶が無いので板のとおり。
  X035 は HSE が無い。残りはベンチに無い X305 だけ。
- PD の他系列（L103 / M103、V205、X305 / X315、H41x、M030 の USBPD0）: 2026-10-22 に入れた（ビルドのみ）。BMC の
  クロックは F_CPU から計算する（EVT の表は 10〜240 MHz。8 MHz の L103 / V205 / M030 で通るかは実機で確かめる。
  試験は `--case pd`）。M030 の USBPD1 は未対応。
- PWM の remap 先と CHxN。TIM8〜10 の PWM は 2026-10-22 に入れた（V30x・V4x7・H41x、TIM1〜5 の端子は奪わない、ビルドのみ。`--case logic` の `logic_pin` でその端子を指定して確かめられる）。
- [ ] SPI のスレーブ（CH32RVSPISlave）の残り（X035 で、プローブの spi-controller が 100 kHz のマスターになる spi.slave が通る。2026-11-05）: ハードウェアのマスターでの上限のクロック、V407（PA7 が RMII と重なる可能性）・H417 の実機、SPI マスターの LSBFIRST が V003 で正しいか（X035 は 2026-11-03 に case spi で、モード 0〜3 と LSBFIRST の transfer16() まで線で確かめた）。
  → 12-20: プローブの spi-controller（上限 750 kHz）をマスターにして、モード 0・16 バイトを段ごとに 3 回、100 kHz〜750 kHz で測った。
  V203（72 MHz）・X035（48 MHz）とも全段で、スレーブが受けたバイト・返したバイト・長さが正しく、オーバーラン 0（README の
  「少なくとも 750 kHz」どおり）。750 kHz より上は、ハードの SPI マスター（2 つ目の SPI か別の石）との配線が要る。H417 の spi の
  スレーブは 12-19 の 6-2 で 2 回とも PASS。V407 は PA7 がプローブの線に無く SKIP（配線待ち）。
  V003 の SPI マスターの LSBFIRST: 12-20 に v003f4p6 で spi・softspi を流して PASS（test_spi_contract はモード 0〜3 を MSB・LSB の両方で
  線の上で判定）。
  → 2026-11-22 に全台の実行（full-20261121-bc2）で照らした: spi::test_spi_contract（モード 0〜3 × MSB / LSBFIRST を線で
  WireSkein）と test_spi_slave（プローブの spi-controller がマスター）は H417・V003・V006・V103・V203・V205・X035・X315 で
  通る（V006 の contract の 1 回の落ちは ready の取りこぼしで、流し直しで通った）。V003 の LSBFIRST と H417 の実機は済み。
  残り: ハードウェアのマスターでの上限のクロック、V407（プローブに PA5 / PA6 / PA7 の線が無く skip）。
  → 2026-11-22 上限を測った（spislave-20261122、scratch の spiladder: プローブの spi-controller で 200〜750 kHz、モード 0 / 3、
  8 バイト × 3 回）: 8 系列とも全部の段で正しく、overruns 0。750 kHz はプローブの max_clock_hz（P4 の spi-controller は GPIO の
  ビットバンギング、[oep]。範囲の外は clamp せず unsupported）。スレーブの本当の上限を測るには、もっと速いマスターが要る
  （[oep] は dedicated GPIO で数 MHz の見込み、予定外。要るなら理由を添えて頼む）か、DUT どうしのハードウェアの SPI。
  同じ日に 8 台の spi の case も全部通った。
- CH32RVAdcStream の複数の端子が 1 つずれていた件（2026-11-05〜07、X035・V003）: begin() の measure() が、数えた DMA を使い切った
  あとも ADC に連続変換をさせて止めていたので、DMA が受け取らなかった要求が 1 つ残っていた。この要求は ADC の電源を落としても、
  RDATAR を読んでも消えず、次にチャネルを有効にした瞬間（ADC を走らせる前）に古い値を 1 個運んでいた（開始の直前に DMA の残り数が
  128 → 127）。adc_halt() で、ADC の DMA ビットを立てたまま捨てる先へ 1 個受け取らせて消すようにした。プローブ無しの試し
  （scratchpad の adcseq3.ino / adcseq2.ino）と periph（x035・v003evt・v006evt）で、2 本の並びが毎回正しい。periph.adc-stream は、
  2 本目の範囲を 1/4・3/4 に、デューティを最初と最後の立ち上がりの間（周期の整数倍）で数えるようにした（V003 の短いバッファでは端の
  半端な周期でデューティが 0.79 に偏っていた）。
- ADC の値の形（2026-11-06）: `analogRead()` は全系列で変換器の値そのまま（arduino-esp32 と同じ）。L103 / M103 の EVT の
  VDDA/2 オフセット補正は `analogReadCalibrated()` だけがかける（補正なしでは約 620 カウント低い、c6657f40）。AdcStream と
  `analogRead()` は同じ値になる。mV を返す関数は作らない（基準は VDD で、コアは VDD を知らない。Vrefint は ±2.5〜7 %）。
  精度は外部の電圧源でのマニュアル試験に回し、periph.adc は 1/4・3/4 で分かれるかだけを見る（v003evt の PC4 は High で
  908 前後に読めたが、プローブの出力は基準にならない）。L103 の実機で両方の値はまだ見ていない。
- CH32V103（v103evt、OEP）の書き換え直後の止まり（2026-11-06）: 別のスケッチから書き換えたあとの最初の起動が、
  SysTick_Handler の mret で不正な命令の例外になっていた（mepc の命令は新しいイメージの mret そのもの）。プローブのリセットが
  ndmreset で、前のスケッチの周辺（SysTick、USART、RCC）が戻らないまま新しいスケッチが起動していた。OEP の reset op を
  システムリセットにして直った（oep-spec f3709f8、プローブ 0.0.51+c7556e3）。その版で v103evt の一通りは、spi.slave と wire の
  ほかは PASS。
- CH32V103 の spi.slave と wire（2026-11-07、v103evt）: どちらもコアではなかった。spi.slave は、プローブの spi-controller が
  エッジの約 300 ns あとで MISO を読んでいたのと、試験の取り込み（10 MS/s）では V103 のホールド時間 25 ns が 0 に見えて WireSkein が
  「どのモードでも読めない」としていたのの 2 つ。spi-controller はエッジちょうどで読むように直り（[oep]）、slave の取り込みを
  40 MS/s にした（V103・X035 で PASS）。wire の n 3 stop 1 は、プローブの i2c-target が書き込みのあとの Sr を読みと取り違えていた
  （[oep] が向きのビットで直した）。
- CH32V103 の spi.slave（2026-11-07）: V103 のスレーブの MISO は、バイトの境目で読み取りのエッジから 0〜25 ns で変わる（データシートの
  th(SO) 15 ns 以上、tV(SO) 25 ns 以下）。40 MS/s の取り込みではエッジと同じサンプルに入る回があり、WireSkein が「どのモードでも
  読めない」としていた。80 MS/s は、コンソールと同時だとプローブの経路の帯域が足りず使えなかった。wireskein 0.0.25 の
  `spi(..., edge_sample="before")` を V103 にだけ付けて、v103evt で 2 回とも PASS（記録には hold_under_sample が残る）。
  プローブの直し（流し続けの DMA の輪を内部 RAM へ、0.0.51+903f88c）のあとも、broker 越しでコンソールと同時の上限は 35 MB/s
  （docs/guide/capture、4ca4a62）。4 本 80 MS/s（40 MB/s）には足りず、その下で間隔が揃う 53.3 MS/s（18.75 ns）は V103 の th(SO)
  15 ns より粗いので、edge_sample は外せない。40 MS/s のままにする。
- 取り込みの帯域（2026-11-07、利用者の提案。今の試験には要らず、速い SPI の試験を作るときに使う）: 選べる速さ、本数ごとの幅、
  取り方ごとの上限、線ごとの解像度（resolution=）、流し続け中の reset-halt の注意は、oep-probe-arduino の docs/guide/capture.ja.md
  「ESP32-P4 / P4X の速さと本数」が正（034eaf9）。ここには写さない。WireSkein は線ごとの間隔と変化点の線を扱え、粗い CS では
  spi() が窓の始まりを 1 サンプル早めて数える（c9ea14e、次の版）。速い SPI の試験の取り方は、その節を見て、その時に測って決める。
- 既定の端子が USB の D- / D+ を兼ねる件（2026-11-07）: 型番を選ぶと 110 か所あった（X035 の小さいパッケージの I2C1 が PC16 / PC17、
  V205 の Serial1・V407 / V467 の Wire が PB6 / PB7、X305 / X315 の Serial2・Wire1 が PD6 / PD7 など）。後の 3 つはデータシートの標準の
  端子で、一律に既定から外すと標準の Wire / Serial が消える。USB を使うかは variant を生成する時点ではわからず（ボードメニューも
  無い）、使うときだけ外す案も成り立たない。既定はそのままにして、variant の見出しに「USB の D- / D+ も兼ねる、USB を使うときは
  別の端子を名指しする」と書くことにした（generate.py の usb_note、12 系列）。
- 型番ごとの既定の経路（2026-11-06）: 系列の既定の経路がその型番に無いとき（端子が出ていない、またはその型番の NRST・SWD・BOOT に当たる）、
  型番を選んだ組み立てでは、その型番が出している経路から同じ規則で既定を選び直す（なければ既定なし。begin() に端子を渡す）。
  ANY は系列の既定のまま。前は型番の ABSENT（経路が 1 本も無い）しか見ていなかったので、V006E8R6 / E8R7・V005E6R6 の
  `SPI.begin()` は NRST の PC5 に SCK を出し、X035F8U6 などの `Wire.begin()` は出ていない PA10 / PA11 に出ていた。
  15 系列の 61 件（emit_misfit_defaults）。SS も同じ経路の NSS にそろえた。既定なしにする案（B）も試作したが、既定の経路が
  系列で決まらないインスタンスはすでに型番ごとに選び直しているので、それとそろう方（A）にした。
- CH32V003 の DUT が、試験の途中で「ソフトウェアのリセット」で再起動することがある（2026-11-06）。UIAPduino（30eda0ea068b
  の v003）で softspi を 7 回流して 2 回。millis() が 2134 → 65 ms、6390 → 5 ms と戻り、起動時の resetReasonName() は
  software。スケッチはリセットを呼んでいない。リセット後のスケッチは試験が設定した端子を忘れ、端子の無い SoftSPI で答えるので、
  「線に何も出ない、読みが 0」で落ちる（v003evt の最初の流しの softspi も同じ形）。どちらも ws_capture の取り込み中で、一方は
  プローブの spi-target を使う最中。DUT の外から（SWIO のデバッグの線、ch32rv の dmseq やブローカー、プローブ）リセットが入る
  道筋を [oep] と [ch32rv] に調べてもらっている。試験の側は済み（2026-11-06）: スケッチは起動で `STARTUP <理由>` を出し、
  run_hardware.py が落ちた case の dut.log から途中の STARTUP を拾って「the DUT restarted」とエラーの頭に付ける
  （tests/sketch_support/README.ja.md）。
  原因はプローブ（[oep]、2026-11-06）: dmseq のために DMCONTROL を読むとき、キャプチャと USB の DMA の負荷で P4 の CPU が
  0.3〜0.6 µs 止まり、rw のビット（長い low）が縮んで V003 は書き込みと読み、DMCONTROL に 0xFFFFFFFF（ndmreset）が入っていた。
  test_spi_contract と同じ組み合わせで 6 往復目に再現。oep-probe-arduino 695d4dc（SWIO の low を線が下がった時刻から数える）で
  144 往復リセットなし。全プローブを 0.0.51+695d4dc にしたあと、softspi は v003（UIAPduino）でも v003evt でも PASS（同日）。
- Wire の読みのあとの repeated START（2026-11-07）: `requestFrom(addr, n, false)` のあとの転送が、ときどき 5（タイムアウト）に
  なっていた（V003・V006・X035）。読みの終わりで CTLR1 に START を立てて予約したうえで、次の start() がもう一度
  `CTLR1 |= START` を書いていた。周辺が予約の START を出して START を下ろすのと、この読んで書き戻す操作がぶつかると、2 回目の
  START を頼んだことになる。予約したとき（_restart_armed）は start() で立て直さず SB を待つだけにした。UIAPduino の V003 で、
  前は 3 回とも落ちたのが 3 回とも PASS、v003evt・v006evt も PASS。
- `analogReference()` はハードウェアに基準電圧の選択が無い。
