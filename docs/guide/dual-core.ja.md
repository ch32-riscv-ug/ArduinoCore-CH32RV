# CH32H41x の 2 つのコアを使う

[English](dual-core.md)

CH32H415 / H416 / H417 には、速い V5F（400 MHz）と、V3F（100 MHz）の 2 つのコアがあります。
何もしなければ、スケッチは V5F で動き、V3F は眠っています。このページは、V3F も使うときのガイドです。

## いつ使うか

- 途切れさせたくない処理（一定間隔の取り込み、モーターの制御、LED の描き替え）を、USB やネットワークから切り離したいとき。
- 時間のかかる計算を、もう一方に任せたいとき。

まず 1 つのコアで書いてください。V5F だけで足りることが多く、2 つのコアを使うと、共有する変数の扱いが難しくなります。

## 始め方

`setup1()` と `loop1()` を書くと、V3F で動きます。書き込みは 1 回です。

```cpp
volatile uint32_t count;       // 2 つのコアで共有する変数。書くのは片方だけ

void setup1() {}               // V3F
void loop1() {
  count = count + 1;
  delay(1);
}

void setup() {                 // V5F
  Serial.begin(115200);
}
void loop() {
  Serial.println(count);
  delay(1000);
}
```

- V3F は `setup()` より先に動き始めます。
- 必要なときだけ V3F を使う、途中で止める、別の仕事に替えるときは、[関数を渡して動かす](#関数を渡して動かす止める)形にします。

## 関数を渡して動かす、止める

`setup1()` / `loop1()` を書かずに `CH32RV.startV3F()` で関数を渡すと、V3F はその関数を 1 回動かし、戻るとまた眠ります。
何度でも渡せます。止めたいときは、関数が自分で戻るように書きます。

```cpp
alignas(16) static uint8_t workerStack[4096];  // V3F のスタック
volatile bool keepWorking;

void worker(void *) {                          // V3F で動く
  while (keepWorking) {
    // 仕事
    delay(1);
  }
}

bool startWorker() {
  keepWorking = true;
  return CH32RV.startV3F(worker, nullptr, workerStack, sizeof workerStack);
}

void stopWorker() {
  keepWorking = false;
  while (CH32RV.isV3FRunning()) {              // 関数が戻るまで待つ
    delay(1);
  }
}
```

- 引数は、関数、関数に渡すポインター、スタックの配列、その大きさ（バイト）です。
- V3F が前の関数を動かしている間は、`startV3F()` は `false` を返し、何もしません。
- 計算を 1 回だけ頼むなら、ループの無い関数を渡し、`isV3FRunning()` が `false` になるのを待ちます。
- **V3F を外から強制的に止める方法はありません。** 戻らない関数や `loop1()` は、リセットまで動き続けます。

## データを受け渡す

| 渡すもの | 使うもの |
|---|---|
| 1 つの数や印（書くのは片方だけ） | `volatile` の変数 |
| そろって読まないと困る 2 つ以上の値 | ハードウェアのセマフォ `CH32RV.hsemTake(ch)` / `hsemRelease(ch)` |
| 「できた」という知らせ、短い指示 | メッセージ `CH32RV.ipcSend(value)` と `CH32RV.onIpcReceive(callback)` |

```cpp
CH32RV.hsemTake(0);            // 0〜29 のチャネルから、自分で決めた番号
x = newX;
y = newY;
CH32RV.hsemRelease(0);
```

読む側も同じ番号で囲みます。囲む時間は短くしてください。割り込みの中では、待たない `hsemTryTake()` を使います。

共有する変数にキャッシュの心配は要りません。

## 守ること

1. **1 つの周辺は、1 つのコアだけが使います。** `Serial` は V5F、V3F で出力するなら `Serial1` のように分けます。`begin()` したコアが、その割り込みも受けます。
2. **USB、ネットワーク、USB PD、休止、ウォッチドッグ、フラッシュへの保存は V5F だけです。**
3. **もう一方のコアを待つループには、`delay(1)` などの休みを入れます。** 休み無しで同じ変数を読み続けると、メモリを取り合って相手が進めなくなります。
4. **`setup1()` / `loop1()` のスタックは 4 KB です。** 大きな配列はローカル変数にせず、外に置きます。

`String` や `new` は両方のコアで使えます。`delay()`、`millis()`、`digitalWrite()`、`attachInterrupt()`、タイマーも同じです。

## 速さの目安

- 同じ計算で、V5F は V3F の 5〜6 倍速く動きます。
- 速く送りたい DMA のバッファには `CH32RV_DMA_MEM` を付けます（V5F の普通の変数は、V5F 専用のメモリに置かれるため）。

```cpp
static uint8_t frame[4096] CH32RV_DMA_MEM;   // 初期値は 0 だけ
```

- V3F だけでスケッチを動かすこともできます（ツール → **CPU Core** → V3F）。このとき V5F は眠ったままで、`setup1()` は動きません。

## 例

- [DualCoreV3F](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreV3F/README.ja.md): V3F で数え続け、V5F が表示する。
- [DualCoreMessages](../../libraries/CH32RV/examples/07.Chips/CH32H417/DualCoreMessages/README.ja.md): メッセージとセマフォでやり取りする。

API の一覧は [CH32RV](../../libraries/CH32RV/README.ja.md#h41x-の-2-つのコアv5f-と-v3f)、仕組みと測定は [CH32H417 のコアの組み方](../dev/h417-cores.ja.md) にあります。
