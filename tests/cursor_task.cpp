/* The cursor task (JCrsrTask), which each tick runs as a Mac's vertical
 * retrace interrupt does (time/vbl.cpp).  A-10 Attack! installs one to
 * move the pointer and waits until it has run. */

#include "gtest/gtest.h"

#include <base/cpu.h>
#include <base/mactype.h>
#include <MemoryMgr.h>
#include <QuickDraw.h>
#include <time/vbl.h>

#include <algorithm>

using namespace Executor;

namespace
{
class CursorTask : public testing::Test
{
protected:
    GUEST<ProcPtr> saved;
    GUEST<int16_t> *calls;
    Ptr code;

    CursorTask()
    {
        saved = LM(JCrsrTask);
        calls = (GUEST<int16_t> *)NewPtrClear(2);
        code = NewPtrClear(16);
        uint32_t at = ptr_to_longint(calls);
        const uint16_t words[] = {
            0x5279, uint16_t(at >> 16), uint16_t(at),   // ADDQ.W #1,(calls).L
            0x4E75,                                     // RTS
        };
        std::copy(std::begin(words), std::end(words), (GUEST<uint16_t> *)code);
    }
    ~CursorTask()
    {
        LM(JCrsrTask) = saved;
        DisposePtr(code);
        DisposePtr((Ptr)calls);
    }
};
}

TEST_F(CursorTask, eachTickRunsTheInstalledTask)
{
    LM(JCrsrTask) = (ProcPtr)code;

    ROMlib_tick_tasks(1);
    ROMlib_tick_tasks(1);

    EXPECT_EQ(2, *calls);
}

TEST_F(CursorTask, executorsOwnTaskDoesNothing)
{
    ROMlib_tick_tasks(1);

    EXPECT_EQ(0, *calls);
}
