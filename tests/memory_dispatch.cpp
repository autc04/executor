/* The Virtual Memory Manager (mman/memorydispatch.cpp), called as programs
 * call it: MOVEQ #selector,D0, the _MemoryDispatch trap, with the address or
 * table in A0 and the count in A1.  This checks multiversal's declarations
 * too: the selectors, and GetPhysical's count coming back in A0.  Prince of
 * Persia 2 locks its buffers with LockMemory. */

#include "gtest/gtest.h"

#include <base/cpu.h>
#include <base/mactype.h>
#include <MemoryMgr.h>

#include <algorithm>

using namespace Executor;

namespace
{
constexpr uint16_t memoryDispatch = 0xA05C;
constexpr uint16_t memoryDispatchA0Result = 0xA15C;

class MemoryDispatch : public testing::Test
{
protected:
    Ptr code = NewPtrClear(16);
    Ptr block = NewPtrClear(78);
    /* A LogicalToPhysicalTable with room for 8 physical blocks: address
     * and count, then 8 more pairs. */
    GUEST<uint32_t> *table = (GUEST<uint32_t> *)NewPtrClear(9 * 8);

    ~MemoryDispatch()
    {
        DisposePtr((Ptr)table);
        DisposePtr(block);
        DisposePtr(code);
    }

    /* Runs MOVEQ #selector,D0; trap; RTS with A0 and A1 set, and returns
     * the result in D0. */
    int16_t call(uint16_t trap, int selector, uint32_t a0, uint32_t a1)
    {
        const uint16_t words[] = { uint16_t(0x7000 | (selector & 0xFF)), trap, 0x4E75 };
        std::copy(std::begin(words), std::end(words), (GUEST<uint16_t> *)code);
        /* The code is rewritten for each call, so its old translation goes
         * first, as a program flushes the cache after writing code. */
        ROMlib_destroy_blocks(ptr_to_longint(code), sizeof words, false);
        EM_A0 = a0;
        EM_A1 = a1;
        execute68K(ptr_to_longint(code));
        return EM_D0 & 0xFFFF;
    }
};
}

TEST_F(MemoryDispatch, holdingAndLockingSucceed)
{
    uint32_t at = ptr_to_longint(block);
    for(int selector : { 0, 2, 4, 3, 1 })  // Hold, Lock, LockContiguous, Unlock, Unhold
    {
        EXPECT_EQ(noErr, call(memoryDispatch, selector, at, 78)) << "selector " << selector;
        EXPECT_EQ(at, EM_A0) << "A0 is kept";
    }
}

TEST_F(MemoryDispatch, getPhysicalGivesTheRangeItself)
{
    uint32_t at = ptr_to_longint(block);
    table[0] = at;
    table[1] = 78;

    EXPECT_EQ(noErr, call(memoryDispatchA0Result, 5, ptr_to_longint(table), 8));
    EXPECT_EQ(1u, EM_A0) << "one physical block";
    EXPECT_EQ(at, table[2]);
    EXPECT_EQ(78u, table[3]);
    EXPECT_EQ(0u, table[1]) << "nothing left to translate";
    EXPECT_EQ(at + 78, table[0]);
}

TEST_F(MemoryDispatch, getPhysicalWithNoRoomCountsTheBlocksNeeded)
{
    uint32_t at = ptr_to_longint(block);
    table[0] = at;
    table[1] = 78;

    EXPECT_EQ(noErr, call(memoryDispatchA0Result, 5, ptr_to_longint(table), 0));
    EXPECT_EQ(1u, EM_A0);
    EXPECT_EQ(at, table[0]) << "the table is unchanged";
    EXPECT_EQ(78u, table[1]);
    EXPECT_EQ(0u, table[2]);
}

