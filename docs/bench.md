# Performance

Measured on 2026-12-26 with [examples/esp_idf/benchmark](../examples/esp_idf/benchmark), before the version was set to 1.0.0, ESP-IDF v5.5.7, `-O2`. No audio output: the samples go to a function that only computes a checksum.

- **First sample**: from the call to the first call of the write function. What a speaker adds (the 120 ms the player collects, the DMA buffer, silence at the start of the speech) is not included.
- **RTF**: computing time divided by the length of the speech.
- Median / 95th percentile. All runs of a text gave identical samples.

Texts: 0 `豆です。` 1 `こんにちは。小さなマイコンだけで、音声を合成しています。` 2 `12月26日の気温は、マイナス3.5度でした。USBケーブルを2本、忘れずに持ってきてください！` 3 `Hello world. This voice is made on a small chip.`

## Default settings, 10 runs

ESP32-P4 rev 3.2, 400 MHz, PSRAM 200 MHz (Waveshare ESP32-P4-NANO)

| Text | Voice | Speech s | First sample ms | RTF | Text ms | Encoder ms | Decoder ms | Vocoder ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | yamato | 0.84 | 91.9 / 92.1 | 0.386 / 0.386 | 19.3 | 9.5 | 115.7 | 179.0 |
| 1 | yamato | 4.44 | 99.5 / 99.5 | 0.318 / 0.318 | 82.5 | 40.7 | 502.3 | 776.0 |
| 1 | mio | 4.90 | 94.8 / 94.8 | 0.303 / 0.303 | 82.5 | 40.6 | 540.8 | 812.2 |
| 2 | yamato | 7.88 | 133.8 / 133.8 | 0.313 / 0.313 | 116.8 | 75.5 | 849.8 | 1410.8 |
| 3 | yamato | 3.82 | 119.4 / 119.4 | 0.345 / 0.345 | 166.7 | 31.8 | 436.0 | 676.2 |

ESP32-S3 rev 0.2, 240 MHz, octal PSRAM 80 MHz (Freenove FNK0104B)

| Text | Voice | Speech s | First sample ms | RTF | Text ms | Encoder ms | Decoder ms | Vocoder ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | yamato | 0.84 | 158.4 / 158.7 | 0.661 / 0.662 | 28.7 | 18.7 | 215.0 | 291.7 |
| 1 | yamato | 4.44 | 169.7 / 169.8 | 0.564 / 0.564 | 123.8 | 73.9 | 912.8 | 1379.7 |
| 1 | mio | 4.90 | 162.2 / 162.3 | 0.542 / 0.542 | 123.7 | 73.6 | 982.0 | 1459.4 |
| 2 | yamato | 7.88 | 220.6 / 220.6 | 0.542 / 0.542 | 176.4 | 134.4 | 1530.6 | 2410.1 |
| 3 | yamato | 3.82 | 200.7 / 200.7 | 0.606 / 0.606 | 256.0 | 59.4 | 794.7 | 1192.3 |

## Other settings, 3 runs

| Settings | P4 RTF | P4 first sample | S3 RTF | S3 first sample |
|---|---:|---:|---:|---:|
| Models read from flash (`models_in_flash`) | 0.312–0.398 | 99–141 ms | 0.593–0.742 | 184–244 ms |
| No PSRAM, `low_memory` | 0.317–0.410 | 111 ms and more | 0.602–0.758 | 200–259 ms |

## Models, voices and options, 3 runs

Text 1, or the same words in kana with accents. ESP-IDF v5.5.7, medians.

| Settings | Models | Peak RAM | P4 RTF | P4 first sample | S3 RTF | S3 first sample |
|---|---:|---:|---:|---:|---:|---:|
| All models, text | 561,956 | 268,726 | 0.318 | 99.4 ms | 0.564 | 169.5 ms |
| All models, text, `low_memory` | 561,956 | 258,070 | 0.323 | 111.3 ms | 0.571 | 185.7 ms |
| Without english, text | 454,497 | 263,458 | 0.317 | 99.2 ms | 0.564 | 169.4 ms |
| Voice only, kana | 201,735 | 221,892 | 0.298 | 73.4 ms | 0.535 | 130.6 ms |
| Voice only, kana, `low_memory` | 201,735 | 221,812 | 0.304 | 85.4 ms | 0.542 | 146.8 ms |

`明日はWi-FiでESP32を3台つなぎます。Let's go!`: a long first sentence with English words takes longer to read.

| Voice | P4 RTF | P4 first sample | S3 RTF | S3 first sample |
|---|---:|---:|---:|---:|
| yamato | 0.335 | 165.4 ms | 0.570 | 269.8 ms |
| mio | 0.323 | 162.5 ms | 0.551 | 265.4 ms |
| heart | 0.323 | 166.3 ms | 0.551 | 271.6 ms |
| michael | 0.323 | 168.3 ms | 0.552 | 274.6 ms |

At speed 2, text 1 (2.26 s of speech) had an RTF of 0.352 on the P4 and 0.626 on the S3. Pitch +4 and intonation 1.5 changed nothing (0.317, P4 only).

User words, P4 only: adding 100 took 3.1 ms and about 4 KB; text 1 was as fast with 100 words as with none.

## Size of the library

Sum of the sections of the compiled component, `-O2`, before unused parts are removed by the linker, without the C library and the player.

| Bytes | ESP32-S3 | ESP32-P4 |
|---|---:|---:|
| Models | 562,017 | 562,024 |
| Code and tables | 147,149 | 157,558 |
| Total | 709,166 | 719,582 |

## Memory

| | Bytes |
|---|---:|
| Allocated by an engine, at most | 268,790 |
| The same with `low_memory` | about 258,000 |
| Internal RAM taken by `mame_tts_create()` with PSRAM, default / `low_memory` | 217,084 / 89,552 |
| Background player: internal RAM / sample buffer (PSRAM first) | 16,148 / 24,068 |
| Copy of the models in PSRAM (default if there is PSRAM) | 561,956 |
| Stack used, of 12,288 | about 5,100 |
| Models in flash | 561,956 |

The buffers that decide the speed are placed in internal RAM. On the ESP32-S3 with PSRAM, 85 KB of internal RAM were free after speaking in the benchmark, the largest block 35 KB. An application with Wi-Fi and a display needs to plan for this.

## Kernel

Eight products of 144 values, the core of all models: 257 cycles on the ESP32-S3 (plain C 9,746) and 289 cycles on the ESP32-P4 (plain C 11,332). Single measurements, including the call.

## Repeat it

```sh
cd examples/esp_idf/benchmark
idf.py set-target esp32s3      # or esp32p4
idf.py -p PORT flash monitor
```
