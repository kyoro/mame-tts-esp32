// SPDX-License-Identifier: Apache-2.0
// The unmodified model files of mame-tts, linked into flash.
#include "mame_tts.h"

#if defined(ESP_PLATFORM)
// One section per file, so the linker drops the ones nobody asks for.
#define MODEL(name, file)                                                      \
  __asm__(".section .rodata.mame_" #name ", \"a\", @progbits\n.balign 16\n"    \
          "mame_model_" #name ":\n.incbin \"models/" file "\"\n"               \
          "mame_model_" #name "_end:\n.byte 0\n.balign 4\n.previous\n");       \
  extern const uint8_t mame_model_##name[], mame_model_##name##_end[];         \
  mame_tts_blob_t mame_tts_model_##name(void) {                                \
    mame_tts_blob_t b = {mame_model_##name, (size_t)(mame_model_##name##_end - mame_model_##name)}; \
    return b;                                                                  \
  }
#else
// On a computer, load the files yourself.
#define MODEL(name, file) mame_tts_blob_t mame_tts_model_##name(void) { mame_tts_blob_t b = {0, 0}; return b; }
#endif

MODEL(voice, "chibi-tts-looped-cnn.bin")
MODEL(yomi, "mame-yomi.bin")
MODEL(english, "english.bin")
