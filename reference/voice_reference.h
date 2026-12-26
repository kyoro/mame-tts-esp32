// SPDX-License-Identifier: Apache-2.0
// A plain port of upstream's acoustic model and vocoder: float32 weights, doubles
// where JavaScript uses them, a whole sentence at once. Slow and memory hungry on
// purpose. It exists to be compared with; the firmware does not contain it.
#pragma once
#include <stdint.h>
#include <map>
#include <string>
#include <vector>

struct ReferenceInput {
  std::vector<int> ids, pitch;
  std::vector<float> length, bend;  // empty, or 1 and 3 values per symbol
  int voice = 0;
  double speed = 1, shift = 0, range = 1;
  const float *noise = nullptr, *phase = nullptr;
};
struct ReferenceOutput { std::vector<int> durations; std::vector<float> params, pcm; };

class VoiceReference {
 public:
  VoiceReference(const uint8_t *data, size_t size);
  ReferenceOutput run(const ReferenceInput &in) const;

 private:
  using Matrix = std::vector<float>;
  Matrix stack(const std::string &name, Matrix h, int loops) const;
  std::map<std::string, Matrix> w_;
};
