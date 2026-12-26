// SPDX-License-Identifier: Apache-2.0
// The smallest example: speak a few sentences, one after another.
#include <stdio.h>
#include "board_audio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mame_tts.h"

void app_main(void) {
  ESP_ERROR_CHECK(board_audio_init(70));

  const mame_tts_config_t config = MAME_TTS_CONFIG_DEFAULT();
  mame_tts_t *tts;
  mame_tts_err_t err = mame_tts_create(&config, &tts);
  if (err) { printf("mame_tts_create: %s\n", mame_tts_error_name(err)); return; }

  static const char *const texts[] = {
      "こんにちは。豆のように小さな、音声合成です。",
      "12月26日の気温は、マイナス3.5度でした。",
      "Hello! I can speak English, too.",
  };
  for (int i = 0;; i = (i + 1) % 3) {
    mame_tts_options_t options = MAME_TTS_OPTIONS_DEFAULT();
    options.voice = i == 2 ? MAME_TTS_HEART : MAME_TTS_MIO;
    err = mame_tts_speak(tts, texts[i], &options, board_audio_write, NULL);

    mame_tts_stats_t s;
    mame_tts_get_stats(tts, &s);
    printf("%s: %s, %.2f s of speech, first sample after %.0f ms, %.2f of real time\n", texts[i], mame_tts_error_name(err),
           (double)s.samples / MAME_TTS_SAMPLE_RATE, s.first_audio_us / 1e3, (s.total_us - s.write_us) / 1e6 / ((double)s.samples / MAME_TTS_SAMPLE_RATE));
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}
