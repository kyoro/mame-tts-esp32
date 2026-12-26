// SPDX-License-Identifier: Apache-2.0
#include "cnn.h"
#include <algorithm>

namespace mame {
namespace {
constexpr int kReach = 3;  // the kernel is 7 wide

int widest(const CnnSpec &s) { int m = 1; for (int t = 0; t < s.layers(); t++) m = std::max(m, s.dilation(t)); return m; }
}  // namespace

bool Scratch::fit(const CnnSpec &s, int chunk) {
  const size_t rows_needed = (size_t)(2 * kReach * widest(s) + chunk) * s.d;
  auto room = [](auto &v, size_t n) { return v.size() >= n || (v.free(), v.exact(n)); };
  return chunk <= 32 && s.hidden <= kMaxInner && room(rows, rows_needed) && room(norm, rows_needed) && room(wide, (size_t)chunk * s.hidden) &&
         room(q, (size_t)chunk * s.hidden) && room(tile, 1) && room(dw, (size_t)7 * s.d) && room(affine, (size_t)2 * s.d);
}

bool CnnStream::init(const CnnSpec &spec, int chunk, int limit) {
  spec_ = spec; chunk_ = chunk;
  if (!layers_.exact(spec.layers())) return false;
  int at = 0;
  for (int t = 0; t < spec.layers(); t++) { const int dl = spec.dilation(t); layers_[t] = {dl, at, 0, 0, 0}; at += std::min(2 * kReach * dl, limit); }
  if (!hist_.exact((size_t)at * spec.d)) return false;
  reset();
  return true;
}

void CnnStream::reset() {
  flushed_ = 0;
  for (Layer &l : layers_) l.have = l.end = l.done = 0;
}

MAME_HOT int CnnStream::step(Scratch &s, int t, const float *h, int n, bool flush, float *out) {
  Layer &l = layers_[t];
  const int d = spec_.d, x = spec_.hidden, reach = kReach * l.dilation, block = t % spec_.blocks;
  float *hist = hist_.data() + (size_t)l.at * d, *rows = s.rows.data(), *norm = s.norm.data();
  const int base = l.end - l.have, total = l.have + n;
  memcpy(rows, hist, (size_t)l.have * d * sizeof(float));
  if (n) memcpy(rows + (size_t)l.have * d, h, (size_t)n * d * sizeof(float));
  l.end += n;
  const int from = l.done, to = flush ? std::min(l.end, from + chunk_) : std::max(from, l.end - reach), m = to - from;
  if (m > 0) {
    float *g = s.affine.data(), *b = g + d;
    for (int j = 0; j < d; j++) { g[j] = half_at(spec_.g, (size_t)t * d + j); b[j] = half_at(spec_.b, (size_t)t * d + j); }
    for (int i = 0; i < total; i++) normalize(rows + (size_t)i * d, norm + (size_t)i * d, d, g, b);
    // Depthwise weights: [channel][tap], one scale per channel.
    const Packed &dw = spec_.dw[block];
    float *w = s.dw.data();
    for (int j = 0, i = 0; j < d; j++) {
      const float half_scale = half_at(dw.scale, j) * 0.5f;
      for (int k = 0; k < 7; k++, i++) w[i] = (float)(2 * (dw.q[i >> 1] >> (i & 1) * 4 & 15) - 15) * half_scale;
    }
    float *line = s.wide.data();
    int16_t *q = s.q.data();
    for (int i = 0; i < m; i++) {
      const float *r[7];
      int lo = 7, hi = 0;
      for (int k = 0; k < 7; k++) {
        const int at = from + i + (k - kReach) * l.dilation;
        if (at >= 0 && at < l.end) { r[k] = norm + (size_t)(at - base) * d; lo = std::min(lo, k); hi = k + 1; }
      }
      if (lo == 0 && hi == 7) {
        const float *r0 = r[0], *r1 = r[1], *r2 = r[2], *r3 = r[3], *r4 = r[4], *r5 = r[5], *r6 = r[6], *v = w;
        for (int j = 0; j < d; j++, v += 7) line[j] = r0[j] * v[0] + r1[j] * v[1] + r2[j] * v[2] + r3[j] * v[3] + r4[j] * v[4] + r5[j] * v[5] + r6[j] * v[6];
      } else {
        for (int j = 0; j < d; j++) { float y = 0; for (int k = lo; k < hi; k++) y += r[k][j] * w[j * 7 + k]; line[j] = y; }
      }
      s.scale[i] = quantize(line, q + (size_t)i * d, d);
    }
    Tile &tile = s.tile[0];
    multiply(q, s.scale, m, spec_.w1[block], tile, s.wide.data(), x, false, true);
    for (int i = 0; i < m; i++) s.scale[i] = quantize(s.wide.data() + (size_t)i * x, q + (size_t)i * x, x);
    memcpy(out, rows + (size_t)(from - base) * d, (size_t)m * d * sizeof(float));
    multiply(q, s.scale, m, spec_.w2[block], tile, out, d, true, false);
  }
  l.done = to;
  const int keep = std::max(0, to - reach);
  l.have = l.end - keep;
  memcpy(hist, rows + (size_t)(keep - base) * d, (size_t)l.have * d * sizeof(float));
  return m;
}

int CnnStream::forward(Scratch &s, int from, int n, float *out) {
  for (int t = from; t < (int)layers_.size() && n; t++) n = step(s, t, out, n, false, out);
  for (int i = 0; i < n; i++) normalize(out + (size_t)i * spec_.d, out + (size_t)i * spec_.d, spec_.d, nullptr, nullptr);
  return n;
}

int CnnStream::push(Scratch &s, const float *h, int n, float *out) {
  return forward(s, 1, step(s, 0, h, n, false, out), out);
}

int CnnStream::finish(Scratch &s, float *out) {
  while (flushed_ < (int)layers_.size()) {
    Layer &l = layers_[flushed_];
    if (l.done == l.end) { flushed_++; continue; }
    const int n = forward(s, flushed_ + 1, step(s, flushed_, nullptr, 0, true, out), out);
    if (n) return n;
  }
  return 0;
}
}  // namespace mame
