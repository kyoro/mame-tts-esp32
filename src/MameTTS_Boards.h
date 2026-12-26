// SPDX-License-Identifier: Apache-2.0
// Arduino only: starts I2S, and the codec if the board has one, for 24 kHz playback.
//
//   I2SClass i2s;
//   mameBeginAudio(i2s, MAME_BOARD_FREENOVE_S3);     // or MAME_BOARD_P4_NANO
//   mameBeginAudio(i2s, MameBoard{4, 5, 6});         // MAX98357A: BCLK, LRCLK, DIN
#pragma once
#if !defined(ARDUINO)
#error "This header needs Arduino. For ESP-IDF see examples/esp_idf/common/board_audio."
#endif
#include <Arduino.h>
#include <ESP_I2S.h>
#include <Wire.h>
#include "mame_tts.h"

struct MameBoard {
  int bclk, lrclk, dout;
  int sda = -1, scl = -1;  // of an ES8311 codec, -1 if there is none
  int amp = -1;            // enables the amplifier
  int amp_on = HIGH;
};

/// Waveshare ESP32-P4-NANO
static const MameBoard MAME_BOARD_P4_NANO = {12, 10, 9, 7, 8, 53, HIGH};
/// Freenove ESP32-S3 Display 2.8 inch with capacitive touch (FNK0104B)
static const MameBoard MAME_BOARD_FREENOVE_S3 = {5, 7, 8, 16, 15, 1, LOW};

inline bool mameCodecSet(TwoWire &wire, uint8_t reg, uint8_t value) {
  wire.beginTransmission(0x18);
  wire.write(reg);
  wire.write(value);
  return wire.endTransmission() == 0;
}

/// 0 to 100, half a dB per step. For boards with an ES8311.
inline bool mameCodecVolume(int volume, TwoWire &wire = Wire) { return mameCodecSet(wire, 0x32, volume <= 0 ? 0 : 91 + min(volume, 100)); }

/// ES8311 as an I2S slave, clocked from BCLK, so MCLK is not needed. The register
/// values follow Espressif's es8311 driver (Apache-2.0, github.com/espressif/esp-bsp).
inline bool mameBeginCodec(int volume, TwoWire &wire = Wire) {
  if (!mameCodecSet(wire, 0x00, 0x1f)) return false;  // no codec
  delay(20);
  static const uint8_t setup[][2] = {
      {0x00, 0x00}, {0x00, 0x80},                                      // leave reset, slave, power on
      {0x01, 0xbf}, {0x02, 0x18},                                      // all clocks on, BCLK x 8 = 256 per sample
      {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xff},
      {0x09, 0x0c}, {0x0a, 0x0c},                                      // I2S, 16 bit
      {0x0d, 0x01}, {0x0e, 0x02}, {0x12, 0x00}, {0x13, 0x10},          // analog power, DAC to the output driver
      {0x31, 0x00}, {0x37, 0x08},                                      // not muted (a reset keeps the old setting), no equalizer
  };
  for (const auto &r : setup) if (!mameCodecSet(wire, r[0], r[1])) return false;
  return mameCodecVolume(volume, wire);
}

/// 24 kHz, 16 bit, stereo frames: use tts.attach(i2s, 2). volume is for the codec.
inline bool mameBeginAudio(I2SClass &i2s, const MameBoard &b, int volume = 70) {
  i2s.setPins(b.bclk, b.lrclk, b.dout);
  if (!i2s.begin(I2S_MODE_STD, MAME_TTS_SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return false;
  if (b.sda >= 0) {
    Wire.begin(b.sda, b.scl);
    if (!mameBeginCodec(volume)) return false;  // the I2S clock must run already
  }
  if (b.amp >= 0) { pinMode(b.amp, OUTPUT); digitalWrite(b.amp, b.amp_on); }
  return true;
}
