// SPDX-License-Identifier: Apache-2.0
// On the board, through the speaker: queue, stop, gaps, leaks, long use. Prints DONE at the end.
#include <stdio.h>
#include "board_audio.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mame_tts_player.h"

static int failures;
#define CHECK(c) do { if (!(c)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

extern "C" void app_main(void) {
  vTaskDelay(pdMS_TO_TICKS(1500));
  ESP_ERROR_CHECK(board_audio_init(60));
  const mame_tts_config_t c = MAME_TTS_CONFIG_DEFAULT();
  mame_tts_t *t; mame_tts_player_t *p; mame_tts_player_stats_t s;
  CHECK(!mame_tts_create(&c, &t));
  mame_tts_player_config_t pc = {}; pc.tts = t; pc.write = board_audio_write; pc.core = 1;
  CHECK(!mame_tts_player_create(&pc, &p));

  // Two texts, several sentences: no gaps, and the time fits the length of the speech
  int64_t t0 = esp_timer_get_time();
  mame_tts_player_say(p, "こんにちは。小さなマイコンだけで、音声を合成しています。途切れずに聞こえますか？", nullptr);
  mame_tts_player_say(p, "Hello world. This is the second text.", nullptr);
  CHECK(mame_tts_player_busy(p)); CHECK(mame_tts_player_wait(p, 30000)); CHECK(!mame_tts_player_busy(p));
  mame_tts_player_get_stats(p, &s);
  printf("two texts: %.2f s, spoken %u failed %u underruns %u\n", (esp_timer_get_time() - t0) / 1e6, (unsigned)s.spoken, (unsigned)s.failed, (unsigned)s.underruns);
  CHECK(s.spoken == 2 && !s.failed && !s.underruns);

  // Stopping is quick, and the next text is not disturbed
  mame_tts_player_say(p, "この文は、すぐに止められてしまいます。", nullptr);
  mame_tts_player_say(p, "この文は、聞こえません。", nullptr);
  vTaskDelay(pdMS_TO_TICKS(700));
  t0 = esp_timer_get_time(); mame_tts_player_stop(p); CHECK(mame_tts_player_wait(p, 1000));
  printf("stopped after %.0f ms\n", (esp_timer_get_time() - t0) / 1e3);
  mame_tts_player_say(p, "はい。", nullptr); CHECK(mame_tts_player_wait(p, 5000));

  // Errors
  mame_tts_player_say_kana(p, "漢字", nullptr); mame_tts_player_say(p, "。", nullptr); CHECK(mame_tts_player_wait(p, 2000));
  mame_tts_player_get_stats(p, &s); CHECK(s.failed == 2 && s.last_error == MAME_TTS_ERR_EMPTY);

  // Many texts and stops, quietly
  mame_tts_options_t o = MAME_TTS_OPTIONS_DEFAULT(); o.volume = 0.02f; o.speed = 2;
  size_t first = 0;
  for (int i = 0; i < 100; i++) {
    o.voice = i & 3;
    CHECK(!mame_tts_player_say(p, i % 2 ? "短い文。" : "すこし長めの文です。Second one.", &o));
    if (i % 5 == 4) { vTaskDelay(pdMS_TO_TICKS(i * 70 % 400)); mame_tts_player_stop(p); }
    if (i % 5 == 1) CHECK(mame_tts_player_wait(p, 20000));
    if (i == 21) first = heap_caps_get_free_size(MALLOC_CAP_8BIT);
  }
  CHECK(mame_tts_player_wait(p, 20000)); vTaskDelay(10);
  mame_tts_player_get_stats(p, &s);
  printf("100 texts: spoken %u failed %u underruns %u, heap %d bytes less\n", (unsigned)s.spoken, (unsigned)s.failed, (unsigned)s.underruns, (int)(first - heap_caps_get_free_size(MALLOC_CAP_8BIT)));
  CHECK(s.underruns == 0);
  mame_tts_player_destroy(p); mame_tts_destroy(t);
  printf("%d failures\nDONE\n", failures);
}
