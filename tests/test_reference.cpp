// SPDX-License-Identifier: Apache-2.0
// Compares the reference port with upstream.   test_reference <models dir> <file.mtf>...
#include "test_util.h"
#include "../reference/voice_reference.h"
#include <algorithm>

int main(int argc, char **argv) {
  const auto file = read_file(std::string(argv[1]) + "/chibi-tts-looped-cnn.bin");
  const auto noise = fixed_noise(300000, 1), phase = fixed_noise(600000, 2);
  const VoiceReference voice(file.data(), file.size());
  double worst_param = 0, worst_pcm = 0;
  for (int i = 2; i < argc; i++) {
    const Reference r(argv[i]);
    if (r.lead >= 0) continue;  // trimming belongs to streaming
    ReferenceInput in{r.ids, r.pitch, r.length, r.bend, r.voice, r.speed, r.shift, r.range, noise.data(), phase.data()};
    const ReferenceOutput o = voice.run(in);
    CHECK(o.durations == r.frames, "%s", argv[i]);
    CHECK(o.params.size() == r.params.size() && o.pcm.size() == r.pcm.size(), "%s", argv[i]);
    if (o.pcm.size() != r.pcm.size()) continue;
    double p = 0, m = 0;
    for (size_t k = 0; k < r.params.size(); k++) p = std::max(p, (double)fabsf(o.params[k] - r.params[k]));
    for (size_t k = 0; k < r.pcm.size(); k++) m = std::max(m, (double)fabsf(o.pcm[k] - r.pcm[k]));
    // The largest difference upstream's own streaming test allows is 1e-3.
    CHECK(m < 2e-3, "%s: sample error %g", argv[i], m);
    CHECK(p < 1e-4, "%s: parameter error %g", argv[i], p);
    worst_param = std::max(worst_param, p); worst_pcm = std::max(worst_pcm, m);
  }
  printf("worst parameter error %.2g, sample error %.2g\n", worst_param, worst_pcm);
  return report("reference");
}
