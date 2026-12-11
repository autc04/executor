/* The old Sound Driver's free-form mode (sound/legacydriver.cpp). */

#include "gtest/gtest.h"

#include <base/cpu.h>
#include <base/mactype.h>
#include <DeviceMgr.h>
#include <FileMgr.h>
#include <MemoryMgr.h>
#include <SoundDvr.h>
#include <sound/legacydriver.h>
#include <sound/sounddriver.h>

#include <algorithm>
#include <vector>

using namespace Executor;

namespace
{
/* A driver that never pumps by itself: each test runs the mixer. */
class ManualSound : public SoundDriver
{
public:
    bool sound_init() override { return true; }
    void sound_shutdown() override {}
    bool sound_works() override { return true; }
    bool sound_silent() override { return false; }
    void sound_go() override { goCalls++; }
    void sound_stop() override {}
    HungerInfo HungerStart() override { return {}; }
    void HungerFinish() override {}

    int goCalls = 0;
};

constexpr uint8_t silence = 0x80;
constexpr uint32_t rateOne = 0x00010000;   // count 1.0: 22254.54 Hz
constexpr uint32_t rateHalf = 0x00008000;  // count 0.5
constexpr int outRate = 22255;

class LegacySoundDriver : public testing::Test
{
protected:
    ManualSound driver;
    SoundDriver *savedDriver;
    std::vector<Ptr> blocks;
    std::vector<uint8_t> out = std::vector<uint8_t>(1 << 16, silence);

    LegacySoundDriver()
    {
        savedDriver = sound_driver;
        sound_driver = &driver;
        legacy_sound_reset();
    }
    ~LegacySoundDriver()
    {
        legacy_sound_reset();
        sound_driver = savedDriver;
        for(Ptr p : blocks)
            DisposePtr(p);
    }

    Ptr alloc(size_t n)
    {
        Ptr p = NewPtrClear(n);
        blocks.push_back(p);
        return p;
    }

    /* A free-form record of `n` samples of one level. */
    Ptr freeForm(size_t n, uint8_t level, uint32_t count)
    {
        Ptr rec = alloc(6 + n);
        *(GUEST<INTEGER> *)rec = ffMode;
        *(GUEST<uint32_t> *)(rec + 2) = count;
        std::fill_n((uint8_t *)rec + 6, n, level);
        return rec;
    }

    ParmBlkPtr writeBlock(Ptr rec, size_t length, ProcPtr completion = nullptr)
    {
        auto pb = (ParmBlkPtr)alloc(sizeof(ParamBlockRec));
        pb->ioParam.ioRefNum = legacySoundDriverRefNum;
        pb->ioParam.ioBuffer = rec;
        pb->ioParam.ioReqCount = length;
        pb->ioParam.ioCompletion = completion;
        return pb;
    }

    /* Mixes output samples [from, to). */
    bool mix(snd_time from, snd_time to)
    {
        HungerInfo info;
        info.t2 = from;
        info.t3 = to;
        info.buf = out.data();
        info.bufsize = out.size();
        info.rate = outRate;
        return legacy_sound_mix(info);
    }

    /* A completion routine that stores D0 in result[0] and counts its calls
     * in result[1]. */
    ProcPtr recorder(GUEST<int16_t> *result)
    {
        uint32_t at = ptr_to_longint(result);
        auto code = (GUEST<uint16_t> *)alloc(16);
        const uint16_t words[] = {
            0x33C0, uint16_t(at >> 16), uint16_t(at),              // MOVE.W D0,(result).L
            0x5279, uint16_t((at + 2) >> 16), uint16_t(at + 2),    // ADDQ.W #1,(result+2).L
            0x4E75,                                                // RTS
        };
        std::copy(std::begin(words), std::end(words), code);
        return (ProcPtr)code;
    }

    GUEST<int16_t> *result()
    {
        auto r = (GUEST<int16_t> *)alloc(4);
        r[0] = 0x7777;
        r[1] = 0;
        return r;
    }

    /* The length of the run of `level` starting at `from`. */
    size_t run(size_t from, uint8_t level)
    {
        size_t n = 0;
        while(from + n < out.size() && out[from + n] == level)
            n++;
        return n;
    }
};
}

