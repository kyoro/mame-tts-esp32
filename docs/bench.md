# Performance

[← mame-tts-esp32](../README.en.md) | [Guide to all three sisters](https://github.com/kyoro/tts-esp32/blob/main/README.en.md)

Measured with [examples/esp_idf/benchmark](../examples/esp_idf/benchmark), ESP-IDF v5.5.7, `-O2`: the ESP32-S3 and the ESP32-P4 on 2026-12-26, before the version was set to 1.0.0, the ESP32 and the ESP32-C3 on 2026-12-27 with the code of 1.1.0. For the S3 and the P4, the inner loops of 1.1.0 are the same machine code as in 1.0.0, see [testing.md](testing.md); they were not measured again. No audio output: the samples go to a function that only computes a checksum.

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

ESP32 rev 3.1, 240 MHz, both cores, no PSRAM, 4 MB flash (quad, 80 MHz). 3 runs

| Text | Voice | Speech s | First sample ms | RTF | Text ms | Encoder ms | Decoder ms | Vocoder ms | RAM bytes |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | yamato | 0.84 | 381.2 / 381.2 | 1.198 / 1.198 | 59.7 | 62.1 | 640.8 | 233.0 | 186,400 |
| 1 | yamato | 4.44 | 416.4 / 416.5 | 0.980 / 0.980 | 292.7 | 233.8 | 2705.6 | 1087.1 | 187,192 |
| 1 | mio | 4.90 | 410.6 / 410.6 | 0.943 / 0.943 | 292.6 | 233.7 | 2915.4 | 1148.9 | 187,192 |
| 2 | yamato | 7.88 | 533.1 / 533.1 | 0.924 / 0.924 | 416.8 | 417.7 | 4523.5 | 1893.9 | 187,256 |
| 3 | yamato | 3.82 | 478.3 / 478.9 | 0.994 / 0.997 | 621.0 | 174.7 | 2039.5 | 942.0 | 188,920 |

ESP32-C3 rev 0.4, 160 MHz, one core, no floating-point unit, 4 MB flash (quad, 80 MHz). 3 runs

| Text | Voice | Speech s | First sample ms | RTF | Text ms | Encoder ms | Decoder ms | Vocoder ms | RAM bytes |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | yamato | 0.84 | 623.2 / 623.2 | 1.833 / 1.833 | 95.6 | 88.9 | 917.4 | 420.3 | 181,702 |
| 1 | yamato | 4.44 | 665.2 / 665.2 | 1.534 / 1.534 | 444.4 | 388.0 | 4111.8 | 1781.8 | 182,494 |
| 1 | mio | 4.91 | 651.0 / 651.0 | 1.470 / 1.470 | 444.2 | 388.5 | 4446.3 | 1848.8 | 182,494 |
| 2 | yamato | 7.87 | 909.5 / 909.5 | 1.469 / 1.469 | 669.3 | 735.1 | 7040.0 | 2989.4 | 182,558 |
| 3 | yamato | 3.82 | 840.1 / 840.1 | 1.705 / 1.705 | 1012.9 | 304.7 | 3587.0 | 1535.8 | 186,846 |

The ESP32 keeps up with real time in all but the shortest text, with little to spare. The ESP32-C3 does not: a text takes 1.5 to 1.8 times as long to make as to speak. [What to do then](arduino.md#esp32無印と-esp32-c3-で使う) (Japanese).

These two always read the models from flash, and always work as with `low_memory`: without PSRAM there is no other way.

With `MAME_TTS_ONE_CORE`, the ESP32 leaves its other core free and makes the same samples. An earlier build of 1.1.0, 3 runs:

| Text | Voice | RTF, both cores | RTF, one core | First sample ms, both / one | RAM bytes, both / one |
|---|---|---:|---:|---:|---:|
| 0 | yamato | 1.186 | 1.380 | 375 / 433 | 186,400 / 174,256 |
| 1 | yamato | 0.966 | 1.145 | 410 / 468 | |
| 1 | mio | 0.931 | 1.102 | 404 / 460 | |
| 2 | yamato | 0.911 | 1.087 | 525 / 606 | |
| 3 | yamato | 0.994 | 1.284 | 478 / 607 | 188,920 / 176,264 |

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

| Bytes | ESP32-S3 | ESP32-P4 | ESP32 | ESP32-C3 |
|---|---:|---:|---:|---:|
| Total | 709,166 | 719,582 | 717,017 | 742,635 |
| of these, models | 562,017 | 562,024 | about 562,000 | about 562,000 |

On the ESP32-C3, 25 KB of this is code that also takes internal RAM, 8 KB on the ESP32. The whole benchmark, with ESP-IDF, is 882,752 bytes on the ESP32 and 923,312 on the ESP32-C3, and the Arduino sketch Speak 1,060,808 bytes on the ESP32.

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

On the ESP32 and the ESP32-C3, which work without PSRAM:

| Bytes | ESP32 | ESP32-C3 |
|---|---:|---:|
| Allocated by an engine, at most | 188,920 | 186,846 |
| Free before `mame_tts_create()` / after it, in the benchmark | 287,516 / 207,672 | 295,108 / 210,828 |
| Least free while speaking, two engines one after the other | 85,512 | 98,780 |
| Stack used, of 12,288 | about 5,000 | about 4,700 |

The buffers that decide the speed are placed in internal RAM. On the ESP32-S3 with PSRAM, 85 KB of internal RAM were free after speaking in the benchmark, the largest block 35 KB. An application with Wi-Fi and a display needs to plan for this.

## Playing in the background

[serial_speaker](../examples/esp_idf/serial_speaker) through the I2S driver, with nothing connected to the pins, counting the gaps in the sound:

| | Texts | Gaps |
|---|---|---:|
| ESP32 | 1.3 to 7.9 s | 0 |
| ESP32-C3 | 1.3 s | 0 |
| ESP32-C3 | 4.4 s and 7.9 s | 1 in each |

## Kernel

Eight products of 144 values, the core of all models: 257 cycles on the ESP32-S3 (plain C 9,746) and 289 cycles on the ESP32-P4 (plain C 11,332). On the ESP32, with its MAC unit, 1,342 cycles (plain C 7,153). In 300 random and extreme cases it gave exactly the results of C. The ESP32-C3 has no such instructions: there, two weights share one 32 bit word and one multiplication, see [architecture.md](architecture.md). Single measurements, including the call.

## Repeat it

```sh
cd examples/esp_idf/benchmark
idf.py set-target esp32s3      # or esp32p4, esp32, esp32c3
idf.py -p PORT flash monitor
```
