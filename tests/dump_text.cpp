// SPDX-License-Identifier: Apache-2.0
// Prints what the C++ reader makes of each line, like tools/export_reference.mjs text.
#include "test_util.h"
#include "../src/internal/reader.h"

static void quote(const char *s, size_t n) {
  putchar('"');
  for (size_t i = 0; i < n; i++) { const unsigned char c = s[i]; if (c == '"' || c == '\\') { putchar('\\'); putchar(c); } else if (c == '\t') printf("\\t"); else if (c == '\n') printf("\\n"); else if (c < 32) printf("\\u%04x", c); else putchar(c); }
  putchar('"');
}
int main(int argc, char **argv) {
  const auto ja = read_file(std::string(argv[1]) + "/mame-yomi.bin"), en = read_file(std::string(argv[1]) + "/english.bin");
  auto lines = read_file(argv[2]);
  mame::Heap heap; mame::Scratch s(heap); mame::Reader r(heap, s);
  if (argc < 3 || !r.load_japanese(ja.data(), ja.size()) || !r.load_english(en.data(), en.size())) { fprintf(stderr, "load failed\n"); return 1; }
  mame::Sequence q(heap);
  for (size_t i = 0; i < lines.size();) {
    size_t e = i; while (e < lines.size() && lines[e] != '\n') e++;
    for (size_t k = i; k < e; k++) if (lines[k] == 0x1e) lines[k] = '\n';  // a line may stand for several
    const char *p = (const char *)&lines[i]; const size_t n = e - i; i = e + 1;
    if (!n) continue;
    mame::Str k(heap); mame::Vec<char> u(heap);
    r.kana(p, n, k); mame::to_utf8(k.data(), k.size(), u);
    printf("{\"text\":"); quote(p, n); printf(",\"kana\":"); quote(u.data(), u.size()); printf(",\"sentences\":[");
    r.start(p, n);
    for (bool first = true; r.next(q); first = false) {
      u.clear(); mame::to_utf8(r.piece().s, r.piece().n, u);
      printf("%s{\"text\":", first ? "" : ","); quote(u.data(), u.size());
      printf(",\"en\":%d,\"ids\":[", r.english()); for (size_t j = 0; j < q.ids.size(); j++) printf("%s%d", j ? "," : "", q.ids[j]);
      printf("],\"pitch\":["); for (size_t j = 0; j < q.pitch.size(); j++) printf("%s%d", j ? "," : "", q.pitch[j]);
      printf("]}");
    }
    printf("]}\n");
    if (heap.failed) { fprintf(stderr, "out of memory\n"); return 1; }
  }
  fprintf(stderr, "peak %zu bytes\n", heap.peak);
}
