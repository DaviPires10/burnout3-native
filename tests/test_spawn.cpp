// spawnsafe (1.4.1): b3port/spawn.h -- the work done on the calling thread when the system refuses a new thread
// (spawn_fail_for_tests: every helper acts as refused), and a worker pool's output the same either way.
#include "test.h"

#include "b3asset/bc.h"
#include "b3port/spawn.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

TEST(try_thread_refused_starts_nothing) {
    std::vector<std::thread> pool;
    std::atomic<int> ran{0};
    b3port::spawn_fail_for_tests(true);
    CHECK(!b3port::try_thread(pool, [&ran] { ++ran; }));
    CHECK(pool.empty() && ran == 0);
    b3port::spawn_fail_for_tests(false);
    CHECK(b3port::try_thread(pool, [&ran] { ++ran; }));
    for (auto& t : pool) t.join();
    CHECK(pool.size() == 1 && ran == 1);
}

TEST(async_or_deferred_refused_runs_on_get) {
    b3port::spawn_fail_for_tests(true);
    std::atomic<int> ran{0};
    auto move_only = std::make_unique<int>(41);   // a move-only capture survives the refused launch
    std::future<int> f = b3port::async_or_deferred([&ran, p = std::move(move_only)] { ++ran; return *p + 1; });
    CHECK(f.valid() && ran == 0);                 // deferred: nothing ran yet
    CHECK(b3port::future_done(f));                // a poller takes it now (wait_for(0) == ready would never say so)
    CHECK(f.get() == 42 && ran == 1);             // run here, by get
    // settle leaves a deferred job alone (it never started: nothing to wait for, nothing run just to be dropped)
    std::future<int> g = b3port::async_or_deferred([&ran] { ++ran; return 0; });
    b3port::settle(g);
    CHECK(ran == 1);
    b3port::spawn_fail_for_tests(false);
    std::future<int> h = b3port::async_or_deferred([] { return 7; });
    h.wait();
    CHECK(b3port::future_done(h) && h.get() == 7);
}

// A pool split in fixed strips (bc_encode by block rows): the refused threads' strips are done by the caller, so the
// output is the one thread's, byte for byte
TEST(pool_strips_done_by_the_caller) {
    const int w = 256, h = 256;
    std::vector<std::uint8_t> rgba(std::size_t(w) * h * 4);
    for (std::size_t i = 0; i < rgba.size(); ++i) rgba[i] = std::uint8_t((i * 2654435761u) >> 13);
    std::vector<std::uint8_t> one, many, refused;
    b3asset::bc_encode(b3asset::kBC3, rgba.data(), w, h, one, 1);
    b3asset::bc_encode(b3asset::kBC3, rgba.data(), w, h, many, 4);
    b3port::spawn_fail_for_tests(true);
    b3asset::bc_encode(b3asset::kBC3, rgba.data(), w, h, refused, 4);
    b3port::spawn_fail_for_tests(false);
    CHECK(!one.empty() && one == many && one == refused);
}

TEST_MAIN("spawn (spawnsafe)")
