/* The Virtual Memory Manager of Inside Macintosh: Memory, chapter 3, as a
 * Mac without virtual memory answers it.  Its calls come through
 * _MemoryDispatch (0xA05C), declared in multiversal's MemoryMgr.yaml.
 *
 * Executor has no paging and no physical addresses: memory is always
 * resident, so holding and locking succeed and change nothing, and a range
 * is its own single physical block.  Prince of Persia 2 locks its buffers
 * with LockMemory. */

#include <base/common.h>
#include <MemoryMgr.h>

using namespace Executor;

OSErr Executor::C_HoldMemory(void *address, uint32_t count)
{
    return noErr;
}

OSErr Executor::C_UnholdMemory(void *address, uint32_t count)
{
    return noErr;
}

OSErr Executor::C_LockMemory(void *address, uint32_t count)
{
    return noErr;
}

OSErr Executor::C_UnlockMemory(void *address, uint32_t count)
{
    return noErr;
}

OSErr Executor::C_LockMemoryContiguous(void *address, uint32_t count)
{
    return noErr;
}

/* *physicalEntryCount comes in as the number of physical blocks the table
 * has room for and goes back as the number filled in.  With room for none,
 * it only says how many the whole range needs.  The logical block moves
 * past what was translated, so a caller's loop "while the count is not 0"
 * ends. */
OSErr Executor::C_GetPhysical(LogicalToPhysicalTable *addresses,
                              GUEST<uint32_t> *physicalEntryCount)
{
    MemoryBlock &logical = addresses->logical;
    uint32_t count = logical.count;

    if(count == 0)
        *physicalEntryCount = 0;
    else if(*physicalEntryCount == 0)
        *physicalEntryCount = 1;
    else
    {
        addresses->physical[0] = logical;
        logical.address = guest_cast<void *>(guest_cast<uint32_t>(logical.address) + count);
        logical.count = 0;
        *physicalEntryCount = 1;
    }
    return noErr;
}
