/* Waiting for a timer interrupt (src/time/syncint.cpp). */
#include "gtest/gtest.h"

#include <base/cpu.h>
#include <time/syncint.h>

#include <atomic>
#include <chrono>
#include <thread>

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <pthread.h>
#include <signal.h>
#endif

using namespace Executor;
using namespace std::chrono_literals;

/* An interrupt that arrived before the wait began must end the wait at once.
   On hosts that deliver the timer as a signal, the wait used to sleep for the
   next signal regardless, and the timer is one-shot: the emulator hung until
   something else posted a timer, which in a synchronous wait nothing did. */
TEST(Syncint, interruptBeforeTheWaitEndsIt)
{
    syncint_init();
    syncint_post(1ms);
    auto give_up = std::chrono::steady_clock::now() + 10s;
    while(!INTERRUPT_PENDING() && std::chrono::steady_clock::now() < give_up)
        std::this_thread::yield();
    ASSERT_TRUE(INTERRUPT_PENDING()) << "the timer never fired";

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    /* If the wait sleeps anyway, wake it after a while so the test can fail
       instead of hanging. */
    std::atomic<bool> waited{ false }, rescued{ false };
    pthread_t self = pthread_self();
    std::thread rescuer([&] {
        auto until = std::chrono::steady_clock::now() + 2s;
        while(!waited && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(10ms);
        if(!waited)
        {
            rescued = true;
            pthread_kill(self, SIGALRM);
        }
    });
#endif

    syncint_wait_interrupt();

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    waited = true;
    rescuer.join();
    EXPECT_FALSE(rescued) << "the wait slept through an interrupt that had already arrived";
#endif
    syncint_shutdown();
}
