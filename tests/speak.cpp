// SPDX-License-Identifier: Apache-2.0
// Command line: text to a WAV file on this computer.
#include <getopt.h>
#include "test_util.h"
#include "../src/mame_tts.h"

int main(int argc, char **argv) {
  std::string models = "src/models", out = "out.wav"; mame_tts_options_t o = MAME_TTS_OPTIONS_DEFAULT(); bool kana = false, show = false;
  for (int c; (c = getopt(argc, argv, "m:o:v:s:p:i:kr")) != -1;) switch (c) {
    case 'm': models = optarg; break; case 'o': out = optarg; break; case 'v': o.voice = atoi(optarg); break; case 's': o.speed = (float)atof(optarg); break;
    case 'p': o.pitch = (float)atof(optarg); break; case 'i': o.intonation = (float)atof(optarg); break; case 'k': kana = true; break; case 'r': show = true; break;
    default: fprintf(stderr, "usage: %s [-m models] [-o out.wav] [-v 0-3] [-s speed] [-p semitones] [-i intonation] [-k (kana)] [-r (print the reading)] text\n", argv[0]); return 2;
  }
  if (optind >= argc) { fprintf(stderr, "no text\n"); return 2; }
  const auto v = read_file(models + "/chibi-tts-looped-cnn.bin"), y = read_file(models + "/mame-yomi.bin"), e = read_file(models + "/english.bin");
  const mame_tts_config_t c{{v.data(), v.size()}, {y.data(), y.size()}, {e.data(), e.size()}, false, false, 0};
  mame_tts_t *t; mame_tts_err_t err = mame_tts_create(&c, &t);
  if (err) { fprintf(stderr, "%s\n", mame_tts_error_name(err)); return 1; }
  if (show) { char b[8192]; const int n = mame_tts_reading(t, argv[optind], b, sizeof b); if (n >= 0) puts(b); }
  std::vector<int16_t> pcm;
  err = (kana ? mame_tts_speak_kana : mame_tts_speak)(t, argv[optind], &o, [](void *u, const int16_t *p, size_t n) { auto &x = *(std::vector<int16_t> *)u; x.insert(x.end(), p, p + n); return true; }, &pcm);
  mame_tts_stats_t s; mame_tts_get_stats(t, &s); mame_tts_destroy(t);
  if (err) { fprintf(stderr, "%s\n", mame_tts_error_name(err)); return 1; }
  FILE *f = fopen(out.c_str(), "wb");
  if (!f) { perror(out.c_str()); return 1; }
  const uint32_t bytes = (uint32_t)pcm.size() * 2, h[] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 1 | 1 << 16, MAME_TTS_SAMPLE_RATE, MAME_TTS_SAMPLE_RATE * 2, 2 | 16 << 16, 0x61746164, bytes};
  fwrite(h, 4, 11, f); fwrite(pcm.data(), 2, pcm.size(), f); fclose(f);
  printf("%s: %.2f s, first audio after %.1f ms, RTF %.4f, %zu bytes at most\n", out.c_str(), pcm.size() / 24000., s.first_audio_us / 1e3, s.total_us / 1e6 / (pcm.size() / 24000.), s.memory_peak);
}
