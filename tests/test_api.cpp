// SPDX-License-Identifier: Apache-2.0
// The public API: results, options, errors, cancelling, repeated use, damaged input.
#include "test_util.h"
#include "../src/mame_tts.h"

struct Out { std::vector<int16_t> pcm; size_t limit = SIZE_MAX; mame_tts_t *stop = nullptr; size_t calls = 0, longest = 0; };
static bool take(void *u, const int16_t *p, size_t n) {
  Out &o = *(Out *)u; o.calls++; o.longest = n > o.longest ? n : o.longest; o.pcm.insert(o.pcm.end(), p, p + n);
  if (o.pcm.size() < o.limit) return true;
  if (o.stop) { mame_tts_stop(o.stop); return true; }
  return false;
}
static double loud(const std::vector<int16_t> &v) { double s = 0; for (int16_t x : v) s += (double)x * x; return v.empty() ? 0 : sqrt(s / v.size()); }
static std::string text_of(int (*f)(mame_tts_t *, const char *, char *, size_t), mame_tts_t *t, const char *s) { char b[4096]; const int n = f(t, s, b, sizeof b); return n < 0 ? mame_tts_error_name((mame_tts_err_t)n) : b; }

static uint32_t rng = 7;
static uint32_t rnd(uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng % n; }

