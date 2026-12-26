// Plays the voice clips: 16 kHz IMA ADPCM from the voices partition, sent to GPIO21 by DMA as a 1-bit stream (PDM)
#pragma once
#include "types.h"
namespace audio {
bool begin();
void play(sanket::Clip c, uint8_t volume);   // returns at once, replaces what is playing
bool playing();
}  // namespace audio
