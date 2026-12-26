// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

inline int failures = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); printf("" __VA_ARGS__); printf("\n"); } } while (0)
inline int report(const char *name) { printf("%s: %d checks, %d failures\n", name, checks, failures); return failures ? 1 : 0; }

inline std::vector<uint8_t> read_file(const std::string &path) {
  std::vector<uint8_t> d;
  FILE *f = fopen(path.c_str(), "rb");
  if (!f) { printf("cannot open %s\n", path.c_str()); exit(2); }
  uint8_t b[65536]; size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n);
  fclose(f);
  return d;
}

/// The noise of upstream's test/fixtures/noise.js.
inline std::vector<float> fixed_noise(size_t n, uint32_t s) {
  auto u = [&] { s = s * 1664525u + 1013904223u; return ((double)s + 1) / 4294967297.0; };
  std::vector<float> o(n);
  for (float &x : o) { const double r = sqrt(-2 * log(u())); x = (float)(r * cos(2 * 3.14159265358979323846 * u())); }
  return o;
}

/// A file from tools/export_reference.mjs voice.
struct Reference {
  int N, T, samples, voice, lead; float speed, shift, range;
  std::vector<int32_t> ids, pitch, frames; std::vector<float> length, bend, params, pcm;
  explicit Reference(const std::string &path) {
    const auto d = read_file(path); const uint8_t *p = d.data();
    auto ints = [&](std::vector<int32_t> &v, size_t n) { v.resize(n); memcpy(v.data(), p, n * 4); p += n * 4; };
    auto floats = [&](std::vector<float> &v, size_t n) { v.resize(n); memcpy(v.data(), p, n * 4); p += n * 4; };
    std::vector<int32_t> h; ints(h, 8);
    N = h[1]; T = h[2]; samples = h[3]; voice = h[4]; lead = h[5];
    std::vector<float> o; floats(o, 3); speed = o[0]; shift = o[1]; range = o[2];
    ints(ids, N); ints(pitch, N);
    if (h[6]) floats(length, N);
    if (h[7]) floats(bend, 3 * N);
    ints(frames, N); floats(params, (size_t)T * 135); floats(pcm, samples);
  }
};
