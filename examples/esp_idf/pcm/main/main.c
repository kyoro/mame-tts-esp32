// SPDX-License-Identifier: Apache-2.0
// Needs only the chip: makes the samples, without a speaker. take() is the place to send
// them to an I2S amplifier, a file, a network or a radio.
#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mame_tts.h"

typedef struct { size_t samples; int peak; } sum_t;

// Gets the samples as soon as they are ready: mono, 16 bit, MAME_TTS_SAMPLE_RATE. false stops.
static bool take(void *user, const int16_t *pcm, size_t n) {
  sum_t *s = user;
  for (size_t i = 0; i < n; i++) if (abs(pcm[i]) > s->peak) s->peak = abs(pcm[i]);
  s->samples += n;
  return true;
}

void app_main(void) {
  const mame_tts_config_t config = MAME_TTS_CONFIG_DEFAULT();
  mame_tts_t *tts;
  mame_tts_err_t err = mame_tts_create(&config, &tts);
  if (err) { printf("mame_tts_create: %s\n", mame_tts_error_name(err)); return; }

  for (;;) {
    sum_t sum = {0};
    const mame_tts_options_t options = MAME_TTS_OPTIONS_DEFAULT();
    err = mame_tts_speak(tts, "こんにちは。小さなマイコンだけで、音声を合成しています。", &options, take, &sum);

    mame_tts_stats_t s;
    mame_tts_get_stats(tts, &s);
    const double seconds = (double)sum.samples / MAME_TTS_SAMPLE_RATE;
    printf("%s: %u samples = %.2f s, peak %d. First sample after %.0f ms, %.2f of real time, %u bytes of RAM\n", mame_tts_error_name(err),
           (unsigned)sum.samples, seconds, sum.peak, s.first_audio_us / 1e3, s.total_us / 1e6 / seconds, (unsigned)s.memory_peak);
    vTaskDelay(pdMS_TO_TICKS(3000));
  }
}
