# SoftPWMFade

[English](README.md)

[SoftPWM](../../README.ja.md) で、どの端子でも LED を 1 秒かけて明るくし、1 秒かけて暗くします。タイマーの PWM が出ない端子でも使えます。

## 配線

`LED_BUILTIN` のあるボードはそのまま動きます。無いボードでは `PIN_A0`（無ければ `PIN_WIRE_SDA`）の端子に、抵抗（330 Ω〜1 kΩ）を通して LED をつなぎ、反対側を GND にします。別の端子にするときは `LED` を書き換えます。

## 操作

書き込むと、LED が 1 秒かけて明るくなり、0.5 秒そのまま、1 秒かけて暗くなる、を繰り返します。

## API と改造時の注意

- `SoftPWMBegin()` がタイマーを 1 本取ります（取れないと false）。`SoftPWMSetFadeTime(pin, up, down)` で 0→255 と 255→0 にかける時間を決め、`SoftPWMSet(pin, value)` はその時間をかけて値へ向かいます。
- 周波数は既定で 60 Hz、256 段階です。割り込みが 1 秒に約 1.5 万回入るので、ハードの PWM（`analogWrite()`）が使える端子ではそちらが正確で CPU も使いません。

[ビルド規則](../../../../docs/dev/examples-build-rules.ja.md)と[書き込み経路](../../../../docs/guide/upload-routes.ja.md)も参照してください。
