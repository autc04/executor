/* SndPlayDoubleBuffer: the mixer plays each buffer and calls the
 * program's doubleBack routine (sound/sound.cpp), and pretend mode times
 * the buffers instead (sound/soundIMVI.cpp). */

#include "gtest/gtest.h"

#include <base/cpu.h>
#include <base/mactype.h>
#include <MemoryMgr.h>
#include <SoundMgr.h>
#include <prefs/prefs.h>
#include <sound/sounddriver.h>
#include <sound/soundopts.h>

#include <algorithm>
#include <vector>

using namespace Executor;

namespace
{
constexpr uint8_t silence = 0x80;
constexpr int hunger = 512;

/* A driver that mixes only when a test asks, keeping every sample. */
class RecordingSound : public SoundDriver
{
public:
    bool sound_init() override { return true; }
    void sound_shutdown() override {}
    bool sound_works() override { return true; }
    bool sound_silent() override { return false; }
    void sound_go() override {}
    void sound_stop() override {}
    HungerInfo HungerStart() override
    {
        HungerInfo info;
        info.buf = buffer;
        info.bufsize = hunger;
        info.rate = 22255;
        info.t2 = time;
        info.t3 = time + hunger;
        return info;
    }
    void HungerFinish() override
    {
        played.insert(played.end(), buffer, buffer + hunger);
        std::fill_n(buffer, hunger, silence);
        time += hunger;
    }

    uint8_t buffer[hunger];
    snd_time time = 0;
    std::vector<uint8_t> played;

    RecordingSound() { std::fill_n(buffer, hunger, silence); }
};

class DoubleBuffer : public testing::Test
{
protected:
    RecordingSound driver;
    SoundDriver *savedDriver;
    sound_t savedMode;
    std::vector<Ptr> blocks;
    GUEST<int16_t> *calls;
    SndDoubleBufferHeader *header;

    DoubleBuffer()
    {
        savedDriver = sound_driver;
        savedMode = ROMlib_PretendSound;
        sound_driver = &driver;
        calls = (GUEST<int16_t> *)alloc(2);

        header = (SndDoubleBufferHeader *)alloc(sizeof(SndDoubleBufferHeader));
        header->dbhNumChannels = 1;
        header->dbhSampleSize = 8;
        header->dbhCompressionID = 0;
        header->dbhPacketSize = 0;
        header->dbhSampleRate = 0;
        header->dbhBufferPtr[0] = buffer(200, 0x30);
        header->dbhBufferPtr[1] = buffer(200, 0xD0);
        header->dbhDoubleBack = SndDoubleBackUPP(doubleBack());
    }
    ~DoubleBuffer()
    {
        sound_driver = savedDriver;
        ROMlib_PretendSound = savedMode;
        for(Ptr p : blocks)
            DisposePtr(p);
    }

    Ptr alloc(size_t n)
    {
        Ptr p = NewPtrClear(n);
        blocks.push_back(p);
        return p;
    }

    /* A ready buffer of `frames` samples of one level. */
    SndDoubleBufferPtr buffer(int frames, uint8_t level)
    {
        auto db = (SndDoubleBufferPtr)alloc(sizeof(SndDoubleBuffer) + frames);
        db->dbNumFrames = frames;
        db->dbFlags = dbBufferReady;
        std::fill_n((uint8_t *)db->dbSoundData, frames, level);
        return db;
    }

    /* PROCEDURE DoubleBack(chan: SndChannelPtr; buf: SndDoubleBufferPtr),
     * counting its calls in `calls'. */
    void *doubleBack()
    {
        uint32_t at = ptr_to_longint(calls);
        auto code = (GUEST<uint16_t> *)alloc(16);
        const uint16_t words[] = {
            0x205F,                                     // MOVEA.L (A7)+,A0
            0x508F,                                     // ADDQ.L #8,A7
            0x5279, uint16_t(at >> 16), uint16_t(at),   // ADDQ.W #1,(calls).L
            0x4ED0,                                     // JMP (A0)
        };
        std::copy(std::begin(words), std::end(words), code);
        return code;
    }

    /* The length of the run of `level` starting at `from`. */
    size_t run(size_t from, uint8_t level)
    {
        size_t n = 0;
        while(from + n < driver.played.size() && driver.played[from + n] == level)
            n++;
        return n;
    }
};
}

/* A sample rate of 0 plays at the output's rate (EV Override passes 0
 * for "the output's rate" when the Sound Manager is older than 3.1). */
TEST_F(DoubleBuffer, rateZeroPlaysAtTheOutputRate)
{
    ROMlib_PretendSound = soundon;
    GUEST<SndChannelPtr> chan = nullptr;
    const LONGINT initMono = 0x80;
    ASSERT_EQ(noErr, SndNewChannel(&chan, sampledSynth, initMono, nullptr));
    ASSERT_EQ(noErr, SndPlayDoubleBuffer(chan, header));

    for(int i = 0; i < 4; i++)
        sound_callback(0, nullptr);

    EXPECT_EQ(2, calls[0]) << "doubleBack ran for each buffer";
    EXPECT_NEAR(200, run(0, 0x30), 2);
    EXPECT_NEAR(200, run(run(0, 0x30), 0xD0), 2);

    SndDisposeChannel(chan, true);
}

/* Pretend mode times each buffer by its rate; a rate of 0 must not divide
 * by zero. */
TEST_F(DoubleBuffer, rateZeroInPretendMode)
{
    ROMlib_PretendSound = soundpretend;
    auto chan = (SndChannelPtr)alloc(sizeof(SndChannel));
    EXPECT_EQ(noErr, SndPlayDoubleBuffer(chan, header));

    /* The last buffer stops the timer the first call started. */
    header->dbhBufferPtr[0]->dbFlags = dbLastBuffer;
    EXPECT_EQ(noErr, SndPlayDoubleBuffer(chan, header));
}

/* Pretend mode gives a program a channel when it asks for one (passing
 * nil), as the Sound Manager does: Hellcats then plays on it and disposes
 * of it. */
TEST_F(DoubleBuffer, pretendModeMakesAChannel)
{
    ROMlib_PretendSound = soundpretend;
    GUEST<SndChannelPtr> chan = nullptr;

    ASSERT_EQ(noErr, SndNewChannel(&chan, sampledSynth, 0, nullptr));
    EXPECT_NE(nullptr, (SndChannelPtr)chan);
    EXPECT_EQ(noErr, SndDisposeChannel(chan, true));
}

/* Disposing of a channel stops pretend mode's timing of its double buffer,
 * before the program frees the buffers (Hellcats does, and the timer then
 * read freed memory and crashed Executor). */
TEST_F(DoubleBuffer, pretendModeStopsWhenItsChannelIsDisposed)
{
    ROMlib_PretendSound = soundpretend;
    header->dbhSampleRate = 0x56EE8BA3;
    GUEST<SndChannelPtr> chan = nullptr;
    ASSERT_EQ(noErr, SndNewChannel(&chan, sampledSynth, 0, nullptr));

    ASSERT_EQ(noErr, SndPlayDoubleBuffer(chan, header));
    EXPECT_EQ((SndChannelPtr)chan, pretend_double_buffer_channel());

    EXPECT_EQ(noErr, SndDisposeChannel(chan, true));
    EXPECT_EQ(nullptr, pretend_double_buffer_channel());
}
