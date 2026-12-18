# instrumented

[English](README.md)

DUT と外からの刺激・波形の取り込み・電圧の測定が要る契約の置き場です。
case ごとのディレクトリ（`uart/`、`gpio/`、`spi/`、`wire/`、`signals/`、`system/`、`usb/`、`power/` など）に、プローブで線を動かし、取り込んで WireSkein で判定する試験があります。DUT が自分の端子やレジスタを読み返す試験（`selfcheck/`、`selfbus/`、`selfsys/`、`selfapi/`、`selfexti/`）もここにあります。相手は [README](../README.ja.md) のアドレスと記録で決まり、その入口から実行します。
同梱ライブラリの case の説明は [ライブラリの試験](LIBRARIES.ja.md) にあります。
