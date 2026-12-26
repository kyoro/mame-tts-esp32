# Tests

```sh
cmake -B build && cmake --build build -j && ctest --test-dir build -j8
cmake -B build-san -DMAME_TTS_SANITIZE=ON && cmake --build build-san -j && ctest --test-dir build-san -j8
```

| Test | Checks |
|---|---|
| `test_reference` | The floating point reference against samples and parameters computed by mame-tts |
| `test_voice` | The integer version against the same |
| `test_api` | Options, errors, cancelling, user words, notation, 120 repetitions with stable memory, a failed allocation at every limit, damaged models, random text |
| `tests/device_player` | On a board with a speaker: queue, stop, gaps, leaks over 100 texts |
| `examples/esp_idf/benchmark` | On a board: vector instructions against C, speed, memory |

## Against mame-tts

`tests/fixtures` holds three small results of mame-tts. For all of them, and for texts, clone mame-tts at the commit named in [NOTICE](../NOTICE) and use Node.js:

```sh
node tools/export_reference.mjs ../mame-tts voice /tmp/ref            # 60 results
build/test_voice models /tmp/ref/*.mtf
tools/compare_upstream.sh ../mame-tts build/dump_text /tmp/text       # 3000 lines; more: add a number
```

Results for 1.0.0, taken before the version number was set:

- **Text.** 18,281 lines, 9 differ, and none of 280 longer texts. In a build with 23 bit activations none differ, so the cause is rounding, not the rules.
- **Voice.** 60 results: durations moved by 1 frame in total over 2,336 symbols; the vocoder alone 53.7 dB; end to end at least 26 dB, because small differences in pitch move the phase.
- **Chips.** The samples of both boards agree with the ones of a computer to 37–56 dB; the number of samples is equal. They differ slightly from each other because of the last bits of floating point.

## Speaker

A sentence played by each board (ESP-IDF) was recorded for five seconds with the microphone of the FNK0104B and compared with the computed samples. There is one clear correlation peak, 190 times the rms of the correlation for the ESP32-S3 (whole sentence) and 122 times for the ESP32-P4 (the first 3.6 of 4.4 seconds). The Arduino sketch Speak on the ESP32-P4 gave 122 times as well. This shows that the speech comes out of the speakers at the right speed. It is no judgement of the sound quality.
