# How it works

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
| `internal/tensors`, `json` | The model file format, with bounds checks | |
| `mame_tts` | Public C API | |
| `mame_tts_player` | Two tasks and a buffer for gapless playback | |
| `MameTTS.h`, `MameTTS_Boards.h` | C++ and Arduino | |
| `internal/optimize.h` | Compiles for speed under Arduino | |
| `reference/` | A plain floating point version of the voice, close to the JavaScript. For tests | |

## Numbers

Weights stay in 4 or 2 bits, as in the file. Eight columns at a time are unpacked to 16 bits in internal RAM and multiplied with a whole row of activations. Activations are rounded to 16 bits for each row, sums are exact 32 bit integers. So the vector instructions give exactly the same result as C, which the tests check on the chips. Normalization, depthwise convolutions, residuals and the vocoder use the FPU.

## Streaming

The decoder's convolutions see 48 frames ahead at most. It keeps only the rows that are still needed, and makes sound as soon as they are complete. RAM therefore does not grow with the length of a sentence, except for symbols and durations. Long sentences are split as upstream does.

As in upstream's `stream()`, the volume is not normalized over the whole utterance; the same factor of 0.8 is applied.

## Memory

An engine allocates its large buffers when it is created, and reports what it used in `mame_tts_stats_t`. All allocations go through one place (`Heap`), which can be limited and remembers a failure; speaking then ends with `MAME_TTS_ERR_MEMORY` and the engine stays usable. There are no exceptions and no RTTI.

## Tasks

`mame_tts_speak()` runs in the calling task. An engine does one thing at a time and returns `MAME_TTS_ERR_BUSY` otherwise; only `mame_tts_stop()` may be called from another task. The player runs the engine on core 1 and a small output task with a higher priority.
