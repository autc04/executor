#pragma once

#include <FileMgr.h>
#include <sound/sounddriver.h>

namespace Executor
{
/* The Sound Driver of the Macintosh 128K, 512K and Plus (unit 3, refNum -4;
 * Inside Macintosh II-221), as programs of that era use it: free-form sound
 * written with PBWrite and stopped with PBKillIO.  Writes play one after
 * another, without a gap, through the Sound Manager's mixer.
 * docs/subsystems/sound-manager.md describes the behavior. */
constexpr INTEGER legacySoundDriverRefNum = -4;

/* PBWrite to the Sound Driver.  An asynchronous write returns at once with
 * ioResult 1 and completes when its last sample has played. */
OSErr legacy_sound_write(ParmBlkPtr pb, bool async);

/* PBKillIO to the Sound Driver: the playing write stops and its completion
 * routine runs with abortErr; pending writes are dropped with abortErr. */
OSErr legacy_sound_kill();

/* Called by the mixer for each buffer it fills, after the Sound Manager's
 * channels.  Returns whether a write is playing. */
bool legacy_sound_mix(const HungerInfo &info);

/* Drops every write without completing it (emulator shutdown, tests). */
void legacy_sound_reset();
}
