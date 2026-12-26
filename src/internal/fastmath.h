// SPDX-License-Identifier: Apache-2.0
// Single precision exp, sin and cos with a relative error of a few 1e-7.
// Phases are counted in turns as uint32, so they wrap without losing precision.
#pragma once
#include <stdint.h>

namespace mame {

inline float fast_exp(float x) {  // |x| < 80
  const float k = x * 1.44269504f;
  const int n = (int)(k + (k < 0 ? -0.5f : 0.5f));
  const float r = (x - (float)n * 0.693359375f) + (float)n * 2.12194440e-4f;
  const float p = 1.0f + r * (1.0f + r * (0.5f + r * (0.166666667f + r * (0.0416666667f + r * (0.00833333333f + r * 0.00138888889f)))));
  union { int32_t i; float f; } v;
  v.i = (n + 127) << 23;
  return p * v.f;
}

inline float sin_poly(float x) { const float z = x * x; return x + x * z * (-0.166666546f + z * (0.00833216087f - z * 0.000195152959f)); }
inline float cos_poly(float x) { const float z = x * x; return 1.0f - 0.5f * z + z * z * (0.0416666456f + z * (-0.00138873163f + z * 0.0000244331571f)); }

constexpr float kTurn = 1.46291797e-9f;  // 2 pi / 2^32

inline float sin_turns(uint32_t p) {
  const uint32_t q = (p + 0x20000000u) >> 30;
  const float x = (float)(int32_t)(p - (q << 30)) * kTurn;
  const float v = q & 1 ? cos_poly(x) : sin_poly(x);
  return q & 2 ? -v : v;
}
inline float cos_turns(uint32_t p) { return sin_turns(p + 0x40000000u); }

inline void sincos_fast(float t, float &s, float &c) {  // |t| < 1e4
  const float k = t * 0.636619772f;
  const int q = (int)(k + (k < 0 ? -0.5f : 0.5f));
  const float x = ((t - (float)q * 1.5703125f) - (float)q * 4.837512969970703e-4f) - (float)q * 7.549789948768648e-8f;
  const float a = sin_poly(x), b = cos_poly(x);
  switch (q & 3) {
    case 0: s = a; c = b; break;
    case 1: s = b; c = -a; break;
    case 2: s = -a; c = -b; break;
    default: s = -b; c = a;
  }
}
}  // namespace mame
