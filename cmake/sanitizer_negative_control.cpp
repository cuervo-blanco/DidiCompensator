// Intentionally faulty standalone programs. Never linked into the product/tests.
#include <atomic>
#include <limits>
#include <thread>

auto main(int argc, char**) -> int
{
#if DIDI_TEST_address
    auto* values = new int[4];
    volatile int* observable = values;
    observable[argc + 4] = 42;
    delete[] values;
#elif DIDI_TEST_thread
    int value = 0;
    std::atomic<bool> start {false};
    auto race = [&] {
        while(! start.load()) {
        }
        for(int i = 0; i < 10000; ++i)
            value = value + 1;
    };
    std::thread first(race), second(race);
    start.store(true);
    first.join();
    second.join();
    return value == 0;
#elif DIDI_TEST_undefined
    volatile int value = std::numeric_limits<int>::max();
    value = value + argc;
#else
    #error Select a sanitizer negative control
#endif
    return 0;
}
