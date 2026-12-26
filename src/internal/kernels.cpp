// SPDX-License-Identifier: Apache-2.0
#include "kernels.h"
#include <math.h>

namespace mame {

float half(const uint8_t *p) {
  const uint32_t x = p[0] | p[1] << 8, e = x >> 10 & 31, f = x & 1023, s = x >> 15 << 31;
  union { uint32_t u; float f; } v;
  if (!e) { v.f = (float)f * (1.0f / 16777216.0f); v.u |= s; return v.f; }  // subnormal: f * 2^-24
  v.u = s | (e + 112) << 23 | f << 13;  // like upstream, 31 is an ordinary exponent
  return v.f;
}

MAME_HOT float quantize(const float *x, int16_t *q, int n) {
  float top = 0;
  for (int i = 0; i < n; i++) { const float a = fabsf(x[i]); if (a > top) top = a; }
  if (!(top > 1e-30f)) { memset(q, 0, n * sizeof *q); return 0; }
  // Adding 1.5 * 2^23 leaves the rounded integer in the low mantissa bits.
  const float inv = 32767.0f / top;
  for (int i = 0; i < n; i++) {
    union { float f; int32_t i; } v;
    v.f = x[i] * inv + 12582912.0f;
    q[i] = (int16_t)(v.i & 0xffff);
  }
  return top / 32767.0f;
}

MAME_HOT void dot8_c(const int16_t *a, const int16_t *w, int k, int32_t *out) {
  int32_t s[kLanes] = {0};
  for (int i = 0; i < k; i++, w += kLanes) {
    const int32_t x = a[i];
    for (int j = 0; j < kLanes; j++) s[j] += x * w[j];
  }
  for (int j = 0; j < kLanes; j++) out[j] = s[j];
}

namespace {
/// Two unpacked weights per nibble pair (4 bit) or per nibble (2 bit).
struct Tables {
  uint32_t four[256], two[16];
  Tables() {
    for (int i = 0; i < 256; i++) four[i] = (uint16_t)(2 * (i & 15) - 15) | (uint32_t)(uint16_t)(2 * (i >> 4) - 15) << 16;
    for (int i = 0; i < 16; i++) two[i] = (uint16_t)(2 * (i & 3) - 3) | (uint32_t)(uint16_t)(2 * (i >> 2) - 3) << 16;
  }
};
const Tables &tables() { static const Tables t; return t; }

/// Columns [c, c + 8) of w. Columns past the end become 0.
MAME_HOT void unpack(const Packed &w, int c, Tile &tile) {
  const Tables &t = tables();
  const int left = w.cols - c, cols = left < kLanes ? left : kLanes;
  const uint32_t row_bits = (uint32_t)w.cols * w.bits, first = (uint32_t)c * w.bits;
  uint32_t *o = (uint32_t *)tile.w;
  if (w.bits == 4 && !(row_bits & 7) && cols == kLanes) {
    const uint8_t *p = w.q + (first >> 3);
    for (int r = 0; r < w.rows; r++, p += row_bits >> 3, o += 4) { o[0] = t.four[p[0]]; o[1] = t.four[p[1]]; o[2] = t.four[p[2]]; o[3] = t.four[p[3]]; }
    return;
  }
  if (w.bits == 2 && !(row_bits & 7) && cols == kLanes) {
    const uint8_t *p = w.q + (first >> 3);
    for (int r = 0; r < w.rows; r++, p += row_bits >> 3, o += 4) { const uint32_t a = p[0], b = p[1]; o[0] = t.two[a & 15]; o[1] = t.two[a >> 4]; o[2] = t.two[b & 15]; o[3] = t.two[b >> 4]; }
    return;
  }
  const int mask = (1 << w.bits) - 1;
  for (int r = 0; r < w.rows; r++) {
    uint32_t bit = r * row_bits + first;
    int16_t *v = tile.w[r];
    for (int j = 0; j < kLanes; j++, bit += w.bits) v[j] = j < cols ? (int16_t)(2 * (w.q[bit >> 3] >> (bit & 7) & mask) - mask) : 0;
  }
}
}  // namespace

MAME_HOT void multiply(const int16_t *a, const float *a_scale, int n, const Packed &w, Tile &tile,
                       float *out, int stride, bool add, bool relu) {
  int32_t acc[kLanes] __attribute__((aligned(16)));
  for (int c = 0; c < w.cols; c += kLanes) {
    unpack(w, c, tile);
    const int cols = w.cols - c < kLanes ? w.cols - c : kLanes;
    float s[kLanes];
    for (int j = 0; j < cols; j++) s[j] = half_at(w.scale, c + j) * 0.5f;
    for (int i = 0; i < n; i++) {
#if MAME_SIMD
      dot8_simd(a + i * w.rows, tile.w[0], w.rows, acc);
#else
      dot8_c(a + i * w.rows, tile.w[0], w.rows, acc);
#endif
      float *o = out + i * stride + c;
      const float as = a_scale[i];
      if (relu) for (int j = 0; j < cols; j++) { const float v = (float)acc[j] * (as * s[j]); o[j] = v > 0 ? v : 0; }
      else if (add) for (int j = 0; j < cols; j++) o[j] += (float)acc[j] * (as * s[j]);
      else for (int j = 0; j < cols; j++) o[j] = (float)acc[j] * (as * s[j]);
    }
  }
}

const char *kernel_name() {
#if MAME_SIMD && CONFIG_IDF_TARGET_ESP32S3
  return "int16 PIE (ESP32-S3)";
#elif MAME_SIMD
  return "int16 PIE (ESP32-P4)";
#else
  return "int16 C";
#endif
}

MAME_HOT void normalize(const float *x, float *out, int d, const float *g, const float *b) {
  float s = 0;
  for (int j = 0; j < d; j++) s += x[j] * x[j];
  s = 1.0f / sqrtf(s / (float)d + 1.2e-7f);
  if (g) for (int j = 0; j < d; j++) out[j] = x[j] * s * g[j] + b[j];
  else for (int j = 0; j < d; j++) out[j] = x[j] * s;
}
}  // namespace mame
