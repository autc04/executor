# Stale 68k translations in freed heap blocks

## Symptom

Shufflepuck Café 1.0 crashed at startup under native Executor: after
`ReleaseResource('CODE', 4)` and a `NewPtr(1024)` it jumped to guest address
0, hit the `Unimplemented` trap and the host took a SIGSEGV. Trap breakpoints
made the crash disappear, even with a single stepped instruction.

## Cause

Entering Executor's debugger flushes syn68k's whole translation cache, which
is why any breakpoint hid the bug. The program runs `CODE` 4 from the heap,
releases the resource, allocates a new pointer at the same address and copies
new code into it with ordinary stores, then runs it. syn68k still held the
translations of the old `CODE` 4 bytes for those addresses and ran them
instead. On a 68000, which has no instruction cache, the program is correct;
1988 programs never flushed a cache.

Executor already discarded translations when the Memory Manager *moved* a
block (`ROMlib_moveblock`, compaction), but not when it freed one.

## Fix

`ROMlib_freeblock` now destroys all translations inside the freed block's
data. Code compiled from a free block is dead by definition, and syn68k's
ranged destruction is a range-tree lookup, so blocks that never held code cost
almost nothing. Trap handlers end the calling translation block, so
destroying blocks during a trap is already routine (`BlockMove`,
`ROMlib_moveblock`).

## Test

`CPU.freedBlockRunsNewCode` (tests/cpu.cpp) runs code from a pointer block,
disposes it, writes different code to the same memory and runs it again. It
failed before the fix (returned the old value 1) and passes after it. The test
writes through the old pointer instead of waiting for the allocator to return
the same address, because placement depends on heap history.
