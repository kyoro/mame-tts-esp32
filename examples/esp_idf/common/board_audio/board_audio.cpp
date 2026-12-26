// SPDX-License-Identifier: Apache-2.0
#include "board_audio.h"
#include <algorithm>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace {
struct Pins { int bclk, ws, dout, sda, scl, amp, amp_on; };
#if CONFIG_BOARD_P4_NANO
constexpr Pins kPins = {12, 10, 9, 7, 8, 53, 1};
#elif CONFIG_BOARD_FREENOVE_S3
constexpr Pins kPins = {5, 7, 8, 16, 15, 1, 0};
#else
constexpr Pins kPins = {CONFIG_BOARD_I2S_BCLK, CONFIG_BOARD_I2S_WS, CONFIG_BOARD_I2S_DOUT, -1, -1, -1, 0};
#endif
constexpr int kRate = 24000;
const char *const TAG = "board_audio";
i2s_chan_handle_t tx;
i2c_master_dev_handle_t codec;

esp_err_t set(uint8_t reg, uint8_t value) { const uint8_t b[] = {reg, value}; return i2c_master_transmit(codec, b, 2, 100); }

/// ES8311 as an I2S slave, clocked from BCLK, so MCLK is not needed. The register
/// values follow Espressif's es8311 driver (Apache-2.0, github.com/espressif/esp-bsp).
esp_err_t start_codec(int volume) {
  i2c_master_bus_config_t bus = {};
  bus.i2c_port = -1; bus.sda_io_num = (gpio_num_t)kPins.sda; bus.scl_io_num = (gpio_num_t)kPins.scl;
  bus.clk_source = I2C_CLK_SRC_DEFAULT; bus.glitch_ignore_cnt = 7; bus.flags.enable_internal_pullup = true;
  i2c_master_bus_handle_t handle;
  ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus, &handle), TAG, "I2C");
  i2c_device_config_t dev = {};
  dev.dev_addr_length = I2C_ADDR_BIT_LEN_7; dev.device_address = 0x18; dev.scl_speed_hz = 100000;
  ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(handle, &dev, &codec), TAG, "I2C device");
  ESP_RETURN_ON_ERROR(set(0x00, 0x1f), TAG, "no ES8311");
  vTaskDelay(pdMS_TO_TICKS(20));
  static const uint8_t kSetup[][2] = {
      {0x00, 0x00}, {0x00, 0x80},                                      // leave reset, slave, power on
      {0x01, 0xbf}, {0x02, 0x18},                                      // all clocks on, BCLK x 8 = 256 per sample
      {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xff},
      {0x09, 0x0c}, {0x0a, 0x0c},                                      // I2S, 16 bit
      {0x0d, 0x01}, {0x0e, 0x02}, {0x12, 0x00}, {0x13, 0x10},          // analog power, DAC to the output driver
      {0x31, 0x00}, {0x37, 0x08},                                      // not muted (a reset keeps the old setting), no equalizer
  };
  for (const auto &r : kSetup) ESP_RETURN_ON_ERROR(set(r[0], r[1]), TAG, "ES8311");
  return board_audio_set_volume(volume);
}
}  // namespace

esp_err_t board_audio_set_volume(int volume) {
  if (!codec) return ESP_OK;
  volume = std::max(0, std::min(100, volume));
  return set(0x32, volume ? (uint8_t)(91 + volume) : 0);  // half a dB per step; 100 is 0 dB
}

esp_err_t board_audio_init(int volume) {
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  channel.dma_desc_num = 6; channel.dma_frame_num = 240;  // 60 ms
  channel.auto_clear = true;                              // silence when there is nothing to play
  ESP_RETURN_ON_ERROR(i2s_new_channel(&channel, &tx, nullptr), TAG, "I2S");
  i2s_std_config_t std = {};
  std.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(kRate);
  std.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  std.gpio_cfg.mclk = I2S_GPIO_UNUSED; std.gpio_cfg.din = I2S_GPIO_UNUSED;
  std.gpio_cfg.bclk = (gpio_num_t)kPins.bclk; std.gpio_cfg.ws = (gpio_num_t)kPins.ws; std.gpio_cfg.dout = (gpio_num_t)kPins.dout;
  ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(tx, &std), TAG, "I2S pins");
  ESP_RETURN_ON_ERROR(i2s_channel_enable(tx), TAG, "I2S start");
  if (kPins.sda >= 0) ESP_RETURN_ON_ERROR(start_codec(volume), TAG, "codec");  // the clock must run already
  if (kPins.amp >= 0) {
    gpio_config_t io = {}; io.pin_bit_mask = 1ull << (kPins.amp & 63); io.mode = GPIO_MODE_OUTPUT;
    ESP_RETURN_ON_ERROR(gpio_config(&io), TAG, "amplifier");
    gpio_set_level((gpio_num_t)kPins.amp, kPins.amp_on);
  }
  return ESP_OK;
}

bool board_audio_write(void *, const int16_t *pcm, size_t samples) {
  int16_t two[2 * 120];
  while (samples) {
    const size_t n = std::min<size_t>(samples, 120); size_t written;
    for (size_t i = 0; i < n; i++) two[2 * i] = two[2 * i + 1] = pcm[i];
    if (i2s_channel_write(tx, two, n * 4, &written, 1000) != ESP_OK) return false;
    pcm += n; samples -= n;
  }
  return true;
}
