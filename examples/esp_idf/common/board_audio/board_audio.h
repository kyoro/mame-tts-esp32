// SPDX-License-Identifier: Apache-2.0
// The speaker of the board chosen in menuconfig ("Example board"), 24 kHz. Playback only.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/// volume: 0 to 100. Without a codec it does nothing; use mame_tts_options_t::volume.
esp_err_t board_audio_init(int volume);
esp_err_t board_audio_set_volume(int volume);
/// A mame_tts_write_t: mono samples. Blocks while the output is full.
bool board_audio_write(void *unused, const int16_t *pcm, size_t samples);

#ifdef __cplusplus
}
#endif
