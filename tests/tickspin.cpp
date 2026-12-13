/* Recognizing a program that spins on TickCount (src/time/tickspin.h). */
#include "gtest/gtest.h"

#include <time/tickspin.h>

using namespace Executor;
using us = std::chrono::microseconds;

namespace
{
/* Polls `n` times, `gap` apart from `start`, all returning `ticks`; returns
   how many of them say to sleep. */
int pollRun(TickSpinDetector &d, uint32_t ticks, us start, us gap, int n)
{
    int sleeps = 0;
    for(int i = 0; i < n; i++)
        sleeps += d.poll(ticks, start + gap * i);
    return sleeps;
}
}

TEST(TickSpin, tightPollsOfOneTickSleep)
{
    TickSpinDetector d;
    /* The first poll starts the run; the spinPolls-th repeat after it says
       to sleep, once. */
    EXPECT_EQ(0, pollRun(d, 100, us(0), us(5), TickSpinDetector::spinPolls));
    EXPECT_TRUE(d.poll(100, us(5) * TickSpinDetector::spinPolls));
}

TEST(TickSpin, sleepingStartsTheCountAgain)
{
    TickSpinDetector d;
    int n = 1 + 3 * (TickSpinDetector::spinPolls + 1);
    EXPECT_EQ(3, pollRun(d, 100, us(0), us(5), n));
}

TEST(TickSpin, workBetweenPollsNeverSleeps)
{
    TickSpinDetector d;
    us gap = TickSpinDetector::closePoll + us(1);
    EXPECT_EQ(0, pollRun(d, 100, us(0), gap, 1000));
}

TEST(TickSpin, aNewTickStartsTheCountAgain)
{
    TickSpinDetector d;
    int sleeps = 0;
    us t(0);
    for(uint32_t tick = 0; tick < 100; tick++)
        for(int i = 0; i < TickSpinDetector::spinPolls; i++, t += us(5))
            sleeps += d.poll(tick, t);
    EXPECT_EQ(0, sleeps);
}

TEST(TickSpin, gapAtTheLimitStillCounts)
{
    TickSpinDetector d;
    EXPECT_EQ(1, pollRun(d, 7, us(0), TickSpinDetector::closePoll,
                         TickSpinDetector::spinPolls + 1));
}