TEST_F(LegacySoundDriver, playsForItsDurationThenCompletes)
{
    GUEST<int16_t> *r = result();
    ParmBlkPtr pb = writeBlock(freeForm(1000, 0x30, rateOne), 6 + 1000, recorder(r));

    EXPECT_EQ(noErr, legacy_sound_write(pb, true));
    EXPECT_EQ(1, pb->ioParam.ioResult);
    EXPECT_EQ(1, driver.goCalls);

    EXPECT_TRUE(mix(0, 500));
    EXPECT_EQ(1, pb->ioParam.ioResult) << "half played";
    EXPECT_EQ(0, r[1]);

    mix(500, 4000);
    EXPECT_EQ(noErr, pb->ioParam.ioResult);
    EXPECT_EQ(6 + 1000, pb->ioParam.ioActCount);
    EXPECT_EQ(1, r[1]) << "completion routine ran once";
    EXPECT_EQ(noErr, r[0]) << "with D0 = noErr";

    EXPECT_NEAR(1000, run(0, 0x30), 2);
    EXPECT_EQ(silence, out[1010]);
    EXPECT_FALSE(mix(4000, 5000)) << "nothing left to play";
}

TEST_F(LegacySoundDriver, countScalesTheRate)
{
    ParmBlkPtr pb = writeBlock(freeForm(1000, 0x30, rateHalf), 6 + 1000);
    legacy_sound_write(pb, true);
    mix(0, 5000);
    EXPECT_EQ(noErr, pb->ioParam.ioResult);
    EXPECT_NEAR(2000, run(0, 0x30), 3) << "count 0.5 plays each sample twice";
}

TEST_F(LegacySoundDriver, queuedWritesPlayWithoutAGap)
{
    ParmBlkPtr a = writeBlock(freeForm(500, 0x30, rateOne), 6 + 500);
    ParmBlkPtr b = writeBlock(freeForm(500, 0xD0, rateOne), 6 + 500);
    legacy_sound_write(a, true);
    legacy_sound_write(b, true);

    mix(0, 300);
    mix(300, 3000);
    EXPECT_EQ(noErr, a->ioParam.ioResult);
    EXPECT_EQ(noErr, b->ioParam.ioResult);

    size_t first = run(0, 0x30);
    EXPECT_NEAR(500, first, 2);
    EXPECT_NEAR(500, run(first, 0xD0), 2) << "the second write follows at once";
}

TEST_F(LegacySoundDriver, killStopsThePlayingWriteAndDropsTheRest)
{
    GUEST<int16_t> *ra = result();
    GUEST<int16_t> *rb = result();
    ParmBlkPtr a = writeBlock(freeForm(1000, 0x30, rateOne), 6 + 1000, recorder(ra));
    ParmBlkPtr b = writeBlock(freeForm(1000, 0xD0, rateOne), 6 + 1000, recorder(rb));
    legacy_sound_write(a, true);
    legacy_sound_write(b, true);
    mix(0, 200);

    EXPECT_EQ(noErr, legacy_sound_kill());
    EXPECT_EQ(abortErr, a->ioParam.ioResult);
    EXPECT_EQ(1, ra[1]) << "the playing write's completion routine runs";
    EXPECT_EQ(abortErr, ra[0]);
    EXPECT_EQ(abortErr, b->ioParam.ioResult);
    EXPECT_EQ(0, rb[1]) << "pending writes are dropped";

    EXPECT_FALSE(mix(200, 3000));
    EXPECT_EQ(silence, out[400]);
}

TEST_F(LegacySoundDriver, otherModesCompleteAtOnce)
{
    Ptr rec = alloc(16);
    *(GUEST<INTEGER> *)rec = swMode;
    ParmBlkPtr pb = writeBlock(rec, 16);
    EXPECT_EQ(noErr, legacy_sound_write(pb, true));
    EXPECT_EQ(noErr, pb->ioParam.ioResult);
    EXPECT_FALSE(mix(0, 100));
}

TEST_F(LegacySoundDriver, deviceManagerRoutesRefNumMinus4)
{
    ParmBlkPtr a = writeBlock(freeForm(1000, 0x30, rateOne), 6 + 1000);
    EXPECT_EQ(noErr, PBWrite(a, true));
    EXPECT_EQ(1, a->ioParam.ioResult);

    auto kill = (ParmBlkPtr)alloc(sizeof(ParamBlockRec));
    kill->cntrlParam.ioCRefNum = legacySoundDriverRefNum;
    EXPECT_EQ(noErr, PBKillIO(kill, false));
    EXPECT_EQ(abortErr, a->ioParam.ioResult);
}
