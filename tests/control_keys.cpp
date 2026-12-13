/* The control server maps characters to keys through the guest's keyboard
 * layout (control/keymap.cpp), which only the emulator thread may read: the
 * control server's own thread once loaded the layout through the Resource
 * Manager while the program ran, and Out of This World crashed.  Here the
 * test's thread is the emulator thread, draining posted work as the
 * emulator does, and requests come from an io thread of their own. */

#include "gtest/gtest.h"

#include <base/cpu.h>
#include <base/emulator_thread.h>
#include <control/controlops.h>
#include <control/keymap.h>
#include <EventMgr.h>
#include <OSEvent.h>
#include <osevent/osevent.h>
#include <time/syncint.h>
#include <vdriver/vdriver.h>

#include <atomic>
#include <chrono>
#include <thread>

using namespace Executor;
using namespace std::chrono_literals;
namespace asio = boost::asio;

namespace
{
constexpr uint8_t keyN = 0x2D;  // MKV_N

/* Runs the work posted for the emulator, as its interrupt safe points do,
 * with interrupts unmasked (the tests' CPU state masks them). */
void drainEmulatorWork()
{
    auto savedSr = cpu_state.sr;
    cpu_state.sr &= ~0x0700;
    syncint_check_interrupt();
    cpu_state.sr = savedSr;
}

/* Runs `f` as emulator work, on this thread. */
template<typename F>
void onThisEmulatorThread(F f)
{
    std::atomic<bool> done = false;
    runOnEmulatorThread([&] { f(); done = true; });
    for(int i = 0; i < 1000 && !done; i++)
        drainEmulatorWork();
    ASSERT_TRUE(done);
}

/* The interrupt vector that runs posted work, which the test program does
 * not set up by itself. */
class ControlKeys : public testing::Test
{
protected:
    static void SetUpTestSuite() { syncint_init(); }
    static void TearDownTestSuite() { syncint_shutdown(); }
};
}

TEST_F(ControlKeys, theLayoutIsReadOnTheEmulatorThread)
{
    std::optional<control::KeyStroke> stroke;
    onThisEmulatorThread([&] { stroke = control::lookupChar('n'); });

    ASSERT_TRUE(stroke);
    EXPECT_EQ(keyN, stroke->key);
    EXPECT_EQ(0, stroke->modifiers);
}

TEST_F(ControlKeys, anotherThreadMayNotReadTheLayout)
{
    std::optional<control::KeyStroke> stroke = control::KeyStroke{};
    std::thread other([&] { stroke = control::lookupChar('n'); });
    other.join();

    EXPECT_FALSE(stroke);
}

/* A key request names a character; the io thread asks the emulator thread
 * to map it, and the key goes down. */
TEST_F(ControlKeys, aKeyRequestMapsItsCharacterOnTheEmulatorThread)
{
    std::unique_ptr<EventSink> savedSink = std::move(EventSink::instance);
    EventSink::instance = std::make_unique<EventSink>();

    asio::io_context io;
    std::atomic<bool> replied = false;
    control::Reply reply;
    asio::co_spawn(io, control::runVerb(R"({"cmd":"keydown","name":"n"})"),
                   [&](std::exception_ptr, control::Reply r) {
                       reply = std::move(r);
                       replied = true;
                   });
    std::thread ioThread([&] { io.run(); });

    auto deadline = std::chrono::steady_clock::now() + 5s;
    while(!replied && std::chrono::steady_clock::now() < deadline)
    {
        drainEmulatorWork();
        std::this_thread::sleep_for(1ms);
    }
    io.stop();
    ioThread.join();

    ASSERT_TRUE(replied);
    EXPECT_TRUE(reply.json["ok"].as_bool()) << boost::json::serialize(reply.json);

    /* Let the key go and forget its events, for the tests after this one. */
    onThisEmulatorThread([] { ROMlib_SetKey(keyN, false); });
    FlushEvents(everyEvent, 0);
    EventSink::instance = std::move(savedSink);
}
