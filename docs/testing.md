# Tests

[← mame-tts-esp32](../README.en.md) | [Guide to all three sisters](https://github.com/kyoro/tts-esp32/blob/main/README.en.md)

```sh
cmake -B build && cmake --build build -j && ctest --test-dir build -j8
cmake -B build-san -DMAME_TTS_SANITIZE=ON && cmake --build build-san -j && ctest --test-dir build-san -j8
cmake -B build-fixed -DMAME_TTS_FIXED=ON && cmake --build build-fixed -j && ctest --test-dir build-fixed -j8     # the engine of the ESP32-C3
cmake -B build-compact -DMAME_TTS_COMPACT=ON && cmake --build build-compact -j && ctest --test-dir build-compact -j8   # that of the ESP32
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

## The ESP32 and the ESP32-C3, 1.1.0

- **ESP32.** The samples agree with the ones of a computer (compact engine) to 29 to 41 dB in the four texts of the benchmark, and are the same with one core and with two.
- **ESP32-C3.** Its pitch differs a little from that of the floats, the pulses move, and subtracting the samples says nothing. So the magnitudes of the spectra are compared: 73 dB and more against the same engine on a computer, one text bit for bit, and 30 dB and more against the floating-point engine. One of the four texts is one frame (10.7 ms) shorter.
- **The ESP32-S3 and the ESP32-P4 are unchanged.** Of the functions in the compiled library, 306 of 311 (S3) and 156 of 159 (P4) are the same machine code as in 1.0.0, among them all kernels, the convolutions and the vocoder. The others prepare calls, read text or start the player. On a computer the standard build makes the same samples as 1.0.0, bit for bit. These two boards were not connected for 1.1.0.
- The tests above pass in every variant, also with the sanitizers and with warnings as errors.
- Arduino core 3.3: [NoSpeaker](../examples/NoSpeaker) ran on both boards, and so did [pcm](../examples/esp_idf/pcm) and [serial_speaker](../examples/esp_idf/serial_speaker) with ESP-IDF, the last one through the I2S driver. **Nothing was connected to the pins, and nobody listened.**

## Speaker

A sentence played by each board (ESP-IDF) was recorded for five seconds with the microphone of the FNK0104B and compared with the computed samples. There is one clear correlation peak, 190 times the rms of the correlation for the ESP32-S3 (whole sentence) and 122 times for the ESP32-P4 (the first 3.6 of 4.4 seconds). The Arduino sketch Speak on the ESP32-P4 gave 122 times as well. This shows that the speech comes out of the speakers at the right speed. It is no judgement of the sound quality.