int main(int argc, char **argv) {
  const std::string dir = argc > 1 ? argv[1] : "models"; const int part = argc > 2 ? atoi(argv[2]) : 0;
  const auto v = read_file(dir + "/chibi-tts-looped-cnn.bin"), y = read_file(dir + "/mame-yomi.bin"), e = read_file(dir + "/english.bin");
  const mame_tts_config_t all{{v.data(), v.size()}, {y.data(), y.size()}, {e.data(), e.size()}, false, false, false, 0};
  mame_tts_t *t = nullptr; mame_tts_stats_t st;
  CHECK(mame_tts_create(&all, &t) == MAME_TTS_OK && t); if (!t) return report("api");

  if (part == 0 || part == 1) {
    { const mame_tts_config_t c = MAME_TTS_CONFIG_DEFAULT(); const std::vector<uint8_t> *f[] = {&v, &y, &e}; const mame_tts_blob_t b[] = {c.voice, c.yomi, c.english};
      for (int i = 0; i < 3; i++) CHECK(b[i].size == f[i]->size() && !memcmp(b[i].data, f[i]->data(), b[i].size), "built-in model %d is not the file", i); }
    Out a, b; mame_tts_options_t o = MAME_TTS_OPTIONS_DEFAULT();
    CHECK(mame_tts_speak(t, "こんにちは。Hello world!", nullptr, take, &a) == MAME_TTS_OK);
    mame_tts_get_stats(t, &st);
    CHECK(st.sentences == 2 && st.samples == a.pcm.size() && a.longest <= 128 && st.memory_peak > 0 && st.first_audio_us > 0);
    CHECK(a.pcm.size() > 24000 && a.pcm.size() < 24000 * 6, "%zu", a.pcm.size()); CHECK(loud(a.pcm) > 500, "%f", loud(a.pcm));
    CHECK(mame_tts_speak(t, "こんにちは。Hello world!", &o, take, &b) == MAME_TTS_OK && a.pcm == b.pcm, "same call, same samples");
    // Options
    auto speak = [&](mame_tts_options_t p) { Out x; CHECK(mame_tts_speak(t, "今日は良い天気です。", &p, take, &x) == MAME_TTS_OK); return x.pcm; };
    const auto normal = speak(o);
    { auto p = o; p.speed = 2; const auto x = speak(p); CHECK(x.size() < normal.size() * 0.65 && x.size() > normal.size() * 0.4, "%zu %zu", x.size(), normal.size()); }
    { auto p = o; p.speed = 0.5f; CHECK(speak(p).size() > normal.size() * 1.7); }
    { auto p = o; p.volume = 0; CHECK(loud(speak(p)) == 0); p.volume = 0.5f; const double r = loud(speak(p)) / loud(normal); CHECK(fabs(r - 0.5) < 0.01, "%f", r); }
    for (int k = 1; k < 4; k++) { auto p = o; p.voice = k; const auto x = speak(p); CHECK(x != normal && loud(x) > 300); }
    { auto p = o; p.pitch = 5; CHECK(speak(p) != normal); p.pitch = 0; p.intonation = 0; CHECK(speak(p) != normal); p.intonation = 1; p.seed = 2; const auto x = speak(p); CHECK(x != normal && x.size() == normal.size()); }
    { Out x; auto p = o; p.english_as_kana = true; CHECK(mame_tts_speak(t, "Hello world.", &p, take, &x) == MAME_TTS_OK); Out z; mame_tts_speak(t, "Hello world.", &o, take, &z); CHECK(x.pcm != z.pcm); }
    // Bad arguments
    for (int k = 0; k < 10; k++) {
      auto p = o; const float bad[] = {0.2f, 4.1f, NAN, 25, NAN, -1, 5, -.1f, 1.1f}; float *f[] = {&p.speed, &p.speed, &p.speed, &p.pitch, &p.pitch, &p.intonation, &p.intonation, &p.volume, &p.volume};
      if (k < 9) *f[k] = bad[k]; else p.voice = 4;
      Out x; CHECK(mame_tts_speak(t, "あ", &p, take, &x) == MAME_TTS_ERR_ARG && x.pcm.empty());
    }
    Out x;
    CHECK(mame_tts_speak(t, nullptr, &o, take, &x) == MAME_TTS_ERR_ARG); CHECK(mame_tts_speak(t, "あ", &o, nullptr, &x) == MAME_TTS_ERR_ARG); CHECK(mame_tts_speak(nullptr, "あ", &o, take, &x) == MAME_TTS_ERR_ARG);
    CHECK(mame_tts_speak(t, "", &o, take, &x) == MAME_TTS_ERR_EMPTY); CHECK(mame_tts_speak(t, "。、！ \n", &o, take, &x) == MAME_TTS_ERR_EMPTY);
    CHECK(x.pcm.empty());
    for (const char *bad : {"\xff", "\x80", "\xc0\x80", "\xe3\x81", "\xed\xa0\x80", "\xf5\x80\x80\x80", "\xf0\x80\x80\x80"}) {
      CHECK(mame_tts_speak(t, bad, &o, take, &x) == MAME_TTS_ERR_EMPTY); CHECK(text_of(mame_tts_kana, t, (std::string("あ") + bad).c_str()) == "ア");
    }
    // Stopping
    { Out q; q.limit = 1; CHECK(mame_tts_speak(t, "止まれ。止まれ。", &o, take, &q) == MAME_TTS_CANCELLED && q.calls == 1); }
    { Out q; q.limit = 5000; q.stop = t; CHECK(mame_tts_speak(t, "止まれ。止まれ。", &o, take, &q) == MAME_TTS_CANCELLED && q.pcm.size() < 5200); }
    CHECK(speak(o) == normal, "works again after stopping");
    // From inside a call
    struct In { mame_tts_t *t; int got = 0; } in{t};
    CHECK(mame_tts_speak(t, "あ", &o, [](void *u, const int16_t *, size_t) { In &i = *(In *)u; i.got = mame_tts_speak(i.t, "い", nullptr, take, nullptr); return true; }, &in) == MAME_TTS_OK && in.got == MAME_TTS_ERR_BUSY);
    // Sentences
    struct Seen { std::vector<std::string> text; std::vector<int> english; std::vector<uint8_t> ids, pitch; } seen; auto p = o; p.user = &seen;
    p.on_sentence = [](void *u, const mame_tts_sentence_t *s) { Seen &z = *(Seen *)u; z.text.push_back(s->text); z.english.push_back(s->english); z.ids.assign(s->ids, s->ids + s->count); z.pitch.assign(s->pitch, s->pitch + s->count); };
    Out s1, s2; CHECK(mame_tts_speak(t, " はい！\nI see. 今日は良い天気です。", &p, take, &s1) == MAME_TTS_OK);
    CHECK(seen.text == (std::vector<std::string>{"はい！", "I see.", "今日は良い天気です。"}) && seen.english == (std::vector<int>{0, 1, 0}));
    CHECK(mame_tts_speak_symbols(t, seen.ids.data(), seen.pitch.data(), nullptr, nullptr, seen.ids.size(), &o, take, &s2) == MAME_TTS_OK && s2.pcm == normal, "symbols say the same");
    std::vector<float> len(seen.ids.size(), 2), bend(3 * seen.ids.size(), 3); Out s3, s4;
    CHECK(mame_tts_speak_symbols(t, seen.ids.data(), seen.pitch.data(), len.data(), bend.data(), seen.ids.size(), &o, take, &s3) == MAME_TTS_OK && s3.pcm.size() > normal.size() * 1.7);
    seen.ids[1] = 93; CHECK(mame_tts_speak_symbols(t, seen.ids.data(), seen.pitch.data(), nullptr, nullptr, seen.ids.size(), &o, take, &s4) == MAME_TTS_ERR_ARG);
    len[0] = NAN; seen.ids[1] = 8; CHECK(mame_tts_speak_symbols(t, seen.ids.data(), seen.pitch.data(), len.data(), nullptr, seen.ids.size(), &o, take, &s4) == MAME_TTS_ERR_ARG);
  }
  if (part == 0 || part == 2) {
    // Kana
    CHECK(text_of(mame_tts_kana, t, "橋の端で、箸を拾った。") == "ハシ'ノ/ハシデ_ハ'シヲ/ヒロッタ", "%s", text_of(mame_tts_kana, t, "橋の端で、箸を拾った。").c_str());
    // reading() -> speak_kana() gives the symbols speak() uses
    struct Ids { std::vector<uint8_t> v; }; mame_tts_options_t o = MAME_TTS_OPTIONS_DEFAULT();
    o.on_sentence = [](void *u, const mame_tts_sentence_t *s) { auto &x = ((Ids *)u)->v; for (size_t i = 0; i < s->count; i++) { x.push_back(s->ids[i]); x.push_back(s->pitch[i]); } };
    for (const char *s : {"橋の端で、箸を拾った。", "東京都の気温は３５度です！", "コーヒーを二十日に飲みましたか？", "通り抜けて、王様に英語で言う。", "佐々木さんは学校へ行った。", "音声合成、テスト中", "ヴァイオリンとティッシュ", "ホテルのうえに、おおきな木がある"}) {
      Ids a, b; Out x, z; const std::string r = text_of(mame_tts_reading, t, s);
      o.user = &a; mame_tts_speak(t, s, &o, take, &x); o.user = &b; const auto err = mame_tts_speak_kana(t, r.c_str(), &o, take, &z);
      CHECK(!err && a.v == b.v && x.pcm == z.pcm, "%s -> %s", s, r.c_str());
    }
    o.on_sentence = nullptr; Out x, z;
    CHECK(mame_tts_speak_kana(t, "はしを。", &o, take, &x) == MAME_TTS_OK && mame_tts_speak_kana(t, "ハシヲ", &o, take, &z) == MAME_TTS_OK && x.pcm == z.pcm);
    CHECK(mame_tts_speak_kana(t, "漢字", &o, take, &x) == MAME_TTS_ERR_TEXT); { Out n; CHECK(mame_tts_speak_kana(t, "カナ。漢字", &o, take, &n) == MAME_TTS_ERR_TEXT && n.pcm.empty()); }
    CHECK(mame_tts_speak_kana(t, "。'/", &o, take, &x) == MAME_TTS_ERR_EMPTY);
    // Truncation keeps whole characters
    char b[8]; const int n = mame_tts_kana(t, "こんにちは", b, sizeof b); CHECK(n == 15 && !strcmp(b, "コン"), "%d %s", n, b); CHECK(mame_tts_kana(t, "こんにちは", nullptr, 0) == 15);
    // Words
    const std::string before = text_of(mame_tts_kana, t, "豆電子のWROOMです");
    CHECK(mame_tts_add_word(t, "豆電子", "ピーナツデ'ンシ") == MAME_TTS_OK && mame_tts_add_word(t, "WROOM", "ブルーム") == MAME_TTS_OK);
    const std::string after = text_of(mame_tts_kana, t, "豆電子のWROOMです");
    CHECK(after.find("ピーナツデ'ンシ") == 0 && after.find("ブルーム") != std::string::npos, "%s", after.c_str());
    CHECK(text_of(mame_tts_kana, t, "ＷＲＯＯＭです").find("ブル") != std::string::npos); CHECK(text_of(mame_tts_kana, t, "WROOMSです").find("ブルーム") == std::string::npos, "%s", text_of(mame_tts_kana, t, "WROOMSです").c_str());
    CHECK(mame_tts_add_word(t, "豆電子", "マメ") == MAME_TTS_OK && text_of(mame_tts_kana, t, "豆電子").find("マメ") == 0, "%s", text_of(mame_tts_kana, t, "豆電子").c_str());
    CHECK(mame_tts_add_word(t, "", "ア") == MAME_TTS_ERR_TEXT && mame_tts_add_word(t, "x", "") == MAME_TTS_ERR_TEXT && mame_tts_add_word(t, "x", "漢") == MAME_TTS_ERR_TEXT);
    mame_tts_clear_words(t); CHECK(text_of(mame_tts_kana, t, "豆電子のWROOMです") == before);
    // Without some of the models
    mame_tts_t *u = nullptr; mame_tts_config_t c = all; c.english = {nullptr, 0};
    CHECK(mame_tts_create(&c, &u) == MAME_TTS_OK); { Out q; CHECK(mame_tts_speak(u, "USBを使う。Hello.", nullptr, take, &q) == MAME_TTS_OK && q.pcm.size() > 24000); } mame_tts_destroy(u);
    c = all; c.yomi = {nullptr, 0}; CHECK(mame_tts_create(&c, &u) == MAME_TTS_OK); { Out q; CHECK(mame_tts_speak(u, "Hello.", nullptr, take, &q) == MAME_TTS_OK); CHECK(mame_tts_speak(u, "豆", nullptr, take, &q) == MAME_TTS_ERR_EMPTY); char k[9]; CHECK(mame_tts_kana(u, "豆", k, 9) == MAME_TTS_ERR_ARG); } mame_tts_destroy(u);
    c = all; c.yomi = c.english = {nullptr, 0}; CHECK(mame_tts_create(&c, &u) == MAME_TTS_OK); { Out q; CHECK(mame_tts_speak_kana(u, "カナダケ。", nullptr, take, &q) == MAME_TTS_OK); CHECK(mame_tts_speak(u, "a", nullptr, take, &q) == MAME_TTS_ERR_ARG); } mame_tts_destroy(u);
    c = all; c.voice = {nullptr, 0}; CHECK(mame_tts_create(&c, &u) == MAME_TTS_ERR_ARG && !u);
  }
  if (part == 0 || part == 3) {
    // The same memory after many calls
    size_t first = 0;
    for (int i = 0; i < 120; i++) {
      Out q; if (i % 7 == 3) q.limit = 3000;
      const mame_tts_err_t err = mame_tts_speak(t, i % 3 ? "百回くり返す。" : "Again.", nullptr, take, &q);
      CHECK(err == (i % 7 == 3 ? MAME_TTS_CANCELLED : MAME_TTS_OK)); mame_tts_get_stats(t, &st);
      if (i == 20) first = st.memory_now; if (i > 20) CHECK(st.memory_now == first, "%zu %zu", st.memory_now, first);
    }
  }
  if (part == 0 || part == 3) {
    // Little memory: the same samples, or a clean error at every size
    Out full, low; mame_tts_t *u; mame_tts_config_t c = all; const char *s = "豆のように小さな、USBの音声合成です。It works well. はい。";
    mame_tts_speak(t, s, nullptr, take, &full); mame_tts_get_stats(t, &st); const size_t peak = st.memory_peak;
    c.low_memory = true; CHECK(!mame_tts_create(&c, &u)); CHECK(mame_tts_speak(u, s, nullptr, take, &low) == MAME_TTS_OK && low.pcm == full.pcm);
    mame_tts_get_stats(u, &st); printf("memory: %zu bytes at most, %zu with low_memory\n", peak, st.memory_peak); CHECK(st.memory_peak < peak); const size_t need = st.memory_peak; mame_tts_destroy(u);
    int failed = 0;
    for (size_t limit = 1000; limit < need + 9000; limit += 5000) {
      c.memory_limit = limit; const mame_tts_err_t err = mame_tts_create(&c, &u);
      if (err) { CHECK(err == MAME_TTS_ERR_MEMORY && !u, "%zu %d", limit, err); failed++; continue; }
      Out q; const mame_tts_err_t r = mame_tts_speak(u, s, nullptr, take, &q);
      CHECK(r == (limit >= need ? MAME_TTS_OK : MAME_TTS_ERR_MEMORY), "%zu of %zu: %d", limit, need, r); failed += r != 0;
      CHECK(r || q.pcm == full.pcm); char b[64]; mame_tts_reading(u, s, b, sizeof b);
      mame_tts_destroy(u);
    }
    CHECK(failed > 10);
  }
  if (part == 0 || part >= 4) {
    // Damaged models: any result but a crash. The sanitizers look for bad reads.
    rng = 100 + part * 7919;
    int refused = 0;
    for (int i = 0; i < 60; i++) {
      std::vector<uint8_t> m[3] = {v, y, e}; auto &x = m[i % 3];
      const int how = rnd(3);
      if (how == 0) x.resize(rnd((uint32_t)x.size())); else for (uint32_t k = how == 1 ? 1 : 200; k; k--) x[rnd(i % 2 ? 6000 : (uint32_t)x.size())] = (uint8_t)rnd(256);
      x.shrink_to_fit();
      const mame_tts_config_t c{{m[0].data(), m[0].size()}, {m[1].data(), m[1].size()}, {m[2].data(), m[2].size()}, false, false, false, 0};
      mame_tts_t *u; if (!m[0].size() || mame_tts_create(&c, &u)) { refused++; continue; }
      Out q; q.limit = 6000; mame_tts_speak(u, "豆が1粒と、USB cableが3本。 Is it good?", nullptr, take, &q); mame_tts_destroy(u);
    }
    CHECK(refused > 5, "%d", refused);
    // Random text
    for (int i = 0; i < 150; i++) {
      std::string s; const uint32_t n = rnd(40);
      for (uint32_t k = 0; k < n; k++) {
        uint32_t c; switch (rnd(6)) { case 0: c = 0x20 + rnd(95); break; case 1: c = 0x3041 + rnd(190); break; case 2: c = 0x4e00 + rnd(20000); break; case 3: c = '0' + rnd(10); break; case 4: c = rnd(0x110000); break; default: c = "。、?!./:-=+%&'\n"[rnd(15)]; }
        if (c >= 0xd800 && c < 0xe000) c = '?'; if (!c) c = 1;
        if (c < 0x80) s += (char)c; else if (c < 0x800) { s += (char)(0xc0 | c >> 6); s += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { s += (char)(0xe0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
        else { s += (char)(0xf0 | c >> 18); s += (char)(0x80 | (c >> 12 & 63)); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
      }
      if (i % 5 == 0 && !s.empty()) s[rnd((uint32_t)s.size())] = (char)rnd(256);
      char b[256]; mame_tts_reading(t, s.c_str(), b, sizeof b); mame_tts_kana(t, s.c_str(), b, sizeof b);
      Out q; q.limit = 200; mame_tts_speak(t, s.c_str(), nullptr, take, &q); mame_tts_speak_kana(t, s.c_str(), nullptr, take, &q); mame_tts_get_stats(t, &st);
    }
  }
  mame_tts_destroy(t);
  return report("api");
}
