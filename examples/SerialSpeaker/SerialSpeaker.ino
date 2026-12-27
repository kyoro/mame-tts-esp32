// SPDX-License-Identifier: Apache-2.0
// Speaks every line from the serial monitor (115200, with a line ending). "stop" stops.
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
  Serial.setRxBufferSize(2048);
  Serial.begin(115200);
  if (!mameBeginAudio(i2s, board)) Serial.println("no audio");
  if (!tts.begin() || !tts.attach(i2s, 2)) { Serial.println(tts.errorName()); while (true) delay(1000); }
  Serial.setTimeout(50);
  Serial.println("Type a text and press Enter.");
}

String line;
bool speaking = false;

void loop() {
  if (speaking && !tts.busy()) Serial.printf("done, first sample after %.0f ms\n", tts.stats().first_audio_us / 1e3);
  speaking = tts.busy();
  while (Serial.available()) {
    const char c = Serial.read();
    if (c != '\n' && c != '\r') { line += c; continue; }
    line.trim();
    if (line == "stop") tts.stop();
    else if (line.length() && !tts.say(line)) Serial.println(tts.errorName());
    line = "";
  }
  delay(5);
}
