// SPDX-License-Identifier: Apache-2.0
// The C++ interface, for Arduino and ESP-IDF.
//
//   MameTTS tts;
//   tts.begin();
//   tts.attach(I2S, 2);          // anything with write(const uint8_t *, size_t); 2 channels
//   tts.say("こんにちは。");       // returns at once
#pragma once
#include <stdint.h>
#include "mame_tts.h"
#include "mame_tts_player.h"
#if defined(ARDUINO)
#include <Arduino.h>
#endif

class MameTTS {
 public:
  MameTTS() = default;
  ~MameTTS() { end(); }
  MameTTS(const MameTTS &) = delete;
  MameTTS &operator=(const MameTTS &) = delete;

  /// Loads the built-in models. False on an error, see error().
  bool begin() { const mame_tts_config_t c = MAME_TTS_CONFIG_DEFAULT(); return begin(c); }
  /// For other settings, or with fewer models.
  bool begin(const mame_tts_config_t &c) { end(); return check(mame_tts_create(&c, &tts_)); }
  void end() {
#if defined(ESP_PLATFORM)
    mame_tts_player_destroy(player_); player_ = nullptr;
#endif
    mame_tts_destroy(tts_); tts_ = nullptr;
  }

  // For the texts that follow
  mame_tts_options_t options = MAME_TTS_OPTIONS_DEFAULT();
  void setVoice(int voice) { options.voice = voice; }        // MAME_TTS_YAMATO, MIO, HEART, MICHAEL
  void setSpeed(float speed) { options.speed = speed; }      // 0.25 to 4
  void setPitch(float semitones) { options.pitch = semitones; }
  void setIntonation(float amount) { options.intonation = amount; }
  void setVolume(float volume) { options.volume = volume; }  // 0 to 1

  /// Speaks and returns when it is done. write(const int16_t *pcm, size_t samples)
  /// gets mono samples at 24 kHz and returns false to stop.
  template <class F> bool speak(const char *text, F &&write) { return check(mame_tts_speak(tts_, text, &options, call<F>, (void *)&write)); }
  template <class F> bool speakKana(const char *kana, F &&write) { return check(mame_tts_speak_kana(tts_, kana, &options, call<F>, (void *)&write)); }

#if defined(ESP_PLATFORM)
  /// Speaks in the background from now on. out.write(const uint8_t *, size_t) must
  /// block while it is full, like I2SClass and Serial do. channels: 1, or 2 to send every sample twice.
  /// On a chip that is slower than real time, prebuffer_ms is how much to collect first, see docs/arduino.md.
  template <class Out> bool attach(Out &out, int channels = 1, int core = 1, int buffer_ms = 0, int prebuffer_ms = 0) {
    static_assert(sizeof(Out *) == sizeof(void *), "");
    out_ = &out; channels_ = channels;
    mame_tts_player_config_t c = {};
    c.tts = tts_; c.user = this; c.write = send<Out>; c.core = core; c.buffer_ms = buffer_ms; c.prebuffer_ms = prebuffer_ms;
    mame_tts_player_destroy(player_); player_ = nullptr;
    return check(mame_tts_player_create(&c, &player_));
  }
  bool say(const char *text) { return check(mame_tts_player_say(player_, text, &options)); }
  bool sayKana(const char *kana) { return check(mame_tts_player_say_kana(player_, kana, &options)); }
  bool busy() const { return mame_tts_player_busy(player_); }
  bool wait(int timeout_ms = -1) { return mame_tts_player_wait(player_, timeout_ms); }
  void stop() { if (player_) mame_tts_player_stop(player_); else mame_tts_stop(tts_); }
  mame_tts_player_t *player() { return player_; }
#endif

  /// Text to kana with accents, which speakKana() and sayKana() can read. Not while it speaks.
  bool reading(const char *text, char *out, size_t size) { const int n = mame_tts_reading(tts_, text, out, size); return check(n < 0 ? (mame_tts_err_t)n : MAME_TTS_OK); }
  /// The reading of a word, for example addWord("豆音声", "マメオ'ンセー").
  bool addWord(const char *word, const char *kana) { return check(mame_tts_add_word(tts_, word, kana)); }
  void clearWords() { mame_tts_clear_words(tts_); }

#if defined(ARDUINO)
  bool say(const String &text) { return say(text.c_str()); }
  String reading(const String &text) {
    const int n = mame_tts_reading(tts_, text.c_str(), nullptr, 0);
    if (n <= 0) { check(n < 0 ? (mame_tts_err_t)n : MAME_TTS_OK); return String(); }
    char *b = (char *)malloc(n + 1);
    if (!b) return String();
    mame_tts_reading(tts_, text.c_str(), b, n + 1);
    String s(b); free(b);
    return s;
  }
#endif

  mame_tts_err_t error() const { return error_; }
  const char *errorName() const { return mame_tts_error_name(error_); }
  mame_tts_stats_t stats() const { mame_tts_stats_t s; mame_tts_get_stats(tts_, &s); return s; }
  mame_tts_t *handle() { return tts_; }

 private:
  bool check(mame_tts_err_t e) { error_ = e; return e == MAME_TTS_OK; }
  template <class F> static bool call(void *f, const int16_t *pcm, size_t n) { return (*(typename Bare<F>::type *)f)(pcm, n); }
  template <class T> struct Bare { using type = T; };
  template <class T> struct Bare<T &> { using type = T; };
#if defined(ESP_PLATFORM)
  template <class Out> static bool send(void *self, const int16_t *pcm, size_t n) {
    MameTTS &t = *(MameTTS *)self; Out &out = *(Out *)t.out_;
    if (t.channels_ != 2) { out.write((const uint8_t *)pcm, n * 2); return true; }
    int16_t two[2 * 120];
    while (n) {
      const size_t m = n < 120 ? n : 120;
      for (size_t i = 0; i < m; i++) two[2 * i] = two[2 * i + 1] = pcm[i];
      out.write((const uint8_t *)two, m * 4);
      pcm += m; n -= m;
    }
    return true;
  }
  void *out_ = nullptr;
  int channels_ = 1;
  mame_tts_player_t *player_ = nullptr;
#endif
  mame_tts_t *tts_ = nullptr;
  mame_tts_err_t error_ = MAME_TTS_OK;
};
