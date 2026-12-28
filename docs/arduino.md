# Arduino リファレンス

`MameTTS` クラスと、ボード用の補助関数の一覧です。対象はバージョン 1.1.0、ESP32（無印）、ESP32-S3、ESP32-C3、ESP32-P4 です。

[← mame-tts-esp32](../README.md) | [3姉妹の総合案内](https://github.com/kyoro/tts-esp32) | [サンプル](../examples) | C の API は [mame_tts.h](../src/mame_tts.h)

- [最小の例](#最小の例)
- [準備と終了](#準備と終了)
- [話す（裏で再生）](#話す裏で再生)
- [話す（波形を受け取る）](#話す波形を受け取る)
- [声の調整](#声の調整)
- [読みとアクセント](#読みとアクセント)
- [字幕・口パク](#字幕口パク)
- [状態と測定](#状態と測定)
- [エラー](#エラー)
- [音声出力の準備（MameTTS_Boards.h）](#音声出力の準備mametts_boardsh)
- [メモリと構成を選ぶ](#メモリと構成を選ぶ)
- [ESP32（無印）と ESP32-C3 で使う](#esp32無印と-esp32-c3-で使う)
- [よくある困りごと](#よくある困りごと)

## 最小の例

```cpp
#include <MameTTS.h>
#include <MameTTS_Boards.h>

I2SClass i2s;
MameTTS tts;

void setup() {
  Serial.begin(115200);
  if (!mameBeginAudio(i2s, MameBoard{4, 5, 6})) Serial.println("no audio");  // BCLK, LRCLK, DIN。無印は {26, 25, 22} など
  if (!tts.begin() || !tts.attach(i2s, 2)) { Serial.println(tts.errorName()); return; }

  tts.addWord("Wi-Fi", "ワ'イファイ");   // 読みを登録
  tts.setVoice(MAME_TTS_MIO);
  tts.setSpeed(1.2f);
  tts.say("家のWi-Fiに、つながりました。");
}

void loop() {}
```

音声はどの関数でも 24,000 Hz、16ビット、モノラルです。文字列は UTF-8 で渡します。

`bool` を返す関数は、成功すると `true` です。`false` のときは [`errorName()`](#エラー) で理由が分かります。

## 準備と終了

### `bool begin()`

内蔵のモデル3つ（日本語の読み、英語の読み、声）を使ってエンジンを作ります。ほかの関数より先に、一度呼びます。

### `bool begin(const mame_tts_config_t &config)`

構成を指定して作ります。`MAME_TTS_CONFIG_DEFAULT()` から変えたい項目だけを書き換えます。

| 項目 | 既定 | 意味 |
|---|---|---|
| `voice` | 内蔵 | 声のモデル。必須 |
| `yomi` | 内蔵 | 日本語の読みのモデル。`{}` にすると漢字かな交じり文を読めず、`sayKana()` だけが使えます |
| `english` | 内蔵 | 英語の読みのモデル。`{}` にすると英単語を1文字ずつ読みます |
| `internal_ram_only` | `false` | PSRAM があっても使わない |
| `models_in_flash` | `false` | モデルを PSRAM へ写さず、フラッシュから読む。PSRAM を約 562 KB 節約し、少し遅くなります |
| `low_memory` | `false`（無印と C3 では常に有効） | 文を読み取る間、声のバッファを手放す。最初の音が少し遅くなります |
| `memory_limit` | `0` | エンジンが確保してよいバイト数の上限。`0` は無制限 |

```cpp
mame_tts_config_t c = MAME_TTS_CONFIG_DEFAULT();
c.low_memory = true;
tts.begin(c);
```

### `bool attach(Out &out, int channels = 1, int core = 1, int buffer_ms = 0, int prebuffer_ms = 0)`

`say()` の出力先を決めます。`begin()` の後に呼びます。

- `out` — `write(const uint8_t *, size_t)` を持つもの。`I2SClass` をそのまま渡せます。いっぱいの間は待つ（ブロックする）必要があります。`tts` を使う間は消さないでください
- `channels` — `2` にすると、同じ音を左右に書きます。`mameBeginAudio()` を使うときは `2` です
- `core` — 合成するコア。既定の `1` は `loop()` と同じコアです。`-1` で自動。コアが1つの C3 では、何を渡しても同じです

- `buffer_ms`、`prebuffer_ms` — ためておける音の長さと、鳴らし始める前にためる長さ。`0` はチップに合わせた既定値です

| 既定値 | バッファ / 鳴らす前 | バッファのRAM |
|---|---:|---:|
| ESP32-C3 | 1000 / 950 ms | 48 KB |
| ESP32（無印） | 600 / 400 ms | 29 KB |
| S3、P4 | 500 / 120 ms | 24 KB |

バッファと、タスク2つを作ります。

### `void end()`

再生を止め、メモリをすべて返します。登録した単語も消えます。

## 話す（裏で再生）

`attach()` の後で使えます。どれもすぐに戻り、`loop()` は動き続けます。

### `bool say(const char *text)` / `bool say(const String &text)`

文章を待ち行列に加えます。漢字、仮名、英語、数字が混ざっていて構いません。英語だけの文は英語の発音で、日本語文の中の英単語は片仮名読みで話します。

- 声や速さは、**呼んだ時点の設定**が文章と一緒に記録されます。続けて設定を変えても、前の文章には影響しません
- 待てるのは16件までです。いっぱいのときは `false`（`busy`）を返します
- 文章の中身や設定値の誤りは、話す番になってから分かります。`say()` の戻り値ではなく、[`mame_tts_player_get_stats()`](#裏で再生した結果) で調べます

```cpp
tts.setVoice(MAME_TTS_YAMATO); tts.say("いらっしゃいませ。");
tts.setVoice(MAME_TTS_HEART);  tts.say("Welcome!");      // 別の声で続けて話す
```

### `bool sayKana(const char *kana)`

[アクセント付きの仮名](#仮名の書き方)を待ち行列に加えます。

### `void stop()`

話すのをやめ、待っている文章も捨てます。I2S の送信バッファに入った分（数十ミリ秒）は鳴ることがあります。

### `bool busy()`

話している、または待っている文章があれば `true`。

### `bool wait(int timeout_ms = -1)`

すべて出力し終えるまで待ちます。時間内に終わらなければ `false`。負の値は無制限です。

## 話す（波形を受け取る）

I2S 以外に出したいとき、加工したいとき、保存したいときに使います。`attach()` は不要です。

### `bool speak(const char *text, F write)` / `bool speakKana(const char *kana, F write)`

話し終えるまで戻りません。`write` は `bool (const int16_t *pcm, size_t samples)` で、できた分から1〜128サンプルずつ呼ばれます。`false` を返すと中止します（`errorName()` は `cancelled`）。

```cpp
tts.speak("こんにちは。", [&](const int16_t *pcm, size_t n) {
  file.write((const uint8_t *)pcm, n * 2);   // 例: SD カードの File へ
  return true;
});
```

呼び出すタスクのスタックを約 5 KB 使います。Arduino の `loop()` は既定で 8 KB です。`write` の中で大きな変数やファイルを使うときは、スケッチの先頭に書いて増やしてください。

```cpp
SET_LOOP_TASK_STACK_SIZE(12 * 1024);
```

## 声の調整

次に話す文章から効きます。`tts.options` を直接書き換えても同じです。

| 関数 | 範囲 | 既定 | |
|---|---|---:|---|
| `setVoice(int voice)` | 下の表 | `MAME_TTS_YAMATO` | 声 |
| `setSpeed(float speed)` | 0.25〜4 | 1 | 速さ。2 で倍速 |
| `setPitch(float semitones)` | -24〜24 | 0 | 高さ。半音単位で、12 が1オクターブ |
| `setIntonation(float amount)` | 0〜4 | 1 | 抑揚。0 で棒読み |
| `setVolume(float volume)` | 0〜1 | 1 | 音量 |

範囲は受け付ける値です。極端な値では聞き取りにくくなります。範囲の外の値は、話すときに `bad argument` になります。

| 声 | 性別 | 元の言語 |
|---|---|---|
| `MAME_TTS_YAMATO` (0) | 男性 | 日本語 |
| `MAME_TTS_MIO` (1) | 女性 | 日本語 |
| `MAME_TTS_HEART` (2) | 女性 | 英語 |
| `MAME_TTS_MICHAEL` (3) | 男性 | 英語 |

どの声も両方の言語を話せます。ただし `heart` と `michael` は日本語の音声では学習していません。

`tts.options` にだけある項目:

| 項目 | 既定 | |
|---|---|---|
| `english_as_kana` | `false` | `true` にすると、英語だけの文も片仮名読みで話す |
| `seed` | `1` | 声に含まれる雑音の種。同じ値なら同じ波形になります |
| `on_sentence`, `user` | なし | [字幕・口パク](#字幕口パク) |

## 読みとアクセント

この節の関数は、**話していないとき**に呼びます。話している間は `false`（`busy`）になるので、`setup()` で済ませるか、先に `wait()` してください。

### `bool addWord(const char *word, const char *kana)`

単語の読みを登録します。人名、製品名、略語など、読み間違えてほしくない語に使います。モデルの学習や辞書ファイルの作成は要りません。

```cpp
struct { const char *word, *kana; } const words[] = {
    {"Wi-Fi",    "ワ'イファイ"},
    {"ESP32",    "イーエスピーサンジューニ'"},
    {"四月一日", "ワタヌキ"},          // ' がなければ、アクセントはモデルが決める
};
for (const auto &w : words) tts.addWord(w.word, w.kana);
```

| 文 | 登録前の読み | 登録後 |
|---|---|---|
| 家のWi-Fiにつなぎます。 | イエ'ノ/ウィ、ファ'アイニ/ツナギマ'ス。 | イエ'ノ/ワ'イファイニ/ツナギマ'ス。 |
| 四月一日さんは、… | シガツ/ツイタチサンワ、… | ワタヌキサンワ、… |

- 読みは片仮名か平仮名で60字まで。使えない文字があると `false`（`bad text`）
- 2,000語まで登録できます。使うメモリは、読みが6文字ほどの語で100語あたり約 4 KB です
- 重なる語は長いほうを優先します。同じ綴りを登録し直すと、後のものが使われます
- 大文字と小文字は区別します。`SANU` を登録しても `sanu` には効きません。全角と半角は区別しません
- 英単語の一部には効きません（`SANU` は `SANUS` に当たらない）
- **英語だけの文には効きません**（英語の発音で話すため）。`english_as_kana` を `true` にすると効きます
- 電源を切ると消えます。`setup()` で毎回登録してください。設定ファイルや Web 画面から読んで登録することもできます

### `void clearWords()`

登録した単語をすべて消します。

### `String reading(const String &text)`

文章をどう読むかを、アクセント付きの仮名で返します。英語の文も片仮名になります。結果を直して `sayKana()` に渡せます。

```cpp
Serial.println(tts.reading("橋の端で、箸を拾った。"));   // ハシ'ノ/ハシデ、ハ'シヲ/ヒロッタ。
```

`String` を使わない版は `bool reading(const char *text, char *out, size_t size)` です。

### 仮名の書き方

| 記号 | 意味 |
|---|---|
| `'` | 直前の仮名の後で音が下がる（アクセント核）。なければ平板 |
| `/` または空白 | 句の区切り |
| `、` `,` `_` | 間 |
| `。` `？` `！` | 文の終わり |
| `ー` | 長音。「おうさま」は `オーサマ` |

助詞は発音どおりに書きます（は→`ワ`、へ→`エ`、を→`オ`）。平仮名でも書けます。漢字や英字は使えません。

```cpp
tts.sayKana("ア'メガ/フ'ル。");   // 雨が降る
tts.sayKana("アメガ/スキ'。");    // 飴が好き
```

## 字幕・口パク

`tts.options.on_sentence` に関数を入れると、1文を合成する直前に呼ばれます。

```cpp
void onSentence(void *user, const mame_tts_sentence_t *s) {
  strlcpy(caption, s->text, sizeof caption);   // ポインターは、この関数の中だけで有効
  changed = true;                              // 画面を描くのは loop() で
}

tts.options.on_sentence = onSentence;
```

| 項目 | |
|---|---|
| `text` | その文の文字列 |
| `english` | 英語として話すか |
| `ids`, `pitch`, `count` | 音響モデルに渡す記号。C の `mame_tts_speak_symbols()` で長さや高さを1つずつ変えて話すときに使います |

- `say()` では合成タスクから呼ばれます。時間のかかる処理や、`tts` の関数の呼び出しはしないでください
- 合成は再生より先に進むので、字幕は音より少し早く変わります
- 口の動きは、`attach()` に渡す出力先を自分のクラスで包み、音量を見ると作れます。[TouchDisplay](../examples/TouchDisplay) が実例です

## 状態と測定

### `mame_tts_stats_t stats()`

最後に話した文章の測定値です。`wait()` の後に読んでください。

| 項目 | |
|---|---|
| `samples` | サンプル数。24,000 で割ると秒 |
| `sentences`, `symbols` | 文と記号の数 |
| `first_audio_us` | 最初のサンプルが出るまで（マイクロ秒） |
| `total_us`, `write_us` | 全体の時間と、そのうち出力関数の中にいた時間 |
| `text_us`, `encoder_us`, `decoder_us`, `vocoder_us` | 段階ごとの時間 |
| `memory_now`, `memory_peak` | エンジンが使っている、最大で使ったバイト数。PSRAM に写したモデルは含みません |

### 裏で再生した結果

```cpp
mame_tts_player_stats_t p;
mame_tts_player_get_stats(tts.player(), &p);
Serial.printf("spoken %u, failed %u (%s), underruns %u\n", p.spoken, p.failed, mame_tts_error_name(p.last_error), p.underruns);
```

`underruns` は、合成が間に合わず音が途切れた回数です。

`tts.handle()` は C の API に渡す `mame_tts_t *` を返します。

## エラー

`mame_tts_err_t error()` は直前の呼び出しの結果、`const char *errorName()` はその名前です。

| 値 | 名前 | 意味 |
|---|---|---|
| `MAME_TTS_OK` | `ok` | 成功 |
| `MAME_TTS_ERR_ARG` | `bad argument` | 引数や設定が範囲の外。`begin()` や `attach()` の前に使った |
| `MAME_TTS_ERR_MEMORY` | `out of memory` | メモリ不足。エンジンはそのまま使えます |
| `MAME_TTS_ERR_MODEL` | `bad model` | モデルが壊れているか、版が違う |
| `MAME_TTS_ERR_TEXT` | `bad text` | 仮名の書き方に合わない |
| `MAME_TTS_ERR_EMPTY` | `nothing to read` | 読めるものがない |
| `MAME_TTS_ERR_BUSY` | `busy` | 話している最中、または待ち行列がいっぱい |
| `MAME_TTS_CANCELLED` | `cancelled` | `stop()` か、`write` が `false` を返した |

UTF-8 として壊れたバイトは、エラーにせず読み飛ばします。

## 音声出力の準備（MameTTS_Boards.h）

使わなくても構いません。自分で `I2SClass` を 24,000 Hz、16ビットで始めて `attach()` に渡せば同じです。

### `bool mameBeginAudio(I2SClass &i2s, const MameBoard &board, int volume = 70)`

I2S を 24 kHz、16ビット、ステレオで始め、コーデックとアンプがあれば有効にします。`attach(i2s, 2)` と組み合わせます。`volume`（0〜100）はコーデックの音量で、コーデックのないボードでは無視されます。

| `board` | |
|---|---|
| `MAME_BOARD_P4_NANO` | Waveshare ESP32-P4-NANO |
| `MAME_BOARD_FREENOVE_S3` | Freenove ESP32-S3 Display 2.8" タッチ版（FNK0104B） |
| `MameBoard{BCLK, LRCLK, DIN}` | MAX98357A などの I2S アンプ |
| `MameBoard{BCLK, LRCLK, DOUT, SDA, SCL, AMP, HIGH}` | ES8311 を載せたほかのボード。最後はアンプを有効にするレベル |

### `bool mameCodecVolume(int volume, TwoWire &wire = Wire)`

ES8311 の音量を変えます。0〜100、1で 0.5 dB、0 で消音です。再生中でもすぐ効きます。`setVolume()` は次の文章から効きます。

## メモリと構成を選ぶ

モデルを減らすと、その分フラッシュと PSRAM を節約できます。

| 構成 | できること | モデル | RAM 最大 | 最初の音まで P4 / S3 |
|---|---|---:|---:|---:|
| 既定 | 漢字、仮名、英語 | 562 KB | 269 KB | 99 / 170 ms |
| `c.english = {}` | 漢字、仮名。英単語は1文字ずつ | 454 KB | 263 KB | 99 / 169 ms |
| `c.yomi = {}; c.english = {};` | `sayKana()` だけ | 202 KB | 222 KB | 73 / 131 ms |
| 既定 + `low_memory` | 漢字、仮名、英語 | 562 KB | 258 KB | 111 / 186 ms |

- 測定は「こんにちは。小さなマイコンだけで、音声を合成しています。」と同じ内容の仮名、ESP-IDF v5.5.7、3回の中央値です。「最初の音まで」は最初のサンプルが出力関数に渡るまでで、`say()` では再生用にためる分（120 ms の音ができるまで）などが加わります
- `RAM 最大`は合成中だけの値を含みます。PSRAM があるときは、このうち内蔵RAMを使うのは待機中で約 217 KB、`low_memory` では約 90 KB です。合成中は `low_memory` でも増えます
- ほかに、モデルの写し（PSRAM、モデルと同じ大きさ）と、`attach()` で内蔵RAM 約 16 KB と音のバッファ（S3 と P4 では 24 KB、PSRAM 優先）を使います
- モデルをフラッシュからも減らすには、`MAME_TTS_CONFIG_DEFAULT()` を使わず、必要な関数だけを呼びます。呼ばれないモデルはリンクされません

```cpp
mame_tts_config_t c = {};
c.voice = mame_tts_model_voice();   // 仮名だけを話す、いちばん小さな構成
tts.begin(c);
tts.attach(i2s, 2);
tts.sayKana("オ'ンドガ/アガリマ'シタ。");
```


スケッチ全体の大きさは、[Speak](../examples/Speak) で S3 が約 1.09 MB、P4 が約 1.15 MB です（モデル、I2S、Arduino core を含む）。Partition Scheme は **Huge APP** を選びます。

## ESP32（無印）と ESP32-C3 で使う

1.1.0 から使えます。書き方は S3 や P4 と同じです。PSRAM は要りません。

| | ESP32（無印） | ESP32-C3 |
|---|---:|---:|
| 1秒の音声を作る時間 | 0.92〜0.99 秒（短文 1.20 秒） | 1.47〜1.83 秒 |
| 最初の音まで | 381〜533 ms | 623〜910 ms |
| RAM 最大 | 189 KB | 187 KB |
| `begin()` の後に残る内蔵RAM（合成していないとき） | 208 KB | 211 KB |
| 同、合成中の最小 | 86 KB | 99 KB |

ESP-IDF のベンチマークでの値です。Arduino の [NoSpeaker](../examples/NoSpeaker)（「こんにちは。Hello!」の 1.87 秒）では、無印で 1.13 秒、C3 で 1.78 秒でした。


- **ボードの選択**: Arduino IDE では **ESP32 Dev Module** か **ESP32C3 Dev Module**。PlatformIO では `esp32dev` か `esp32-c3-devkitm-1`（[platformio.ini](../examples/platformio.ini) の `esp32` と `c3`）
- **I2S のピン**: 例として、無印は `MameBoard{26, 25, 22}`、C3 は `MameBoard{4, 5, 6}`。無印の GPIO 6〜11 はフラッシュ用なので使えません。GPIO 34〜39 は入力専用です
- **無印は2つのコアを使います。** 合成中だけ、もう1つのコアの補助タスクが、呼んだタスクと同じ優先度で計算を手伝います。止めるには `-DMAME_TTS_ONE_CORE` を `build_opt.h` か `build_flags` に書きます。約2割遅くなります
- **メモリ**: `english` と `yomi` を外しても減るのは主にフラッシュです。Wi-Fi などより先に `begin()` を呼んでください
- **ESP-IDF の監視タイマー**: 数秒かかる合成の間、合成するコアの待機タスクは動けません。ESP-IDF の既定（`CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0` など）では、5秒を超えると警告が出ます。サンプルでは `CONFIG_ESP_TASK_WDT_EN=n` にしています。Arduino の C3 では、待機タスクは監視されません

### 実時間に間に合わないとき

1秒の音声を作るのに r 秒かかり、r が 1 より大きいときは、鳴らし始めてから少しずつ遅れ、音が途切れます。

- **先に全部作ってから鳴らす**のが確実です。[`speak()`](#話す波形を受け取る) で波形をファイルに保存し、終わってから再生します。必要な容量は1秒あたり 48 KB です

```cpp
File f = LittleFS.open("/voice.pcm", "w");
tts.speak("まもなく、三番線に電車が参ります。", [&](const int16_t *pcm, size_t n) { return f.write((const uint8_t *)pcm, n * 2) == n * 2; });
f.close();

f = LittleFS.open("/voice.pcm");                    // 24 kHz、16ビット、モノラル
int16_t mono[256], stereo[512];
for (size_t n; (n = f.read((uint8_t *)mono, sizeof mono) / 2) > 0;) {
  for (size_t i = 0; i < n; i++) stereo[2 * i] = stereo[2 * i + 1] = mono[i];
  i2s.write((const uint8_t *)stereo, n * 4);
}
f.close();
```

- **ためてから鳴らす**: 全体が L 秒の文なら、最初の音から約 (r - 1) × L 秒ぶんを先に作っておけば途切れません。`attach()` の `buffer_ms` と `prebuffer_ms` で、ためる量を変えられます。ただし1秒ぶんで 48 KB のRAMを使うので、足せる量は限られます
- **短く区切る**: 文と文の間に少し間が空いてもよければ、`say()` を短い文に分けて呼びます

## よくある困りごと

| 症状 | 確かめること |
|---|---|
| 書き込み時に容量不足 | Partition Scheme を Huge APP に |
| `out of memory` | PSRAM の設定（FNK0104B は OPI PSRAM）。PSRAM がなければ `low_memory`。Wi-Fi などを始める前に `begin()` する |
| 音が出ない | `begin()` と `attach()` の戻り値、ピン、アンプの有効化。[NoSpeaker](../examples/NoSpeaker) で合成だけを確かめられます |
| 音が速い・高い | I2S を 24,000 Hz で始めているか。`mameBeginAudio()` を使うときは `attach(i2s, 2)` |
| 途切れる | `underruns` を見る。無印と C3 は[こちら](#実時間に間に合わないとき)。同じコアの重い処理を減らすか、`attach()` の `core` を変える |
| `addWord()` が `busy` | 話している最中です。先に `wait()` |
| 登録した語が効かない | 大文字と小文字、英語だけの文でないか |
| `speak()` で再起動する | スタック不足かもしれません。`SET_LOOP_TASK_STACK_SIZE(12 * 1024);` |
