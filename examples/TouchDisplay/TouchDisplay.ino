// SPDX-License-Identifier: Apache-2.0
// Freenove ESP32-S3 Display 2.8 inch with capacitive touch (FNK0104B): touch a
// phrase to hear it. A face moves its mouth with the sound and shows the sentence.
// Needs the LovyanGFX library.
#include <LovyanGFX.hpp>
#include <MameTTS.h>
#include <MameTTS_Boards.h>

class Display : public lgfx::LGFX_Device {
  lgfx::Bus_SPI bus;
  lgfx::Panel_ILI9341 panel;
  lgfx::Light_PWM light;

 public:
  Display() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST; b.freq_write = 40000000; b.pin_sclk = 12; b.pin_mosi = 11; b.pin_miso = 13; b.pin_dc = 46;
    bus.config(b); panel.setBus(&bus);
    auto p = panel.config();
    p.pin_cs = 10; p.pin_rst = -1; p.panel_width = 240; p.panel_height = 320; p.invert = true; p.rgb_order = false;
    p.offset_rotation = 2;  // the way up of the maker's samples, which is also that of the touch panel
    panel.config(p);
    auto l = light.config();
    l.pin_bl = 45; l.freq = 12000; l.pwm_channel = 7;
    light.config(l); panel.setLight(&light);
    setPanel(&panel);
  }
};

Display display;
I2SClass i2s;
MameTTS tts;

/// Passes the sound on and remembers how loud it is.
struct Meter {
  volatile int level = 0;
  size_t write(const uint8_t *b, size_t n) {
    const int16_t *s = (const int16_t *)b;
    int peak = 0;
    for (size_t i = 0; i < n / 2; i += 2) peak = max(peak, abs(s[i]));
    level = max(peak, level * 7 / 8);
    return i2s.write(b, n);
  }
} meter;

struct Button { const char *label, *text; int voice; };
const Button buttons[] = {
    {"あいさつ", "こんにちは。私は、小さなマイコンの中にいます。", MAME_TTS_MIO},
    {"天気", "今日の最高気温は28度、降水確率は10パーセントです。", MAME_TTS_YAMATO},
    {"English", "Hello! Nice to meet you. Touch another button.", MAME_TTS_HEART},
    {"早口言葉", "生麦、生米、生卵。隣の客は、よく柿食う客だ。", MAME_TTS_YAMATO},
};
constexpr int kButtons = 4, kTop = 204, kHigh = 54;
bool pressed[kButtons];

char sentence[256];
volatile bool changed = false;
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

/// Called from the task that makes the sound: only take a copy here.
void onSentence(void *, const mame_tts_sentence_t *s) {
  portENTER_CRITICAL(&lock);
  strlcpy(sentence, s->text, sizeof sentence);
  portEXIT_CRITICAL(&lock);
  changed = true;
}

void drawButton(int i) {
  const int x = 4 + i % 2 * 118, y = kTop + i / 2 * (kHigh + 4);
  display.fillRoundRect(x, y, 114, kHigh, 8, pressed[i] ? TFT_ORANGE : TFT_NAVY);
  display.setTextColor(TFT_WHITE); display.setTextDatum(middle_center);
  display.drawString(buttons[i].label, x + 57, y + kHigh / 2);
}

void drawMouth(int open) {
  static int last = -1;
  if (open == last) return;
  last = open;
  display.fillRect(70, 76, 100, 48, TFT_GREENYELLOW);
  display.fillEllipse(120, 100, 34, 2 + open, TFT_MAROON);
}

void drawSentence() {
  char copy[sizeof sentence];
  portENTER_CRITICAL(&lock);
  strlcpy(copy, sentence, sizeof copy);
  portEXIT_CRITICAL(&lock);
  display.fillRect(0, 142, 240, 58, TFT_BLACK);
  display.setClipRect(0, 142, 240, 58);
  display.setTextColor(TFT_WHITE); display.setTextDatum(top_left); display.setCursor(4, 144);
  display.print(copy);
  display.clearClipRect();
}

/// The FT6336U is on the bus of the codec. True while something touches the screen.
bool touched(int &x, int &y) {
  Wire.beginTransmission(0x38); Wire.write(0x02);
  if (Wire.endTransmission(false) || Wire.requestFrom(0x38, 5) != 5) return false;
  uint8_t d[5];
  for (uint8_t &v : d) v = Wire.read();
  x = (d[1] & 15) << 8 | d[2]; y = (d[3] & 15) << 8 | d[4];
  return (d[0] & 15) > 0;
}

void setup() {
  Serial.begin(115200);
  display.init(); display.setBrightness(160); display.fillScreen(TFT_BLACK);
  display.setFont(&fonts::lgfxJapanGothicP_20);
  display.fillEllipse(120, 70, 104, 66, TFT_GREENYELLOW);  // a green pea
  display.fillCircle(80, 52, 9, TFT_BLACK); display.fillCircle(160, 52, 9, TFT_BLACK);
  drawMouth(0);
  for (int i = 0; i < kButtons; i++) drawButton(i);

  pinMode(18, OUTPUT); digitalWrite(18, LOW); delay(10); digitalWrite(18, HIGH);  // touch reset
  if (!mameBeginAudio(i2s, MAME_BOARD_FREENOVE_S3)) Serial.println("no audio");
  if (!tts.begin() || !tts.attach(meter, 2)) { Serial.println(tts.errorName()); while (true) delay(1000); }
  tts.options.on_sentence = onSentence;
  tts.setVoice(MAME_TTS_MIO);
  tts.say("ボタンに、触ってください。");
}

void loop() {
  int x, y;
  const bool down = touched(x, y);
  for (int i = 0; i < kButtons; i++) {
    const bool now = down && x / 120 == i % 2 && y >= kTop && (y - kTop) / (kHigh + 4) == i / 2;
    if (now == pressed[i]) continue;
    pressed[i] = now;
    drawButton(i);
    if (now) { Serial.println(buttons[i].text); tts.stop(); tts.setVoice(buttons[i].voice); tts.say(buttons[i].text); }
  }
  if (changed) { changed = false; drawSentence(); }
  if (!tts.busy()) meter.level = 0;
  drawMouth(min(20, meter.level / 700));
  delay(15);
}
