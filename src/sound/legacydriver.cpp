/* The Macintosh Plus Sound Driver's free-form mode, played through the
 * Sound Manager's mixer.  See legacydriver.h. */

#include <base/common.h>
#include <SoundDvr.h>
#include <sound/legacydriver.h>
#include <sound/soundmix.h>
#include <sound/soundopts.h>
#include <file/file.h>
#include <time/syncint.h>
#include <prefs/prefs.h>
#include <error/error.h>

#include <cstddef>
#include <deque>

using namespace Executor;

namespace
{
/* A free-form record (FFSynthRec): mode, count (Fixed), then the
 * samples.  Every record starts with its mode (ffMode, swMode, ftMode). */
constexpr int ffHeaderBytes = offsetof(FFSynthRec, waveBytes);
static_assert(ffHeaderBytes == 6);

/* The driver's sample rate at count 1.0: 22254.54 Hz, in 16.16. */
constexpr uint64_t baseRate = 0x56EE8BA3;

struct Write
{
    ParmBlkPtr pb;
    bool async;
};

std::deque<Write> queue;

/* Resampler state of the write at the front of the queue.  Successive
 * writes continue where the previous one ended. */
snd_time voiceTime = 0;
snd_time voiceStart = 0;
uint8_t prevSample = 0x80;

/* True while the mixer runs; writes issued from completion routines then
 * join the queue without restarting the mixer. */
bool inMixer = false;

void complete(const Write &w, OSErr err)
{
    w.pb->ioParam.ioResult = err;
    if(err == noErr)
        w.pb->ioParam.ioActCount = w.pb->ioParam.ioReqCount;
    if(w.async)
        if(ProcPtr comp = w.pb->ioParam.ioCompletion)
            CALLCOMPLETION(w.pb, comp, err);
}

void resetVoice()
{
    voiceTime = 0;
    voiceStart = 0;
    prevSample = 0x80;
}

const uint8_t *record(ParmBlkPtr pb)
{
    return (const uint8_t *)(Ptr)pb->ioParam.ioBuffer;
}

INTEGER recordMode(ParmBlkPtr pb)
{
    return *(const GUEST<INTEGER> *)record(pb);
}

/* The free-form sample rate in 16.16 Hz. */
uint32_t recordRate(ParmBlkPtr pb)
{
    uint32_t count = *(const GUEST<uint32_t> *)(record(pb) + 2);
    return uint32_t((uint64_t(count) * baseRate) >> 16);
}
}

OSErr Executor::legacy_sound_write(ParmBlkPtr pb, bool async)
{
    pb->ioParam.ioActCount = 0;

    bool playable = pb->ioParam.ioBuffer
        && pb->ioParam.ioReqCount >= ffHeaderBytes + 2
        && recordMode(pb) == ffMode && recordRate(pb) != 0;

    if(pb->ioParam.ioBuffer && pb->ioParam.ioReqCount >= 2
       && recordMode(pb) != ffMode)
        warning_unimplemented("Sound Driver mode %d (%s) plays silence",
                              (int)recordMode(pb),
                              recordMode(pb) == swMode   ? "square wave"
                              : recordMode(pb) == ftMode ? "four-tone"
                                                         : "unknown");

    /* With sound off there is nothing to time the write against. */
    if(!playable || ROMlib_PretendSound == soundoff || !sound_driver
       || !sound_driver->sound_works())
    {
        complete({ pb, async }, noErr);
        return noErr;
    }

    pb->ioParam.ioResult = 1;  // in progress
    queue.push_back({ pb, async });
    if(!inMixer)
        sound_driver->sound_go();

    if(async)
        return noErr;
    while(pb->ioParam.ioResult > 0)
        syncint_wait_interrupt();
    return pb->ioParam.ioResult;
}

OSErr Executor::legacy_sound_kill()
{
    std::deque<Write> killed;
    killed.swap(queue);
    resetVoice();

    for(size_t i = 0; i < killed.size(); i++)
    {
        if(i == 0)
            complete(killed[i], abortErr);
        else
            killed[i].pb->ioParam.ioResult = abortErr;
    }
    return noErr;
}

bool Executor::legacy_sound_mix(const HungerInfo &info)
{
    bool playing = false;
    inMixer = true;

    while(!queue.empty())
    {
        /* Nothing played while the queue was empty: start now. */
        if(voiceTime < info.t2)
        {
            snd_time gap = info.t2 - voiceTime;
            voiceTime += gap;
            voiceStart += SND_PROMOTE(gap);
        }
        playing = true;
        if(voiceTime >= info.t3)
            break;

        Write w = queue.front();
        const uint8_t *samples = record(w.pb) + ffHeaderBytes;
        unsigned int n = w.pb->ioParam.ioReqCount - ffHeaderBytes;

        if(!sound_resample(samples, info.buf, n, info.bufsize,
                           recordRate(w.pb), uint32_t(info.rate) << 16,
                           &voiceStart, &prevSample, &voiceTime, info.t3))
            break;

        queue.pop_front();
        complete(w, noErr);  // may queue the next write
    }

    inMixer = false;
    return playing;
}

void Executor::legacy_sound_reset()
{
    queue.clear();
    resetVoice();
}
