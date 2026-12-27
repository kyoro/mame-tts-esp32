// SPDX-License-Identifier: Apache-2.0
// Readings: how a text is read, how to write accents by hand, and your own words.
#include <MameTTS.h>
#include <MameTTS_Boards.h>

#if CONFIG_IDF_TARGET_ESP32P4
const MameBoard board = MAME_BOARD_P4_NANO;
#elif CONFIG_IDF_TARGET_ESP32S3
const MameBoard board = MAME_BOARD_FREENOVE_S3;  // an I2S amplifier: {BCLK, LRCLK, DIN}
#elif CONFIG_IDF_TARGET_ESP32
const MameBoard board = {26, 25, 22};  // an I2S amplifier: BCLK, LRCLK, DIN. Not GPIO 6 to 11, they are the flash
#else
const MameBoard board = {4, 5, 6};  // an I2S amplifier: BCLK, LRCLK, DIN
#endif

I2SClass i2s;
MameTTS tts;

void setup() {
  Serial.begin(115200);
  if (!mameBeginAudio(i2s, board)) Serial.println("no audio");
  if (!tts.begin() || !tts.attach(i2s, 2)) { Serial.println(tts.errorName()); while (true) delay(1000); }

  // 1. What the engine makes of a text. ' is where the pitch falls, / separates phrases.
  const char *text = "橋の端で、箸を拾った。";
  const String kana = tts.reading(text);
  Serial.printf("%s -> %s\n", text, kana.c_str());
  tts.say(text);

  // 2. The same notation can be spoken, so readings can be edited.
  tts.sayKana("ア'メガ/フ'ル。");      // rain falls
  tts.sayKana("アメガ/スキ'。");       // likes candy
  tts.wait();                          // the engine does one thing at a time

  // 3. Words the engine does not know, or reads differently than you like.
  tts.addWord("豆音声", "マメオ'ンセー");
  tts.addWord("ESP32", "イーエスピーサンジューニ'");
  Serial.println(tts.reading("豆音声は、ESP32で動きます。"));
  tts.say("豆音声は、ESP32で動きます。");
}

void loop() { delay(1000); }
