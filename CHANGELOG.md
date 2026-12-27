# Changelog

## 1.1.0 — 2026-12-27

- The original ESP32 and the ESP32-C3, without PSRAM, with all voices and both languages.
  The ESP32 needs both cores and is about as fast as real time (0.92 to 1.20), the ESP32-C3
  is slower than real time (1.47 to 1.83); see the [benchmarks](docs/bench.md)
- Engines with less memory for these two: at most 189 KB instead of 269 KB
- `MAME_TTS_ONE_CORE` keeps the second core of the ESP32 free
- An engine that computes with whole numbers only, for the ESP32-C3
- `attach()` and the C player choose buffers to suit the chip, and `attach()` takes their sizes
- New ESP-IDF example `pcm`, which needs no speaker
- Nothing changes for the ESP32-S3 and the ESP32-P4: the samples are the same as in 1.0.0,
  bit for bit on a computer. See [testing](docs/testing.md)

## 1.0.0 — 2026-12-26

First public release: a C++ port of mame-tts at commit
`df103c0fbfa4c4c5faf68404fb35f94f49831b5c` for ESP32-S3 and ESP32-P4.

- Text to speech for Japanese and English, four voices, C and C++ API
- Vector kernels for both chips
- Background player without gaps
- Examples for Arduino and ESP-IDF, and an [Arduino reference](docs/arduino.md)
