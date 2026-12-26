// SPDX-License-Identifier: Apache-2.0
// Needs only the chip: gets the samples in a function, draws the loudness in the
// serial monitor and measures the speed. Use this to send the sound anywhere else.
#include <MameTTS.h>

MameTTS tts;

void setup() {
  Serial.begin(115200);
  if (!tts.begin()) { Serial.println(tts.errorName()); while (true) delay(1000); }
}

void loop() {
  int peak = 0, count = 0;
  const bool ok = tts.speak("こんにちは。Hello!", [&](const int16_t *pcm, size_t n) {
    for (size_t i = 0; i < n; i++) {
      peak = max(peak, abs(pcm[i]));
      if (++count % 1200) continue;  // 50 ms
      for (int k = 0; k < peak / 500; k++) Serial.print('#');
      Serial.println();
      peak = 0;
    }
    return true;  // false stops
  });
  const mame_tts_stats_t s = tts.stats();
  const float seconds = (float)s.samples / MAME_TTS_SAMPLE_RATE;
  Serial.printf("%s: %.2f s of speech, first sample after %.0f ms, %.2f of real time, %u bytes of RAM\n", tts.errorName(), seconds, s.first_audio_us / 1e3,
                (s.total_us - s.write_us) / 1e6 / seconds, (unsigned)s.memory_peak);
  (void)ok;
  delay(3000);
}
