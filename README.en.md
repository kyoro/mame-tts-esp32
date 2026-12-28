# mame-tts-esp32

> 🏠 [Guide to all three](https://github.com/kyoro/tts-esp32/blob/main/README.en.md) ・ 🫘 **mame** (this page) ・ 🍚 [kome](https://github.com/kyoro/kome-tts-esp32/blob/main/README.en.md) (balanced) ・ 🌾 [awa](https://github.com/kyoro/awa-tts-esp32/blob/main/README.en.md) (smallest)<br>
> [▶ Listen to the three](https://kyoro.github.io/tts-esp32/) ・ [🎛 Demo with all three on one board](https://github.com/kyoro/tts-esp32/blob/main/demo/README.md#english)

Japanese and English text to speech that runs entirely on an ESP32. Give it ordinary Japanese text, kanji and numbers included, and it makes 24 kHz speech without a network: faster than real time on the ESP32-S3 and ESP32-P4, and [more slowly](#on-the-esp32-and-the-esp32-c3) on the original ESP32 and the ESP32-C3.

[日本語](README.md) | [Arduino reference](docs/arduino.md) | [Performance](docs/bench.md) | [How it works](docs/architecture.md) | [Credits](NOTICE)

<p align="center">
  <a href="https://kyoro.github.io/mame-tts-esp32/"><img src="https://raw.githubusercontent.com/kyoro/mame-tts-esp32/media/demo.webp" alt="Demo: an ESP32-P4 and an ESP32-S3 speaking Japanese and English" width="480"></a><br>
  <a href="https://kyoro.github.io/mame-tts-esp32/"><b>▶ Watch with sound (42 s, captions in Japanese)</b></a>
</p>

> An **unofficial port** to C++ of [mame-tts](https://github.com/shunmoridev/mame-tts) by shunmoridev (Apache-2.0). It is not made, endorsed or supported by the authors of mame-tts, chibi-tts or any other project named here. Please report problems of the port here, not there.

```cpp
#include <MameTTS.h>
#include <MameTTS_Boards.h>

I2SClass i2s;
MameTTS tts;

void setup() {
  mameBeginAudio(i2s, MameBoard{4, 5, 6});   // BCLK, LRCLK, DIN of a MAX98357A or similar. ESP32: {26, 25, 22}
  tts.begin();
  tts.attach(i2s, 2);
  tts.say("Hello! こんにちは。");             // returns at once and speaks in the background
}

void loop() {}
```

For something smaller there are two sister projects: [kome-tts-esp32](https://github.com/kyoro/kome-tts-esp32), 52 to 474 KB of flash with the same reading of kanji, and [awa-tts-esp32](https://github.com/kyoro/awa-tts-esp32), the smallest with 39 KB of flash and 27 KB of RAM. See [which one to choose](#sister-projects-and-which-one-to-choose).

## Features

Made for devices whose sentences have a known form but contents that change on the spot: "Number 12, your order is ready", "It is 23 degrees".

- **Plain text in.** Kanji, kana, English words, numbers and dates in one sentence. Two male voices (`yamato`, `michael`) and two female ones (`mio`, `heart`). A sentence that is only English gets English pronunciation.
- **Fix a reading with one line**: `tts.addWord("Wi-Fi", "ワ'イファイ");`. No dictionary compiler, no training, also while the device runs. Up to 2,000 words; 100 words took about 4 KB of RAM and 3 ms. (English-only sentences do not use these words.)
- **Change the voice for each text**: speed 0.25 to 4, pitch ±24 semitones, intonation 0 to 4, volume 0 to 1.
- **Fits into a sketch.** `say()` returns at once; queue, stop, a callback per sentence. Or take the samples in a function and send them anywhere. No other libraries, no file system, no network. Errors are returned, not thrown.

[Arduino reference](docs/arduino.md) (Japanese; the headers are commented in English)

## In numbers

| Flash | ESP32-S3 | ESP32-P4 |
|---|---:|---:|
| Models: Japanese 253, English 107, voices 202 KB | 562 KB | 562 KB |
| Code and character tables | 147 KB | 158 KB |
| **Library** | **709 KB** | **720 KB** |
| Whole Arduino sketch (Speak) | about 1.09 MB | about 1.15 MB |

| Peak RAM | |
|---|---:|
| Default | 269 KB |
| Low memory setting | 258 KB |
| Kana only (202 KB of models) | 222 KB |

PSRAM is optional; if there is some, the models are copied there to be read faster.

| Speed, medians of 10 runs | ESP32-P4 400 MHz | ESP32-S3 240 MHz |
|---|---:|---:|
| Time to make one second of speech | 0.30–0.39 s | 0.54–0.66 s |
| Until the first sample, Japanese or English | 92–134 ms | 158–221 ms |
| The same, both in one text (3 runs) | 163–168 ms | 265–275 ms |

ESP-IDF v5.5.7, no audio output; [details](docs/bench.md).

**Good for** notifications, clocks, sensor values, small robots and characters, devices without a network, and speaking replies sentence by sentence as they arrive: anything where the text changes on the spot and should not leave the device.

**Not good for** a fixed set of sentences (play recordings instead), narration where natural sound comes first, names or medicines that must never be misread (give the reading yourself and listen to it), or alarms that people's safety depends on. On the ESP32-S3, speaking takes 55 to 75 % of one core and most of the internal RAM; with Wi-Fi and a display the ESP32-P4 leaves more room.

**What the port took.** The first version that ran needed 1.015 of real time on the ESP32-S3, too slow. Vector code for unpacking the 4 bit weights, a table lookup in the noise generator that had cost about 1000 cycles each time, and copying the models to PSRAM brought it to 0.564. Matrix products are about 38 times as fast as in C, with exactly the same results. The [porting notes](docs/porting.md) (Japanese) tell the whole story, with the failures.

## On the ESP32 and the ESP32-C3

Since version 1.1.0 the original ESP32 and the ESP32-C3 work too. A development board with 4 MB of flash and no PSRAM is enough, and all voices and functions are the same.

| | ESP32, 240 MHz | ESP32-C3, 160 MHz |
|---|---|---|
| Computes with | floats, on **both cores** | whole numbers, as it has no floating-point unit |
| Time to make one second of speech | **about real time**: 0.92–0.99 s, 1.20 s for a text of 0.84 s | **slower than real time**: 1.47–1.83 s |
| Until the first sample | 381–533 ms | 623–910 ms |
| Peak RAM / library in flash | 189 / 717 KB | 187 / 743 KB |
| In the background with `say()` | no gaps in texts of 1.3 to 7.9 s | no gap in 1.3 s, one gap each in 4.4 and 7.9 s |

`-DMAME_TTS_ONE_CORE` (or menuconfig) keeps the other core of the ESP32 free; it then needs 1.09 to 1.38 s for one second of speech. To speak long sentences at once on an ESP32-C3, take one of the [sister projects](#sister-projects-and-which-one-to-choose).

**Where it is slower than real time, make everything first and play it afterwards**: write the samples that `speak()` hands over to a file on an SD card or in flash. One second of speech is 48 KB.

**No speaker needed to try it**: [NoSpeaker](examples/NoSpeaker) (Arduino) and [pcm](examples/esp_idf/pcm) (ESP-IDF) take the samples in a function and print speed and memory.

```sh
PLATFORMIO_SRC_DIR=NoSpeaker pio run -d examples -e esp32 -t upload -t monitor   # ESP32-C3: -e c3
```

The examples use the I2S pins BCLK 26, LRCLK 25, DIN 22 on the ESP32 (`MameBoard{26, 25, 22}`) and 4, 5, 6 on the ESP32-C3. GPIO 6 to 11 of the ESP32 belong to its flash.

Tested on an ESP32 rev 3.1 and an ESP32-C3 rev 0.4: speed, memory, the samples against a computer, and playing through the I2S driver. **No amplifier or speaker was connected**, and Wi-Fi was not running at the same time.


## Sister projects, and which one to choose

**[tts-esp32](https://github.com/kyoro/tts-esp32/blob/main/README.en.md)** is the guide to all three: [listen to them](https://kyoro.github.io/tts-esp32/), compare them on each chip, and choose.

To try them on a board, take the [demo there](https://github.com/kyoro/tts-esp32/blob/main/demo/README.md#english): one firmware with all three, chosen on the display, which also speaks what you type in the serial monitor. It is there for Arduino and ESP-IDF, for the Freenove FNK0104B and the M5Stack Core, Core2, CoreS3, Cardputer and Tab5 (on the M5Stack boards it has only been built, not run).

Three ports of small Japanese text to speech engines to the ESP32 family (ESP32, S3, C3, P4), by the same author. They are used in almost the same way (`begin()`, `attach()`, `say()`), so it is easy to change from one to another.

| | [mame-tts-esp32](https://github.com/kyoro/mame-tts-esp32) 🫘 | [kome-tts-esp32](https://github.com/kyoro/kome-tts-esp32) 🍚 | [awa-tts-esp32](https://github.com/kyoro/awa-tts-esp32) 🌾 |
|---|---|---|---|
| In a word | **Expression**: several voices, real English | **Balance**: reads with the same model as mame, at less than half the size if needed | **Smallest**: fits where almost nothing is left |
| Good for | Talking robots, information terminals, texts with English | Reading any text, appliances, devices with Wi-Fi or a display | Fixed sentences and numbers, clocks, sensors, adding a voice to an existing device |
| Flash (S3) | 709 KB | 326 to 474 KB (52 KB for kana only) | **39 KB** (23 KB for kana only) |
| Flash (ESP32 / C3) | 717 / 743 KB | 326 to 474 / 350 to 506 KB (52 / 75 KB for kana only) | **39 / 46 KB** (23 / 29 KB for kana only) |
| Peak RAM (P4, S3) | 269 KB | 89 to 226 KB (59 KB for kana only) | **27 KB** |
| Peak RAM (ESP32 / C3) | 187 / 182 KB | 89 to 215 / 98 to 179 KB (59 / 58 KB for kana only) | **26 / 26 KB** |
| Time for 1 s of speech, P4 / S3 | 0.30 / 0.54 s | 0.25 to 0.30 / 0.46 to 0.53 s | **0.16 / 0.31 s** |
| The same, ESP32 / C3 | 0.94 / **1.47** s (slower than real time on the C3) | 0.66 to 0.92 / 0.72 to 1.15 s | **0.33 / 0.56 s** |
| First sample, P4 / S3 | 95 / 162 ms | 73 to 100 / 128 to 165 ms | **31 / 60 ms** |
| The same, ESP32 / C3 | 411 / 651 ms | 283 to 406 / 305 to 496 ms | **65 / 133 ms** |
| Voices | 2 male, 2 female | 1 female, in three sizes | 1, made in two ways |
| Model that reads kanji | 253 KB | 253 KB, the same as mame | 5.6 KB, 1,050 kanji, others are skipped |
| English | spoken as English | 8,898 words in kana (optional) | letter by letter, or by simple rules |
| Port of | [mame-tts](https://github.com/shunmoridev/mame-tts) | [kome-tts](https://github.com/satoru-net/kome-tts) | [awa-tts](https://github.com/sizumita/awa-tts) |

- **If in doubt, take kome-tts-esp32.** Take mame-tts-esp32 for a choice of voices or English pronunciation, and awa-tts-esp32 if space is short or the sentences are known in advance
- **For the ESP32 and the ESP32-C3** take awa, or kome with the voice `kome-min` or `kome-30k`: they have time to spare. mame just keeps up on the ESP32, with both cores, and does not on the ESP32-C3
- The numbers come from the benchmarks of each project ([mame](https://github.com/kyoro/mame-tts-esp32/blob/main/docs/bench.md), [kome](https://github.com/kyoro/kome-tts-esp32/blob/main/docs/bench.md), [awa](https://github.com/kyoro/awa-tts-esp32/blob/main/docs/bench.md)), on the same boards with the same sentence. The flash size of mame was taken before the linker removes unused parts. 1 KB = 1,000 bytes
- The quality of the voices was not rated in a listening test. [Compare them by ear](https://kyoro.github.io/tts-esp32/)

## Install

- **Arduino IDE**: download the repository as ZIP and add it as a library. Partition Scheme: Huge APP. Enable PSRAM if the board has it. Board: ESP32 Dev Module or ESP32C3 Dev Module for these two chips.
- **PlatformIO**: `lib_deps = https://github.com/kyoro/mame-tts-esp32.git`, with [pioarduino](https://github.com/pioarduino/platform-espressif32) and `board_build.partitions = huge_app.csv`. See [examples/platformio.ini](examples/platformio.ini).
- **ESP-IDF** 5.3 or later (tested: 5.5.7), in `main/idf_component.yml`:

```yaml
dependencies:
  mame-tts-esp32:
    git: https://github.com/kyoro/mame-tts-esp32.git
```

The API is documented in [mame_tts.h](src/mame_tts.h) (C), [mame_tts_player.h](src/mame_tts_player.h) (background playback) and [MameTTS.h](src/MameTTS.h) (C++). The examples, and which of them were run on a board, are listed in the [Japanese README](README.md#サンプル).

## Agreement with mame-tts

Of 18,281 lines of text, 9 get other symbols than from the JavaScript original, all because activations are rounded to 16 bits and two candidates were almost equal. With the same random numbers, the samples agree to 26 dB or better from end to end. See [testing](docs/testing.md).

## License

[Apache License 2.0](LICENSE), Copyright 2026 Kyosuke Inoue. Pass on `LICENSE`, `NOTICE` and `LICENSES/` when you redistribute this, also inside firmware or a product.

**Where the models come from.** The three model files are unmodified copies from mame-tts. The Japanese voices were distilled from chibi-tts, which learned from synthetic speech of [Irodori-TTS v4.1-Small](https://huggingface.co/Aratako/Irodori-TTS-v4.1-Small) (MIT). According to mame-tts, the model card of Irodori-TTS does not say in detail which recordings it was trained on. Take this into account if you plan commercial use, and decide for yourself. More in [docs/DATA.md](docs/DATA.md).

**Responsible use.** Like mame-tts, we ask you not to imitate or impersonate real people without their clear consent, not to make deepfakes meant to deceive, and not to spread disinformation with synthetic speech. A voice may resemble a real person by accident. This is a request, not an additional license condition.

## Thanks

[mame-tts](https://github.com/shunmoridev/mame-tts), [chibi-tts](https://github.com/simulacra-inc/chibi-tts), [tiny-voca](https://github.com/n4ze3m/tiny-voca), [chibi-yomi](https://huggingface.co/simulacra-inc/chibi-yomi), [Haqumei](https://github.com/o24s/haqumei), [Irodori-TTS](https://huggingface.co/Aratako/Irodori-TTS-v4.1-Small), [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M), [CMUdict](https://github.com/cmusphinx/cmudict), [mecab-ipadic](https://github.com/taku910/mecab/tree/master/mecab-ipadic), [LovyanGFX](https://github.com/lovyan03/LovyanGFX), [pioarduino](https://github.com/pioarduino/platform-espressif32) and [ESP-IDF](https://github.com/espressif/esp-idf). [NOTICE](NOTICE) says what each of them contributed.
