// SPDX-License-Identifier: Apache-2.0
// The four voices, and what speed, pitch, intonation and volume do.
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
}

void show(const char *what, const char *text) {
  Serial.println(what);
  tts.say(text);  // takes the settings of this moment along, so wait() is only for the display
  tts.wait();
}

void loop() {
  for (int voice = 0; voice < 4; voice++) {  // yamato, mio, heart, michael
    tts.setVoice(voice);
    show(mame_tts_voice_name(voice), voice < 2 ? "今日は、とても良い天気です。" : "It is a very nice day today.");
  }
  tts.setVoice(MAME_TTS_MIO);
  tts.setSpeed(1.5f);      show("speed 1.5", "はやくち、です。");
  tts.setSpeed(0.7f);      show("speed 0.7", "ゆっくり、です。");
  tts.setSpeed(1);
  tts.setPitch(4);         show("pitch +4", "高い声です。");
  tts.setPitch(-4);        show("pitch -4", "低い声です。");
  tts.setPitch(0);
  tts.setIntonation(0);    show("intonation 0", "ワレワレハ、ウチュウジンダ。");
  tts.setIntonation(1.6f); show("intonation 1.6", "それは、すごいですね！");
  tts.setIntonation(1);
  tts.setVolume(0.3f);     show("volume 0.3", "ちいさな声です。");
  tts.setVolume(1);
  delay(3000);
}
