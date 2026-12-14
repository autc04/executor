#pragma once

#include <sound/soundopts.h>

#include <cstdint>

namespace Executor
{
/* Mixes 8-bit unsigned samples at `infreq` (16.16 Hz) into a ring buffer at
 * `outfreq` (16.16 Hz), from the channel's time until `until`; see
 * sound.cpp.  Returns true when the input is used up.  A null `outbuf`
 * computes the timing without keeping the samples. */
bool sound_resample(const uint8_t *inbuf, uint8_t *outbuf, unsigned int insize,
                    unsigned int outsize, uint32_t infreq, uint32_t outfreq,
                    snd_time *current_start, uint8_t *prev_samp,
                    snd_time *chan_time, snd_time until);
}
