// SPDX-License-Identifier: Apache-2.0
// A speaker on the network: open its address in a browser, or
//   curl --data-urlencode "text=こんにちは。" http://<address>/say
// Anyone on the network can use it, so keep it to a network you trust. ESP32-S3.
#include <WebServer.h>
#include <WiFi.h>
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

const char *ssid = "your network";
const char *password = "your password";

WebServer server(80);

const char page[] = R"(<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width"><title>mame-tts</title>
<form method=post action=/say><textarea name=text rows=4 style="width:100%">こんにちは。</textarea>
<select name=voice><option value=0>yamato<option value=1>mio<option value=2>heart<option value=3>michael</select> <button>Speak</button></form>)";

void setup() {
  Serial.begin(115200);
  if (!mameBeginAudio(i2s, board)) Serial.println("no audio");
  if (!tts.begin() || !tts.attach(i2s, 2)) { Serial.println(tts.errorName()); while (true) delay(1000); }
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(200);
  server.on("/", [] { server.send(200, "text/html", page); });
  server.on("/say", HTTP_POST, [] {
    if (server.hasArg("voice")) tts.setVoice(constrain(server.arg("voice").toInt(), 0, 3));
    if (server.arg("text").length() > 4000 || !tts.say(server.arg("text"))) { server.send(503, "text/plain", "not now\n"); return; }
    server.sendHeader("Location", "/");
    server.send(303, "text/plain", "ok\n");
  });
  server.begin();
  Serial.println(WiFi.localIP());
  tts.say("準備ができました。");
}

void loop() {
  server.handleClient();
  delay(2);
}
