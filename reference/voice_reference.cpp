// SPDX-License-Identifier: Apache-2.0
// Ported from src/chibi-tts-looped-cnn.js and src/matmul.js of mame-tts
// (Copyright 2026 shunmoridev, Apache-2.0). The method comes from chibi-tts
// (Copyright 2026 Sakasegawa) and tiny-voca (Muhammed Nazeem). See NOTICE.
#include "voice_reference.h"
#include "../src/internal/tensors.h"
#include <math.h>
#include <algorithm>
#include <functional>
#include <stdexcept>

namespace {
using Matrix = std::vector<float>;
using Doubles = std::vector<double>;
constexpr int D = 144, X = 288, SR = 24000, HOP = 256, OUT = 135;
constexpr double PI = 3.14159265358979323846;

Matrix matmul(const Matrix &a, int k, const Matrix &b, int m) {
  const int n = (int)a.size() / k;
  Matrix o((size_t)n * m);
  for (int i = 0; i < n; i++) for (int j = 0; j < k; j++) { const float x = a[i * k + j]; for (int l = 0; l < m; l++) o[i * m + l] += x * b[j * m + l]; }
  return o;
}
void normalize(Matrix &x, int d) {
  for (size_t i = 0; i < x.size(); i += d) {
    double s = 0; for (int j = 0; j < d; j++) s += (double)x[i + j] * x[i + j];
    s = 1 / sqrt(s / d + 1.2e-7);
    for (int j = 0; j < d; j++) x[i + j] = (float)(x[i + j] * s);
  }
}
void fft(Doubles &re, Doubles &im) {
  const int n = (int)re.size(); int lg = 0; while (1 << lg < n) lg++;
  for (int i = 0; i < n; i++) { int j = 0; for (int b = 0; b < lg; b++) j |= (i >> b & 1) << (lg - 1 - b); if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
  for (int h = 1; h < n; h *= 2) for (int i = 0; i < n; i += 2 * h) for (int j = 0; j < h; j++) {
    const double c = cos(PI * j / h), s = -sin(PI * j / h); const int a = i + j, b = a + h;
    const double x = re[b] * c - im[b] * s, y = re[b] * s + im[b] * c;
    re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y;
  }
}
/// Filters src with the cepstrum cep(j) every hop samples; turn(j, i) is added to the phase.
Matrix shape(const Matrix &src, int N, int hop, const std::function<void(int, Doubles &)> &cep, const std::function<double(int, int)> &turn) {
  const int H = N / 2, end = (int)src.size(), J = end / hop + 3;
  Doubles w(N), acc(end + 2 * N), sum(end + 2 * N);
  for (int i = 0; i < N; i++) w[i] = .5 - .5 * cos(2 * PI * i / N);
  for (int j = 0; j < J; j++) {
    Doubles a(N), b(N), x(N), y(N);
    cep(j, a); fft(a, b);
    for (int i = 0; i < N; i++) { const int s = j * hop - H + i; x[i] = s >= 0 && s < end ? src[s] * w[i] : 0; }
    fft(x, y);
    for (int i = 0; i <= H; i++) {
      const double g = exp(std::min(6., std::max(-14., a[i]))), t = b[i] + (turn ? turn(j, i) : 0), c = g * cos(t), s = g * sin(t);
      const double r = x[i] * c - y[i] * s, m = i && i < H ? x[i] * s + y[i] * c : 0;
      x[i] = r; y[i] = -m; if (i && i < H) { x[N - i] = r; y[N - i] = m; }
    }
    fft(x, y);
    for (int i = 0; i < N; i++) { acc[j * hop + i] += x[i] / N * w[i]; sum[j * hop + i] += w[i] * w[i]; }
  }
  Matrix o(end);
  for (int i = 0; i < end; i++) o[i] = (float)(acc[i + H] / sum[i + H]);
  return o;
}
Matrix vocode(const Matrix &v, double rough, const float *noise, const float *phase) {
  const int T = (int)v.size() / OUT;
  auto g = [&](int t, int k) { return (double)v[t * OUT + k]; };
  auto f0 = [&](int t) { return log(std::min(1100., std::max(50., 200 * exp(g(t, 0))))); };
  auto lift = [](int i) { return i ? 1 / (1 + i / 4.) : 2; };
  Matrix p(T * HOP), z(noise, noise + T * HOP);
  double c = 0;
  for (int t = 0; t < T; t++) {
    const double a = f0(t), b = f0(std::min(t + 1, T - 1));
    for (int i = 0; i < HOP; i++) {
      const double f = exp(a + (b - a) * i / HOP); c += f / SR; c -= floor(c);
      const double th = 2 * PI * c, h = std::max(1., .47 * SR / f), n = floor(h), d = 2 * sin(th / 2);
      p[t * HOP + i] = (float)(((fabs(d) < 1e-6 ? n : sin((n + .5) * th) / d - .5) + (h - n) * cos((n + 1) * th)) * sqrt(2 / h));
    }
  }
  double K[5], norm = 0;
  for (int i = 0; i < 5; i++) { K[i] = .5 - .5 * cos(2 * PI * (i + 1) / 7); norm += K[i] * K[i]; }
  norm = sqrt(norm);
  auto turn = [&](int j, int i) { const double r = std::min(1., std::max(0., (i * (double)SR / 512 - 500) / 1500)) * rough / norm; double s = 0; for (int k = 0; k < 5; k++) s += K[k] * phase[(j + k) * 257 + i]; return s * r; };
  Matrix x = shape(p, 512, 128, [&](int j, Doubles &a) {
    const int s = std::min(j, 2 * T - 1), k = s >> 1, q = std::min((s + 1) >> 1, T - 1);
    for (int i = 0; i < 80; i++) a[i] = .5 * (g(k, 1 + i) + g(q, 1 + i)) * lift(i);
    for (int i = 0; i < 16; i++) a[511 - i] = .5 * (g(k, 81 + i) + g(q, 81 + i)) * lift(i + 1);
    a[0] += g(k, 97 + s % 2); }, rough ? turn : std::function<double(int, int)>());
  const Matrix y = shape(z, 256, 64, [&](int j, Doubles &a) { const int s = std::min(j, 4 * T - 1), k = s >> 2; for (int i = 0; i < 32; i++) a[i] = g(k, 99 + i) * lift(i); a[0] += g(k, 131 + s % 4); }, {});
  for (size_t i = 0; i < x.size(); i++) x[i] += y[i];
  return x;
}
}  // namespace

VoiceReference::VoiceReference(const uint8_t *data, size_t size) {
  mame::Tensors t;
  if (!t.open(data, size)) throw std::runtime_error("bad model");
  auto packed = [&](const std::string &n, int rows, int cols, bool by_column) {
    mame::Packed p; if (!t.packed(n.c_str(), rows, cols, 4, by_column, p)) throw std::runtime_error("missing " + n);
    Matrix &o = w_[n]; o.resize((size_t)rows * cols);
    for (size_t i = 0; i < o.size(); i++) o[i] = (float)(((p.q[i >> 1] >> (i & 1) * 4 & 15) - 7.5) * mame::half_at(p.scale, by_column ? i % cols : i / cols));
  };
  auto half = [&](const std::string &n, size_t count) { const uint8_t *p = t.half(n.c_str(), count); if (!p) throw std::runtime_error("missing " + n); for (size_t i = 0; i < count; i++) w_[n].push_back(mame::half_at(p, i)); };
  packed("tok", 93, D, false); packed("pit", 4, D, false); packed("dur", D, 2, true); packed("out", D, OUT, true);
  for (const char *n : {"v1", "v2", "pos"}) half(n, 4 * D);
  half("durb", 2); for (const char *n : {"outb", "mean", "std"}) half(n, OUT);
  for (const std::string s : {"enc", "dec"}) {
    for (const std::string b : {".0", ".1"}) { packed(s + ".dw" + b, D, 7, false); packed(s + ".w1" + b, D, X, true); packed(s + ".w2" + b, X, D, true); }
    half(s + ".g", (s == "enc" ? 4 : 8) * D); half(s + ".b", (s == "enc" ? 4 : 8) * D);
  }
}

Matrix VoiceReference::stack(const std::string &name, Matrix h, int loops) const {
  const Matrix &g = w_.at(name + ".g"), &b = w_.at(name + ".b");
  const int n = (int)h.size() / D;
  for (int t = 0; t < 2 * loops; t++) {
    const std::string block = t % 2 ? ".1" : ".0"; const Matrix &dw = w_.at(name + ".dw" + block);
    const int dl = 1 << (t / 2 % 3);
    Matrix r = h, y = h;
    std::fill(y.begin(), y.end(), 0.f);
    normalize(r, D);
    for (int i = 0; i < n * D; i++) r[i] = r[i] * g[t * D + i % D] + b[t * D + i % D];
    for (int i = 0; i < n; i++) for (int k = 0; k < 7; k++) { const int s = i + (k - 3) * dl; if (s >= 0 && s < n) for (int j = 0; j < D; j++) y[i * D + j] += r[s * D + j] * dw[j * 7 + k]; }
    Matrix a = matmul(y, D, w_.at(name + ".w1" + block), X);
    for (float &x : a) x = std::max(x, 0.f);
    const Matrix z = matmul(a, X, w_.at(name + ".w2" + block), D);
    for (size_t i = 0; i < h.size(); i++) h[i] += z[i];
  }
  normalize(h, D);
  return h;
}

ReferenceOutput VoiceReference::run(const ReferenceInput &in) const {
  static const double MID[] = {-.24, .778, -.12, -.653};
  const int N = (int)in.ids.size(), voice = in.voice;
  const Matrix &tok = w_.at("tok"), &pit = w_.at("pit"), &v1 = w_.at("v1"), &v2 = w_.at("v2"), &pos = w_.at("pos"), &durb = w_.at("durb"), &outb = w_.at("outb"), &mean = w_.at("mean"), &std_ = w_.at("std");
  Matrix h(N * D);
  for (int i = 0; i < N; i++) for (int j = 0; j < D; j++) h[i * D + j] = tok[in.ids[i] * D + j] + pit[in.pitch[i] * D + j] + v1[voice * D + j];
  normalize(h, D);
  const Matrix e = stack("enc", h, 2), u = matmul(e, D, w_.at("dur"), 2);
  ReferenceOutput o;
  Matrix x; Doubles shift;
  for (int i = 0; i < N; i++) {
    const int id = in.ids[i]; const bool on = id == 4 || id >= 8 || id == 1 || id == 2 || u[i * 2 + 1] + durb[1] > 0;
    const double L = expm1(std::min(6., std::max(0., (double)u[i * 2] + durb[0])));
    const int T = on ? (int)std::max(1., floor(L * (in.length.empty() ? 1 : in.length[i]) / in.speed + .5)) : 0;
    o.durations.push_back(T);
    for (int k = 0; k < T; k++) {
      const double r = (k + .5) / T, f[] = {r, 1 - r, log1p(T) / 4, std::min(std::min(k, T - 1 - k), 8) / 8.};
      for (int j = 0; j < D; j++) { double s = (double)e[i * D + j] + v2[voice * D + j]; for (int q = 0; q < 4; q++) s += f[q] * pos[q * D + j]; x.push_back((float)s); }
      double b = 0;
      if (!in.bend.empty()) { const float *p = &in.bend[3 * i]; b = r < .25 ? p[0] + (p[1] - p[0]) * r * 4 : r > .75 ? p[1] + (p[2] - p[1]) * (r - .75) * 4 : p[1]; }
      shift.push_back(b);
    }
  }
  normalize(x, D);
  o.params = matmul(stack("dec", x, 4), D, w_.at("out"), OUT);
  for (size_t i = 0; i < o.params.size(); i++) { const int k = i % OUT; o.params[i] = (o.params[i] + outb[k]) * std_[k] + mean[k]; }
  Matrix v = o.params;
  for (size_t t = 0; t < shift.size(); t++) v[t * OUT] = (float)(MID[voice] + (v[t * OUT] - MID[voice]) * in.range + in.shift + shift[t]);
  o.pcm = vocode(v, voice == 0 ? 1.2 : 0, in.noise, in.phase);
  const double a = o.durations.front() * HOP / 4., b = o.durations.back() * HOP / 4., S = (double)o.pcm.size();
  auto fade = [](double z) { return .5 - .5 * cos(PI * std::min(1., std::max(0., z))); };
  for (size_t i = 0; i < o.pcm.size(); i++) o.pcm[i] = (float)(o.pcm[i] * fade((i - a) / a) * fade((S - b - i) / b));
  return o;
}
