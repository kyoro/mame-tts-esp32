// SPDX-License-Identifier: Apache-2.0
// Compares the acoustic model and vocoder with what upstream computed.
//   test_voice <models dir> <file.mtf>...
#include "test_util.h"
#include "../src/internal/voice.h"

#if MAME_FIXED
constexpr bool kWhole = true; constexpr float kUnit = 16777216;  // samples in Q24
static mame::Real parameter(float x) { return (mame::Real)lrintf(x * 262144); }
#else
constexpr bool kWhole = false; constexpr float kUnit = 1;
static mame::Real parameter(float x) { return x; }
#endif

/// How well the magnitudes of the spectra agree, in dB. Whole numbers move the pitch by some
/// 0.05 %, and after a hundred pulses the phases have little in common while nobody hears a difference.
static double spectra(const std::vector<float> &a, const std::vector<float> &b) {
  constexpr int N = 512; double p = 0, e = 0;
  static std::vector<double> co; if (co.empty()) for (int i = 0; i < N; i++) co.push_back(cos(2 * M_PI * i / N));
  for (size_t at = 0; at + N <= a.size() && at + N <= b.size(); at += N) for (int k = 2; k < N / 2; k += 3) {
    double r[2] = {0}, i[2] = {0};
    for (int n = 0; n < N; n++) { const double h = .5 - .5 * co[n], c = co[n * k % N] * h, s = co[(n * k + N / 4) % N] * h; r[0] += a[at + n] * c; i[0] += a[at + n] * s; r[1] += b[at + n] * c; i[1] += b[at + n] * s; }
    const double x = hypot(r[0], i[0]), y = hypot(r[1], i[1]); p += x * x; e += (x - y) * (x - y);
  }
  return 10 * log10(p / e);
}

struct Got { std::vector<float> params, pcm; std::vector<int> frames; };

/// The vocoder alone, fed with upstream's parameters. Skips the faded ends.
static double vocoder_snr(mame::Vocoder &v, const Reference &r, const mame::FixedNoise &fixed) {
  std::vector<float> y;
  auto sink = [&](const mame::Real *x, int n) { for (int i = 0; i < n; i++) y.push_back((float)x[i] / kUnit); };
  v.reset(r.voice == 0 ? 1.2f : 0, 1, fixed);
  for (int t = 0; t < r.T; t++) { mame::Real p[135]; for (int i = 0; i < 135; i++) p[i] = parameter(r.params[(size_t)t * 135 + i]); v.push(p, sink); }
  v.finish(sink);
  CHECK(y.size() == r.pcm.size());
  double e = 0, s = 0;
  for (size_t k = (size_t)r.frames.front() * 128; k < y.size() - (size_t)r.frames.back() * 128; k++) { const double x = y[k] - r.pcm[k]; e += x * x; s += (double)r.pcm[k] * r.pcm[k]; }
  return 10 * log10(s / e);
}

int main(int argc, char **argv) {
  const auto file = read_file(std::string(argv[1]) + "/chibi-tts-looped-cnn.bin");
  const auto noise = fixed_noise(300000, 1), phase = fixed_noise(600000, 2);
  mame::Heap heap;
  mame::Scratch scratch(heap);
  mame::VoiceModel voice(heap);
  CHECK(voice.load(file.data(), file.size()));
  CHECK(voice.prepare(scratch));
  printf("working memory %zu bytes\n", heap.now);
  mame::Vocoder vocoder(heap);
  CHECK(vocoder.init());
  double worst_vocoder = 1e9, worst_param = 0, worst_pcm = 0, worst_snr = 1e9;
  int moved = 0, symbols = 0;
  for (int i = 2; i < argc; i++) {
    const Reference r(argv[i]);
    if (r.lead < 0 && r.shift == 0 && r.range == 1 && r.bend.empty()) {
      const double snr = vocoder_snr(vocoder, r, {noise.data(), phase.data()});
      CHECK(snr > (kWhole ? 30 : 50), "%s: vocoder SNR %.1f dB", argv[i], snr);
      worst_vocoder = std::min(worst_vocoder, snr);
    }
    mame::Sequence in(heap);
    for (int k = 0; k < r.N; k++) in.add(r.ids[k], r.pitch[k]);
    in.length.append(r.length.data(), r.length.size()); in.bend.append(r.bend.data(), r.bend.size());
    mame::VoiceOptions o;
    o.voice = r.voice; o.speed = r.speed; o.shift = r.shift; o.range = r.range; o.lead = r.lead; o.fixed = {noise.data(), phase.data()};
    Got g;
    const mame::Probe probe{[](void *s, const float *v) { auto &p = ((Got *)s)->params; p.insert(p.end(), v, v + 135); }, [](void *s, int n) { ((Got *)s)->frames.push_back(n); }, &g};
    CHECK(voice.run(scratch, in, o, {[](void *s, const mame::Real *x, int n) { auto &p = ((Got *)s)->pcm; for (int i = 0; i < n; i++) p.push_back((float)x[i] / kUnit); return true; }, &g}, nullptr, &probe));
    int off = 0;
    for (int k = 0; k < r.N; k++) off += abs(g.frames[k] - r.frames[k]);
    moved += off; symbols += r.N;
    if (off) { printf("%s: durations differ by %d frames\n", argv[i], off); continue; }
    CHECK(g.params.size() == r.params.size() && g.pcm.size() == r.pcm.size(), "%s %zu %zu", argv[i], g.pcm.size(), r.pcm.size());
    if (g.params.size() != r.params.size() || g.pcm.size() != r.pcm.size()) continue;
    double p = 0, m = 0, e = 0, s = 0;
    for (size_t k = 0; k < r.params.size(); k++) p = std::max(p, (double)fabsf(g.params[k] - r.params[k]));
    for (size_t k = 0; k < r.pcm.size(); k++) { const double x = g.pcm[k] - r.pcm[k]; m = std::max(m, fabs(x)); e += x * x; s += (double)r.pcm[k] * r.pcm[k]; }
    double rms = 0; for (float x : g.pcm) rms += (double)x * x;
    CHECK(fabs(sqrt(rms / s) - 1) < (kWhole ? 2e-2 : 1e-3), "%s: rms ratio %f", argv[i], sqrt(rms / s));
    const double snr = kWhole ? spectra(r.pcm, g.pcm) : 10 * log10(s / e);
    // Rounding moves log F0 by about 1e-4, so the pulses slowly drift against
    // upstream's. That cannot be heard, but it limits the waveform match.
    CHECK(snr > 20, "%s: SNR %.1f dB", argv[i], snr);
    CHECK(p < (kWhole ? 0.2 : 0.02), "%s: parameter error %g", argv[i], p);
    worst_param = std::max(worst_param, p); worst_pcm = std::max(worst_pcm, m); worst_snr = std::min(worst_snr, snr);
  }
  printf("vocoder alone: worst SNR %.1f dB\n", worst_vocoder);
  printf("worst parameter error %.2g, sample error %.2g, %s %.1f dB; durations moved by %d frames over %d symbols\n", worst_param, worst_pcm, kWhole ? "magnitudes" : "SNR", worst_snr, moved, symbols);
  CHECK(moved * (kWhole ? 10 : 200) <= symbols);
  return report("voice");
}
