# sketch_support

[English](README.md)

実機の試験のスケッチの置き場です。case ごとのディレクトリに 1 つずつあり、run_hardware.py が実行のときに out のディレクトリへ stage して使います。Python の試験の置き場には .ino を置かないので、試験を集めるだけで書き込みが始まることはありません。

`common/bench_console.h` が試験のスケッチのコンソールです（run_hardware.py がどのスケッチの横にも置く）。既定は SerialDMSeq で、ビルドが `CONSOLE_UART_RX` / `CONSOLE_UART_TX` を名指すとき（プローブの UART の線 `<口>.tx` / `.rx`。USART を使わない case）は、その端子の Serial になり、モニターはプローブの UART を読みます。DMSeq のモニターはデバッグの線を常に読むので、隣の線（V407 の DAC の PA4 など）に雑音が乗るためです。スケッチは READY を出して指示を待ち、指示で始め、安全に終わります。

どのスケッチも（console/ を除く。console の流れそのものが試験の対象なので）、起動すると `STARTUP <getResetReasonName()>` を
1 行出します。試験の途中で DUT がリセットしたことを、「線に何も出ない」ではなく「DUT が再起動した」として報告するためです。
run_hardware.py は落ちた case の dut.log を見て、ある試験のログの 2 行目以降に STARTUP があれば、エラーの頭に
`the DUT restarted (<test>: <理由>)` を付け、result.json の `restarted` にも残します。1 行目の STARTUP は、コンソールが
開いた時に拾った起動なので数えません。わざとリセットする試験（system、flash）も、落ちたときだけ付くので邪魔になりません。
