// SPDX-License-Identifier: Apache-2.0
// Measures the engine without any audio hardware. Results: docs/bench.md
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include "esp_chip_info.h"
#include "esp_cpu.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_private/esp_clk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "internal/kernels.h"
#include "mame_tts.h"
#include "mbedtls/base64.h"

static const char *const kTexts[] = {
    "豆です。",
    "こんにちは。小さなマイコンだけで、音声を合成しています。",
    "12月26日の気温は、マイナス3.5度でした。USBケーブルを2本、忘れずに持ってきてください！",
    "Hello world. This voice is made on a small chip.",
};

static void heap_line(const char *when) {
  const uint32_t in = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, ext = MALLOC_CAP_SPIRAM;
  printf("heap %-14s internal free %u min %u largest %u | psram free %u min %u\n", when, (unsigned)heap_caps_get_free_size(in), (unsigned)heap_caps_get_minimum_free_size(in),
         (unsigned)heap_caps_get_largest_free_block(in), (unsigned)heap_caps_get_free_size(ext), (unsigned)heap_caps_get_minimum_free_size(ext));
}

static bool count(void *user, const int16_t *pcm, size_t n) {
  uint32_t &sum = *(uint32_t *)user;
  for (size_t i = 0; i < n; i++) sum = (sum ^ (uint16_t)pcm[i]) * 16777619u;
  return true;
}

static void bench(mame_tts_t *tts, int trials) {
  printf("| text | voice | audio s | first audio ms (median / p95) | RTF (median / p95) | text | encoder | decoder | vocoder ms | peak bytes |\n");
  for (int t = 0; t < (int)(sizeof kTexts / sizeof *kTexts); t++) for (int voice : {0, 1}) {
    if (voice && t != 1) continue;  // voice 0 costs a little more: its phases are noisy
    static float first[50], rtf[50]; mame_tts_stats_t s = {}; uint32_t sum = 0, last = 0; bool same = true;
    mame_tts_options_t o = MAME_TTS_OPTIONS_DEFAULT(); o.voice = voice;
    for (int i = 0; i < trials; i++) {
      sum = 2166136261u;
      const mame_tts_err_t e = mame_tts_speak(tts, kTexts[t], &o, count, &sum);
      if (e) { printf("error: %s\n", mame_tts_error_name(e)); return; }
      same = same && (!i || sum == last); last = sum;
      mame_tts_get_stats(tts, &s);
      first[i] = s.first_audio_us / 1e3f; rtf[i] = (s.total_us - s.write_us) / 1e6f / ((float)s.samples / MAME_TTS_SAMPLE_RATE);
      vTaskDelay(1);
    }
    std::sort(first, first + trials); std::sort(rtf, rtf + trials);
    const int p95 = (trials * 95 + 99) / 100 - 1;
    printf("| %d | %s | %.2f | %.1f / %.1f | %.3f / %.3f | %.1f | %.1f | %.1f | %.1f | %u | %08x%s\n", t, mame_tts_voice_name(voice), (float)s.samples / MAME_TTS_SAMPLE_RATE, first[trials / 2], first[p95], rtf[trials / 2], rtf[p95],
           s.text_us / 1e3, s.encoder_us / 1e3, s.decoder_us / 1e3, s.vocoder_us / 1e3, (unsigned)s.memory_peak, (unsigned)last, same ? "" : " DIFFERENT EACH TIME");
  }
}

// The samples in base64, to compare them on a computer with tools/capture.py.
static bool dump(void *, const int16_t *pcm, size_t n) {
  unsigned char line[400]; size_t len;
  mbedtls_base64_encode(line, sizeof line, &len, (const unsigned char *)pcm, n * 2);
  printf("PCM %.*s\n", (int)len, line);
  return true;
}

/// The vector kernel must give exactly what the plain one gives.
static void check_kernel() {
#if !MAME_FIXED
  using namespace mame;
  static int16_t a0[kMaxInner + 16] __attribute__((aligned(16))), w[(kMaxInner + 8) * 8] __attribute__((aligned(16)));
  int16_t *const a = a0 + kShift;
  uint32_t r = 1, bad = 0, t0, c = 0, v = 0;
  auto rnd = [&] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r; };
  for (int i = 0; i < 300; i++) {
    const int k = i < 200 ? 8 * (1 + rnd() % (kMaxInner / 8)) : 144; int32_t x[8], y[8];
    for (int j = 0; j < k; j++) a[j] = i % 3 ? (int16_t)(rnd() % 65535 - 32767) : (rnd() & 1 ? 32767 : -32767);
    for (int j = 0; j < 8 * k; j++) w[j] = (int16_t)(i % 3 ? 2 * (rnd() % 16) - 15 : (rnd() & 1 ? 15 : -15));
    t0 = esp_cpu_get_cycle_count(); dot8_c(a, w, k, x); if (k == 144) c = esp_cpu_get_cycle_count() - t0;
    t0 = esp_cpu_get_cycle_count(); dot8(a, w, k, y); if (k == 144) v = esp_cpu_get_cycle_count() - t0;
    if (memcmp(x, y, sizeof x) && bad++ < 2) for (int j = 0; j < 8; j++) printf("k %d lane %d: %ld, should be %ld\n", k, j, (long)y[j], (long)x[j]);
  }
  printf("kernel check: %u of 300 differ. 144 x 8 products: %u cycles, plain C %u\n", (unsigned)bad, (unsigned)v, (unsigned)c);
#endif
}

extern "C" void app_main(void) {
  vTaskDelay(pdMS_TO_TICKS(1500));
  esp_chip_info_t c; esp_chip_info(&c);
  printf("\nmame-tts-esp32 %s, IDF %s, %s rev %d.%d, %d MHz, kernel %s\n", MAME_TTS_VERSION, esp_get_idf_version(), CONFIG_IDF_TARGET, c.revision / 100, c.revision % 100, esp_clk_cpu_freq() / 1000000, mame_tts_kernel_name());
  heap_line("at start");
  check_kernel();
  const mame_tts_config_t all = MAME_TTS_CONFIG_DEFAULT();
  struct { const char *name; bool internal, low, flash; } modes[] = {{"default", false, false, false},
#if CONFIG_SPIRAM
      {"models read from flash", false, false, true},
#endif
      {"internal RAM only, low memory", true, true, true}};
  for (auto &m : modes) {
    mame_tts_config_t cfg = all; cfg.internal_ram_only = m.internal; cfg.low_memory = m.low; cfg.models_in_flash = m.flash;
    mame_tts_t *tts;
    const mame_tts_err_t e = mame_tts_create(&cfg, &tts);
    printf("\n== %s: %s\n", m.name, mame_tts_error_name(e));
    if (e) continue;
    heap_line("created");
    bench(tts, MAME_FIXED ? 1 : m.flash || MAME_COMPACT ? 3 : 10);  // the times hardly change
    heap_line("after");
    printf("stack left %u\n", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    if (!m.flash) for (const char *t : kTexts) {
      char b[400]; mame_tts_kana(tts, t, b, sizeof b); printf("TEXT %s\nKANA %s\n", t, b);
      mame_tts_speak(tts, t, nullptr, dump, nullptr); printf("END\n");
    }
    mame_tts_destroy(tts);
    heap_line("destroyed");
  }
  printf("DONE\n");
}
