# How it works

[← mame-tts-esp32](../README.en.md) | [Guide to all three sisters](https://github.com/kyoro/tts-esp32/blob/main/README.en.md)

```
text ── reader ──> symbols, pitch ── encoder ──> durations ── decoder ──> 135 parameters ── vocoder ──> samples
        mame-yomi, english           └──── chibi-tts-looped-cnn ────┘     every 10.7 ms      24 kHz
```

The models and the algorithms are those of [mame-tts](https://github.com/shunmoridev/mame-tts) at commit `df103c0`. This page is about what is different on a microcontroller.

| Source | What | Upstream |
|---|---|---|
| `internal/reader`, `yomi`, `english`, `text` | Text to symbols: sentences, numbers and dates, readings, accents, English | `mame-yomi.js`, `english.js` |
| `internal/voice`, `vocoder` | Symbols to samples | `chibi-tts-looped-cnn.js` |
| `internal/cnn`, `kernels`, `simd_*.S` | Convolutions and matrix products | `cnn.js`, `wasm/` |
| `internal/*_compact`, `*_fixed`, `fixed.h` | The voice with less memory (ESP32), and with whole numbers as well (ESP32-C3) | |
| `internal/cores` | Shares the work with the other core of the ESP32 | |
| `internal/tensors`, `json` | The model file format, with bounds checks | |
| `mame_tts` | Public C API | |
| `mame_tts_player` | Two tasks and a buffer for gapless playback | |
| `MameTTS.h`, `MameTTS_Boards.h` | C++ and Arduino | |
| `internal/optimize.h` | Compiles for speed under Arduino | |
| `reference/` | A plain floating point version of the voice, close to the JavaScript. For tests | |

## Numbers

Weights stay in 4 or 2 bits, as in the file. Eight columns at a time are unpacked to 16 bits in internal RAM and multiplied with a whole row of activations. Activations are rounded to 16 bits for each row, sums are exact 32 bit integers. So the vector instructions give exactly the same result as C, which the tests check on the chips. Normalization, depthwise convolutions, residuals and the vocoder use the FPU.

## Whole numbers

The ESP32-C3 has no floating-point unit; an operation on floats takes some 100 cycles there. `*_fixed.cpp` and `fixed.h` compute with 16 and 32 bits instead. The compiler's macros choose them for every chip without such a unit, and `-DMAME_TTS_FIXED` for a test on a computer. Two weights share one 32 bit word, 16 bits apart, so that one multiplication serves two columns. For this the activations are cut to about 10 bits, zeros are skipped, and after some ten products, or earlier if they are large, both sums move to 32 bits. The Fourier transform keeps as many bits as fit. Readings do not depend on this; the pitch differs by a very small amount.

## Streaming

The decoder's convolutions see 48 frames ahead at most. It keeps only the rows that are still needed, and makes sound as soon as they are complete. RAM therefore does not grow with the length of a sentence, except for symbols and durations. Long sentences are split as upstream does.

As in upstream's `stream()`, the volume is not normalized over the whole utterance; the same factor of 0.8 is applied.

## Memory

An engine allocates its large buffers when it is created, and reports what it used in `mame_tts_stats_t`. All allocations go through one place (`Heap`), which can be limited and remembers a failure; speaking then ends with `MAME_TTS_ERR_MEMORY` and the engine stays usable. There are no exceptions and no RTTI.

Three engines come from the same source. `optimize.h` chooses one for the chip:

| | Chips | Rows that wait | Computes with |
|---|---|---|---|
| Standard | ESP32-S3, ESP32-P4 | float | vector instructions, FPU |
| Compact, `MAME_TTS_COMPACT` | ESP32 | 16 bit, a factor for each row | MAC unit, FPU, both cores |
| Compact, `MAME_TTS_FIXED` | ESP32-C3 | 16 bit | whole numbers |

The compact engines always free the voice's buffers while text is read, as with `low_memory`.

## Tasks

`mame_tts_speak()` runs in the calling task. An engine does one thing at a time and returns `MAME_TTS_ERR_BUSY` otherwise; only `mame_tts_stop()` may be called from another task. On the ESP32 a helper task on the other core, with the priority of the caller, takes part while it speaks. The work is cut into pieces, and whichever core is free takes the next one, so the samples do not depend on who did what. If there is no memory for the task, everything runs on one core. `MAME_TTS_ONE_CORE` turns it off.

The player runs the engine on core 1, if there is one, and a small output task with a higher priority.
