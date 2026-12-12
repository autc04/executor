/* _MemoryDispatch (0xA05C; GetPhysical comes through 0xA15C,
 * _MemoryDispatchA0Result): the Virtual Memory Manager of Inside
 * Macintosh: Memory, chapter 3, as a Mac without virtual memory answers it.
 *
 * Executor has no paging and no physical addresses: memory is always
 * resident, so holding and locking succeed and change nothing, and a range
 * is its own single physical block.  Prince of Persia 2 locks its buffers
 * with LockMemory. */

#include <base/common.h>
#include <MemoryMgr.h>
#include <base/cpu.h>
#include <error/error.h>

using namespace Executor;

namespace
{
/* The selector in D0. */
enum : uint16_t
{
    holdMemory = 0,
    unholdMemory = 1,
    lockMemory = 2,
    unlockMemory = 3,
    lockMemoryContiguous = 4,
    getPhysical = 5,
};

/* A MemoryBlock: a range's start and length in bytes.  A
 * LogicalToPhysicalTable is the logical block followed by the physical
 * blocks the caller has room for. */
struct MemoryBlock
{
    GUEST<uint32_t> address;
    GUEST<uint32_t> count;
};

/* GetPhysical: A0 is the table, A1 how many physical blocks it holds; the
 * count of blocks filled in comes back in A0.  With 0 blocks it only says
 * how many the whole range needs.  The logical block moves past what was
 * translated, so a caller's loop "while the count is not 0" ends. */
uint32_t get_physical(MemoryBlock *table, uint32_t room)
{
    MemoryBlock &logical = table[0];
    uint32_t count = logical.count;
    if(count == 0)
        return 0;
    if(room == 0)
        return 1;

    table[1] = logical;
    logical.address = logical.address + count;
    logical.count = 0;
    return 1;
}
}

RAW_68K_IMPLEMENTATION(MemoryDispatch)
{
    uint16_t selector = EM_D0 & 0xFFFF;
    switch(selector)
    {
        case holdMemory:
        case unholdMemory:
        case lockMemory:
        case unlockMemory:
        case lockMemoryContiguous:
            EM_D0 = noErr;
            break;

        case getPhysical:
            EM_A0 = get_physical(ptr_from_longint<MemoryBlock *>(EM_A0), EM_A1);
            EM_D0 = noErr;
            break;

        default:
            warning_unimplemented("_MemoryDispatch selector %d", selector);
            EM_D0 = paramErr;
            break;
    }
    return POPADDR();
}
