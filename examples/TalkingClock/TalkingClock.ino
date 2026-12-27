// SPDX-License-Identifier: Apache-2.0
// Tells the time every minute. Dates and times are read as Japanese reads them:
// 四時、七分、二十日 ... The clock starts at the time of compilation.
#include <sys/time.h>
#include <time.h>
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

void setClockToCompileTime() {
  struct tm t = {};
  strptime(__DATE__ " " __TIME__, "%b %d %Y %H:%M:%S", &t);
  const timeval now = {mktime(&t), 0};
  settimeofday(&now, nullptr);
}

void setup() {
  Serial.begin(115200);
  if (!mameBeginAudio(i2s, board)) Serial.println("no audio");
  if (!tts.begin() || !tts.attach(i2s, 2)) { Serial.println(tts.errorName()); while (true) delay(1000); }
  setClockToCompileTime();  // with Wi-Fi, use configTzTime() instead
  tts.setVoice(MAME_TTS_MIO);
}

int spoken = -1;

void loop() {
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  if (t.tm_min != spoken) {
    spoken = t.tm_min;
    static const char *const days[] = {"日", "月", "火", "水", "木", "金", "土"};
    char text[160];
    snprintf(text, sizeof text, "%d月%d日、%s曜日。%s%d時%d分です。", t.tm_mon + 1, t.tm_mday, days[t.tm_wday], t.tm_hour < 12 ? "午前" : "午後", t.tm_hour % 12, t.tm_min);
    Serial.println(text);
    tts.say(text);
  }
  delay(200);
}
