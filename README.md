# mame-tts-esp32

> 🏠 [総合案内](https://github.com/kyoro/tts-esp32) ・ 🫘 **mame**（このページ） ・ 🍚 [kome](https://github.com/kyoro/kome-tts-esp32)（バランス） ・ 🌾 [awa](https://github.com/kyoro/awa-tts-esp32)（最小）<br>
> [▶ 3つの声を聴き比べる](https://kyoro.github.io/tts-esp32/) ・ [🎛 1台で3つを試すデモ](https://github.com/kyoro/tts-esp32/blob/main/demo/README.md)

ESP32 の中だけで動く、日本語・英語の音声合成ライブラリです。漢字かな交じり文をそのまま渡すと、ネットワークなしで 24 kHz の音声を作ります。ESP32-S3 と ESP32-P4 では実時間より速く、ESP32（無印）と ESP32-C3 でも動きます（[速さの違い](#無印-esp32-と-esp32-c3-で使う)）。

[English](README.en.md) | [Arduino リファレンス](docs/arduino.md) | [性能](docs/bench.md) | [しくみ](docs/architecture.md) | [移植の記録](docs/porting.md) | [クレジット](NOTICE)

<p align="center">
  <a href="https://kyoro.github.io/mame-tts-esp32/"><img src="https://raw.githubusercontent.com/kyoro/mame-tts-esp32/media/demo.webp" alt="デモ動画：ESP32-P4 と ESP32-S3 が日本語と英語を話す様子" width="480"></a><br>
  <a href="https://kyoro.github.io/mame-tts-esp32/"><b>▶ 音声付きで見る（42秒）</b></a>
</p>

```cpp
#include <MameTTS.h>
#include <MameTTS_Boards.h>

I2SClass i2s;
MameTTS tts;

void setup() {
  mameBeginAudio(i2s, MameBoard{4, 5, 6});   // MAX98357A などの BCLK, LRCLK, DIN。無印は {26, 25, 22} など
  tts.begin();
  tts.attach(i2s, 2);
  tts.say("こんにちは。豆のように小さな、音声合成です。");   // すぐに戻り、裏で話します
}

void loop() {}
```

> [mame-tts](https://github.com/shunmoridev/mame-tts)（shunmoridev さん作、Apache-2.0）を C++ に移植した**非公式の派生版**です。mame-tts、chibi-tts、その他の関係プロジェクトの作者が作成・承認・サポートするものではありません。移植版の不具合は、上流ではなくこのリポジトリの Issue へお願いします。

もっと小さくしたいときは、読みの性能を保って小さくした [kome-tts-esp32](https://github.com/kyoro/kome-tts-esp32)（フラッシュ 52〜474 KB）と、最小の [awa-tts-esp32](https://github.com/kyoro/awa-tts-esp32)（フラッシュ 39 KB、RAM 27 KB）があります。[姉妹プロジェクトと選び方](#姉妹プロジェクトと選び方)で比べられます。

## 特徴

マイコンの音声は、「〇番のお客様」「気温は△度」のように、**文の形はだいたい決まっていて、中身がその場で変わる**ことがよくあります。録音の組み合わせでは対応しきれず、クラウドの音声合成では大げさ、という場面のためのライブラリです。

### 文章をそのまま渡せる

漢字、仮名、英単語、数字、日付が混ざった文を、変換なしで話します。声は**男性2人・女性2人**です。

```cpp
char text[160];
snprintf(text, sizeof text, "%d番のお客様。%sを、3番窓口でお渡しします。", number, item);
tts.setVoice(MAME_TTS_MIO);        // 女性。男性は MAME_TTS_YAMATO
tts.say(text);
tts.setVoice(MAME_TTS_MICHAEL);
tts.say("Thank you for waiting!");  // 英語だけの文は英語の発音で
```

### 読み間違えてほしくない語は、1行で登録

```cpp
tts.addWord("Wi-Fi", "ワ'イファイ");      // 登録前は「ウィ、ファアイ」
tts.addWord("四月一日", "ワタヌキ");      // 登録前は「シガツツイタチ」
```

- 辞書ファイルの変換も、モデルの学習も、ファームウェアの作り直しも要りません。設定画面やファイルから、動作中に追加できます
- 2,000語まで。100語で使うRAMは約 4 KB、登録にかかる時間は約 3 ms でした（P4）
- どう読むかは `tts.reading(text)` で事前に確かめられます。アクセントまで決めたい文は `tts.sayKana("ア'メガ/フ'ル。")`

### 声を文ごとに変えられる

| | 範囲 | |
|---|---|---|
| 速さ | 0.25〜4 倍 | `setSpeed(1.2f)` |
| 高さ | ±24 半音 | `setPitch(-3)` |
| 抑揚 | 0（棒読み）〜4 倍 | `setIntonation(1.5f)` |
| 音量 | 0〜1 | `setVolume(0.5f)` |

設定は `say()` した時点のものが文と一緒に記録されるので、案内はゆっくり、注意は高く大きく、のように続けて切り替えられます。高さや抑揚を変えても、計算時間は変わりません（P4 で測定）。

### マイコンのプログラムに組み込みやすい

- `say()` はすぐに戻り、音は裏で出ます。`loop()` を止めません。16件までの待ち行列、`stop()` での中断、文ごとのコールバックがあります
- 出力先は選べます。I2S のほか、関数で波形を受け取れるので、ファイル、ネットワーク、独自の音声回路にも送れます
- Arduino（C++）と ESP-IDF（C）の両方で使えます。ほかのライブラリもファイルシステムもネットワークも要りません
- メモリが足りないときや誤った入力でも、再起動せずエラーを返します

**[Arduino リファレンス](docs/arduino.md)** に、全関数の説明、構成の選び方、困ったときの対処をまとめています。

## 数字で見る

### フラッシュ

| | ESP32-S3 | ESP32-P4 |
|---|---:|---:|
| 日本語の読み（辞書に当たるモデル） | 253 KB | 253 KB |
| 英語の読み（同上） | 107 KB | 107 KB |
| 声（4人分） | 202 KB | 202 KB |
| プログラムと文字の表 | 147 KB | 158 KB |
| **ライブラリの合計** | **709 KB** | **720 KB** |
| Arduino のスケッチ全体（Speak） | 約 1.09 MB | 約 1.15 MB |

無印は合計 717 KB（スケッチ全体で約 1.06 MB）、C3 は 743 KB です。

**4 MB のフラッシュに収まります**（Partition Scheme は Huge APP）。仮名だけを話すなら、モデルは声の 202 KB だけで済みます。

### RAM

| 構成 | 最大 | PSRAM |
|---|---:|---|
| 既定 | 269 KB | あればモデル 562 KB を写して速く読む。必須ではない |
| 低メモリ設定 | 258 KB | 同上 |
| 仮名だけ | 222 KB | 同上（202 KB） |
| 無印 / C3（常に低メモリ設定） | 189 / 187 KB | 使わない |

文が長くなっても、波形のためのRAMは増えません。

### 速さ

実機で測った中央値です。10回測定、ESP-IDF v5.5.7、オーディオ出力なし。条件と全結果は [docs/bench.md](docs/bench.md) にあります。

| | ESP32-P4 400 MHz | ESP32-S3 240 MHz |
|---|---:|---:|
| 1秒の音声を作る時間 | 0.30〜0.39 秒 | 0.54〜0.66 秒 |
| 最初のサンプルが出るまで（日本語または英語の文） | 92〜134 ms | 158〜221 ms |
| 同、和英の混ざった文（3回測定） | 163〜168 ms | 265〜275 ms |

| | ESP32（無印）240 MHz、2コア | ESP32-C3 160 MHz |
|---|---:|---:|
| 1秒の音声を作る時間（3回測定） | 0.92〜0.99 秒（0.84 秒の短文は 1.20 秒） | **1.47〜1.83 秒** |
| 最初のサンプルが出るまで | 381〜533 ms | 623〜910 ms |

Arduino でもほぼ同じ速さですが、少し遅くなります。例として「こんにちは。Hello!」（1.87 秒）では、1秒あたり P4 で 0.36 秒、S3 で 0.65 秒、無印で 1.13 秒、C3 で 1.78 秒でした。

## 姉妹プロジェクトと選び方

総合案内の **[tts-esp32](https://github.com/kyoro/tts-esp32)** に、[聴き比べ](https://kyoro.github.io/tts-esp32/)、チップごとの比較、選び方をまとめています。

**ボードで試すなら、総合案内の[デモ](https://github.com/kyoro/tts-esp32/blob/main/demo/README.md)が早道です。** 3つを1つのファームウェアに入れ、画面で切り替えて話させます。シリアルに打った文も話します。Arduino 版と ESP-IDF 版があり、Freenove FNK0104B と、M5Stack Core、Core2、CoreS3、Cardputer、Tab5 に対応しています（M5Stack はビルドのみの確認です）。

同じ作者が、小さな日本語音声合成を ESP32 シリーズ（無印、S3、C3、P4）に移植した3部作です。使い方（`begin()`、`attach()`、`say()`）はほぼ同じなので、後から乗り換えられます。

| | [mame-tts-esp32](https://github.com/kyoro/mame-tts-esp32) 🫘 | [kome-tts-esp32](https://github.com/kyoro/kome-tts-esp32) 🍚 | [awa-tts-esp32](https://github.com/kyoro/awa-tts-esp32) 🌾 |
|---|---|---|---|
| ひとことで | **表現力**。声を選べて、英語も話す | **バランス**。読みは mame と同じモデルで、半分以下まで小さくできる | **最小**。空きがほとんどない機器にも入る |
| 向いている用途 | 会話ロボット、案内端末、英語混じりの読み上げ | 自由な文章の読み上げ、家電、Wi-Fi や画面と同居する機器 | 決まった文と数字の通知、時計、センサー、既存の機器への後付け |
| フラッシュ（S3） | 709 KB | 326〜474 KB（仮名だけなら 52 KB） | **39 KB**（仮名だけなら 23 KB） |
| フラッシュ（無印 / C3） | 717 / 743 KB | 326〜474 / 350〜506 KB（仮名だけなら 52 / 75 KB） | **39 / 46 KB**（仮名だけなら 23 / 29 KB） |
| RAM 最大（P4、S3） | 269 KB | 89〜226 KB（仮名だけなら 59 KB） | **27 KB** |
| RAM 最大（無印 / C3） | 187 / 182 KB | 89〜215 / 98〜179 KB（仮名だけなら 59 / 58 KB） | **26 / 26 KB** |
| 1秒の音声を作る時間（P4 / S3） | 0.30 / 0.54 秒 | 0.25〜0.30 / 0.46〜0.53 秒 | **0.16 / 0.31 秒** |
| 同（無印 / C3） | 0.94 / **1.47** 秒（C3 は実時間に届かない） | 0.66〜0.92 / 0.72〜1.15 秒 | **0.33 / 0.56 秒** |
| 最初の音まで（P4 / S3） | 95 / 162 ms | 73〜100 / 128〜165 ms | **31 / 60 ms** |
| 同（無印 / C3） | 411 / 651 ms | 283〜406 / 305〜496 ms | **65 / 133 ms** |
| 声 | 男性2・女性2 | 女性1（大きさ3種類） | 1（作り方の違う2種類） |
| 漢字の読みのモデル | 253 KB | 253 KB（mame と同じ） | 5.6 KB（1,050字。知らない字は飛ばす） |
| 英語 | 英語の発音で話す | 8,898語を片仮名で読む（選択式） | 1文字ずつ、または簡単な規則で読む |
| 移植元 | [mame-tts](https://github.com/shunmoridev/mame-tts) | [kome-tts](https://github.com/satoru-net/kome-tts) | [awa-tts](https://github.com/sizumita/awa-tts) |

- **迷ったら kome-tts-esp32**。声の種類や英語の発音が要るなら mame-tts-esp32、容量が足りないか、話す文が決まっているなら awa-tts-esp32 を選んでください
- **無印や C3 で使うなら**、awa か、`kome-min` / `kome-30k` の声を選んだ kome を勧めます。余裕を持って実時間に間に合います。mame は、無印では2つのコアを使ってぎりぎり間に合い、C3 では間に合いません
- 数値は、同じボードと同じ文で測った、それぞれのベンチマーク（[mame](https://github.com/kyoro/mame-tts-esp32/blob/main/docs/bench.md)、[kome](https://github.com/kyoro/kome-tts-esp32/blob/main/docs/bench.md)、[awa](https://github.com/kyoro/awa-tts-esp32/blob/main/docs/bench.md)）によります。mame のフラッシュは、使わない部分をリンカーが外す前の値です。1 KB = 1,000 バイト
- 聴取試験による音質の評価はしていません。[聴き比べページ](https://kyoro.github.io/tts-esp32/)で、ご自身の耳で比べてください

## 無印 ESP32 と ESP32-C3 で使う

バージョン 1.1.0 から、初代の ESP32（無印）と ESP32-C3 でも動きます。**4 MB のフラッシュだけの、PSRAM のない開発ボード**で足ります。声も機能も、S3 や P4 と同じです。

| | ESP32（無印） | ESP32-C3 |
|---|---|---|
| 計算のしかた | 小数。**2つのコア**で分担 | 整数だけ（小数の計算回路がないため） |
| 1秒の音声を作る時間 | **ほぼ実時間**。長めの文で 0.92〜0.99 秒 | **実時間に届かない**。1.47〜1.83 秒 |
| 裏で再生（`say()`） | 1.3〜7.9 秒の文で途切れなし | 1.3 秒の文は途切れなし。4.4 秒と 7.9 秒の文では、それぞれ1回途切れた |
| 合成中に残る内蔵RAM | 約 86 KB | 約 99 KB |

- 無印では、合成中は両方のコアを使います。片方を空けたいときは `-DMAME_TTS_ONE_CORE`（ESP-IDF では menuconfig）にすると、約2割遅くなり、実時間に届かなくなります（1.09〜1.38 秒）
- 短い声かけを返す、先に作って保存しておいて鳴らす、といった使い方なら C3 でも実用になります。**C3 で長い文をすぐに話したいなら、[kome-tts-esp32](https://github.com/kyoro/kome-tts-esp32) か [awa-tts-esp32](https://github.com/kyoro/awa-tts-esp32) を勧めます**

**実時間に間に合わないときは、先に全部作ってから鳴らします。** `speak()` に渡した関数で波形をファイル（SD カードやフラッシュ）に保存し、合成が終わってから再生します。1秒の音声は 48 KB です。くわしい方法と目安は[リファレンス](docs/arduino.md#esp32無印と-esp32-c3-で使う)にあります。

**スピーカーがなくても試せます。** サンプルの [NoSpeaker](examples/NoSpeaker)（Arduino）と [pcm](examples/esp_idf/pcm)（ESP-IDF）は、波形（PCM）を作って関数で受け取るところまでを行い、速さとメモリをシリアルに表示します。

```sh
PLATFORMIO_SRC_DIR=NoSpeaker pio run -d examples -e esp32 -t upload -t monitor   # C3 は -e c3
```

- **I2S のピン**: サンプルの既定は、無印が BCLK 26、LRCLK 25、DIN 22（`MameBoard{26, 25, 22}`）、C3 が 4、5、6 です。**無印の GPIO 6〜11 はフラッシュにつながっているので使えません**
- **確かめた範囲**: 実機（ESP32 rev 3.1、ESP32-C3 rev 0.4）での合成、速さ、メモリ、波形の照合と、I2S ドライバーを通した連続再生です。**このとき、アンプやスピーカーはつないでいません**
- Wi-Fi などと同時に動かす試験はしていません。残りのRAMが少ないので、先に `begin()` してください


## 用途と工夫

### 向いている用途

- 受付番号、商品名、設備の状態など、**型の決まった文に変わる値を入れて話す**もの
- 通知、案内、時計、天気やセンサー値の読み上げ。**文がその場で変わる**もの
- ネットワークを使えない、または使いたくない機器。文を外に送らないので、内容が端末の外に出ません
- 小さなロボットやキャラクター。文ごとのコールバックで口や字幕を動かせます
- LLM などの返答を、届いた文から順に話すこと。最初の音までが短く、待ち行列に足していけます
- 画面を見られない場面の補助や、電子工作・教材

### 向いていない用途

- 決まった文だけを話すもの。録音した音声を再生するほうが、音質も良く、軽く済みます
- 朗読や動画のナレーションなど、自然さが第一のもの。モデルは合計 562 KB と小さく、音質と読みの正確さには限界があります
- 人名、地名、薬の名前など、**読み間違いが許されない**案内。使う場合は `addWord()` か仮名で読みを指定し、必ず聞いて確かめてください
- 警報など、人の安全を音声だけに頼るもの
- C3 で、長い文をすぐに話すもの。実時間に間に合いません
- S3 や無印で、重い処理と同時に使うもの。S3 では、合成中に1コアの 55〜75% ほどを使い、PSRAM ありの設定で空く内蔵RAMは約 85 KB（ベンチマーク時）です。Wi-Fi や画面と組み合わせるなら P4 のほうが余裕があります

### 移植で工夫したこと

最初に動いた版は、S3 で RTF 1.015 と実時間に間に合いませんでした。0.564 まで縮めた手順と、失敗も含めた記録を [docs/porting.md](docs/porting.md) にまとめています。

- 行列積と4ビット重みの展開を、S3 と P4 それぞれのベクトル命令で書きました。積和は C 版の約 38 倍で、結果は1ビットも変わりません
- S3 を遅くしていた主因は、行列ではなく乱数の表の参照でした。実機でのサイクル計測で見つけました
- 上流の中間値と波形を基準に、どこで差が出るかを切り分けながら移植しました
- 必要な行だけを残して計算するので、文が長くなっても波形用のRAMは増えません
- 無印は積和命令と2つのコアで、小数の計算回路がない C3 は整数だけの専用の計算で動かします。S3 と P4 では、計算の中心は 1.0.0 と同じ機械語のままです

## 対応する環境

| | 確認したこと |
|---|---|
| Waveshare ESP32-P4-NANO（rev 3.2） | 実機で合成、スピーカー再生 |
| Freenove ESP32-S3 Display 2.8" タッチ版（FNK0104B、PSRAM 8 MB） | 実機で合成、スピーカー再生 |
| ESP32（無印）の 4 MB の開発ボード（rev 3.1） | 実機で合成と I2S の駆動。スピーカーは未接続 |
| ESP32-C3 の 4 MB の開発ボード（rev 0.4） | 同上 |
| ESP-IDF 5.5.7 | ビルドと実機 |
| Arduino core 3.3（pioarduino 55.03.312-1） | ビルドと実機。内訳は[サンプル](#サンプル) |

S2、C6、H2 などは確認していません。ESP32-S3 で PSRAM のないモジュールは、PSRAM を使わない設定で動くことまでを確認しています。

## 使い方

### Arduino IDE

[Code → Download ZIP](https://github.com/kyoro/mame-tts-esp32) を「スケッチ → ライブラリをインクルード → .ZIP形式のライブラリをインストール」で入れます。Tools で次を選んでください。

- Partition Scheme: **Huge APP**（モデルを含めて約 1.1 MB になります）
- PSRAM: ボードにあれば有効（FNK0104B は **OPI PSRAM**）。無印と C3 では不要
- 無印は Board を **ESP32 Dev Module**、C3 は **ESP32C3 Dev Module** に

### PlatformIO

```ini
[env:s3]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.312-1/platform-espressif32.zip
framework = arduino
board = esp32-s3-devkitc-1
board_build.partitions = huge_app.csv
lib_deps = https://github.com/kyoro/mame-tts-esp32.git
```

このリポジトリのサンプルは、そのままビルドできます。

```sh
PLATFORMIO_SRC_DIR=SerialSpeaker pio run -d examples -e s3 -t upload -t monitor   # P4 は -e p4、無印は -e esp32、C3 は -e c3
```

### ESP-IDF

`main/idf_component.yml` に加えます。

```yaml
dependencies:
  mame-tts-esp32:
    git: https://github.com/kyoro/mame-tts-esp32.git
```

```c
#include "mame_tts.h"

static bool play(void *user, const int16_t *pcm, size_t samples) { /* 24 kHz モノラル */ return true; }

const mame_tts_config_t config = MAME_TTS_CONFIG_DEFAULT();
mame_tts_t *tts;
mame_tts_create(&config, &tts);
mame_tts_speak(tts, "こんにちは。", NULL, play, NULL);
```

`mame_tts_speak()` は約 5 KB のスタックを使います。呼ぶタスクには 10 KB ほど用意してください。裏で話す場合は [`mame_tts_player.h`](src/mame_tts_player.h) を使います。`-O2`（`CONFIG_COMPILER_OPTIMIZATION_PERF`）をお勧めします。

## サンプル

3姉妹を1台の画面で切り替えて試すデモは、[tts-esp32](https://github.com/kyoro/tts-esp32/blob/main/demo/README.md) にあります。

| Arduino | 内容 | 確認 |
|---|---|---|
| [Speak](examples/Speak) | いちばん小さな例 | P4 実機（音も照合） |
| [SerialSpeaker](examples/SerialSpeaker) | シリアルモニターに打った文を話す | S3・P4 実機 |
| [Voices](examples/Voices) | 声、速さ、高さ、抑揚、音量 | S3 実機 |
| [KanaAndWords](examples/KanaAndWords) | 読みの確認、アクセントの指定、単語の登録 | P4 実機 |
| [TalkingClock](examples/TalkingClock) | 時刻を話す時計 | S3 実機 |
| [TouchDisplay](examples/TouchDisplay) | タッチで話す顔。口パクと字幕（FNK0104B、LovyanGFX） | S3 実機（タッチ操作も確認） |
| [WebSpeaker](examples/WebSpeaker) | ブラウザや curl から話させる | ビルドのみ |
| [NoSpeaker](examples/NoSpeaker) | スピーカーなしで波形を受け取り、速度を測る | 4チップの実機 |

<img src="docs/images/touch-display.png" alt="TouchDisplay の画面。顔、字幕、4つのボタン" width="180">

「実機」は、動作ログで発話の完了まで見たことを指します。スピーカーの音をマイクで録って波形と照合したのは、P4（ESP-IDF と Arduino）と S3（ESP-IDF）です。CI では、Speak と SerialSpeaker を4チップ向けにビルドしています。

| ESP-IDF | 内容 | 確認 |
|---|---|---|
| [pcm](examples/esp_idf/pcm) | スピーカーなしで波形を受け取る最小の例。どのチップでも | 無印・C3 実機 |
| [speak](examples/esp_idf/speak) | C での最小の例 | P4 実機 |
| [serial_speaker](examples/esp_idf/serial_speaker) | 声や読みをコマンドで変えられる対話式 | P4 実機。無印・C3 も実機（スピーカーなし）。S3 はビルドのみ |
| [benchmark](examples/esp_idf/benchmark) | docs/bench.md の測定 | 4チップの実機 |

## 読みとアクセントを直す

詳しくは[リファレンス](docs/arduino.md#読みとアクセント)へ。

文脈から読みを推定するので、人名や珍しい語は間違えることがあります。

```cpp
tts.reading("橋の端で、箸を拾った。");     // アクセント付きの仮名を返す
tts.sayKana("ハシ'ノ/ハシデ、ハ'シヲ/ヒロッタ。");
tts.addWord("豆音声", "マメオ'ンセー");
```

`'` の直後で音が下がり、`/` で句が分かれます。長音は `ー`、助詞は発音どおり（ワ、エ、オ）に書きます。

## 上流との一致

- 読み・アクセント・音素: 18,281行を上流の JavaScript 版と比べ、9行が異なりました。差は、中間値を16ビットに丸めるために僅差の候補が入れ替わったものです
- 音声: 上流と同じ乱数を与えて比べ、終端まで通した波形の SN 比は 26 dB 以上です。音量の正規化はしません（上流の `stream()` と同じ）
- S3 と P4 のベクトル命令、無印の積和命令は、C 版と同じ値になることを実機で確認しています
- C3 の整数だけの計算は、声の高さのわずかなずれが積もるため、波形の SN 比では比べられません。周波数ごとの強さで比べると、小数の版と 30 dB 以上で一致します

詳しくは [docs/architecture.md](docs/architecture.md) と [docs/testing.md](docs/testing.md)。

## 制限

- 読み・発音の限界は上流と同じです。同形異音語、人名、英語の一部の略語などを誤ることがあります
- 調声用の `plan()` に当たる JSON 風の編集はありません。`mame_tts_speak_symbols()` で音素ごとの長さと高さを指定できます
- 1つのエンジンは一度に1つの文章だけを扱います

## ライセンス

[Apache License 2.0](LICENSE)。Copyright 2026 Kyosuke Inoue。

再配布するときは、`LICENSE`、`NOTICE`、`LICENSES/` を一緒に渡してください。モデルを埋め込んだファームウェアや製品の配布も同じです。

### モデルの出所

モデル3つは mame-tts のファイルを**変更せずに**使っています。日本語の声は chibi-tts から知識蒸留したもので、chibi-tts の声は [Irodori-TTS v4.1-Small](https://huggingface.co/Aratako/Irodori-TTS-v4.1-Small)（MIT）の合成音声で学習されています。mame-tts によれば、Irodori-TTS のモデルカードは、学習元の音声の内訳を公開していません。商用利用を検討する場合は、このことも考慮して、利用者自身で判断してください。詳細は [docs/DATA.md](docs/DATA.md)。

### 責任ある利用のお願い

mame-tts と同じく、次の利用は控えてください。

- 本人の明確な同意を得ない、実在人物の声の模倣やなりすまし
- 欺瞞を目的としたディープフェイクの生成
- 合成音声を用いた偽情報の拡散

意図せず実在の人の声に似る可能性もあります。これはお願いであり、Apache License 2.0 に条件を加えるものではありません。

## 謝辞

次のプロジェクトの成果の上に成り立っています。作者の皆さんに感謝します。

- [mame-tts](https://github.com/shunmoridev/mame-tts) — 移植元。モデルとアルゴリズムのすべて
- [chibi-tts](https://github.com/simulacra-inc/chibi-tts) — 音響モデルの教師とボコーダー
- [tiny-voca](https://github.com/n4ze3m/tiny-voca) — chibi-tts の出発点となった英語TTS
- [chibi-yomi](https://huggingface.co/simulacra-inc/chibi-yomi) — 英単語の片仮名読みの学習データ
- [Haqumei](https://github.com/o24s/haqumei) — 読みとアクセントの教師
- [Irodori-TTS](https://huggingface.co/Aratako/Irodori-TTS-v4.1-Small) — chibi-tts の日本語音声の源
- [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) — 英語音声の教師
- [CMUdict](https://github.com/cmusphinx/cmudict)、[mecab-ipadic](https://github.com/taku910/mecab/tree/master/mecab-ipadic) — 発音と読みの辞書
- [LovyanGFX](https://github.com/lovyan03/LovyanGFX)、[pioarduino](https://github.com/pioarduino/platform-espressif32)、[ESP-IDF](https://github.com/espressif/esp-idf) — サンプルと開発環境

関連: [chibi-tts for ESP32](https://github.com/Corvelis/chibi-tts-esp32) は、chibi-tts を別の方法で小さくした ESP32 向けの実装です。
