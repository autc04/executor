#if !defined(__RSYS_VBL__)
#define __RSYS_VBL__

#include <base/traps.h>
#include <ExMacTypes.h>


namespace Executor
{
extern void ROMlib_clockonoff(LONGINT onoroff);

/* The work of each tick, as a Mac's vertical retrace interrupt does it: the
   cursor task (JCrsrTask), then the VBL tasks that are due.  The tick
   interrupt calls it with the ticks since its last call. */
extern void ROMlib_tick_tasks(ULONGINT ticks_elapsed);
}

#endif /* !defined(__RSYS_VBL__) */
