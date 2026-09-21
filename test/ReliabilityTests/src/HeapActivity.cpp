#include "HeapActivity.h"

#include <cstdlib>
#include <atomic>

#if DIDI_HEAP_MONITOR_ENABLED
    #include <pthread.h>
#endif

namespace {
thread_local heap_activity::Counts counts;
std::atomic<const void*> escapedMemory {nullptr};
#if DIDI_HEAP_MONITOR_ENABLED
pthread_key_t countsKey;
pthread_once_t keyOnce = PTHREAD_ONCE_INIT;
std::atomic<bool> keyReady {false};

void createCountsKey()
{
    if(pthread_key_create(&countsKey, nullptr) != 0)
        std::abort();
    keyReady.store(true, std::memory_order_release);
}

auto currentCounts() noexcept -> heap_activity::Counts*
{
    // C++ TLS lookup can allocate on first access. Never do it in a malloc hook.
    return keyReady.load(std::memory_order_acquire)
               ? static_cast<heap_activity::Counts*>(pthread_getspecific(countsKey))
               : nullptr;
}
#endif
} // namespace

void heap_activity::start() noexcept
{
    counts = {};
#if DIDI_HEAP_MONITOR_ENABLED
    if(pthread_once(&keyOnce, createCountsKey) != 0 || pthread_setspecific(countsKey, &counts) != 0)
        std::abort();
#endif
}

auto heap_activity::stop() noexcept -> Counts
{
#if DIDI_HEAP_MONITOR_ENABLED
    if(keyReady.load(std::memory_order_acquire) && pthread_setspecific(countsKey, nullptr) != 0)
        std::abort();
#endif
    return counts;
}

void heap_activity::escape(const void* memory) noexcept
{
    escapedMemory.store(memory, std::memory_order_relaxed);
}

#if DIDI_HEAP_MONITOR_ENABLED

static auto monitoredMalloc(std::size_t size) -> void*
{
    if(auto* active = currentCounts())
        ++active->allocations;
    return std::malloc(size);
}

static auto monitoredCalloc(std::size_t count, std::size_t size) -> void*
{
    if(auto* active = currentCounts())
        ++active->allocations;
    return std::calloc(count, size);
}

static auto monitoredRealloc(void* pointer, std::size_t size) -> void*
{
    if(auto* active = currentCounts())
        ++active->allocations;
    return std::realloc(pointer, size);
}

static void monitoredFree(void* pointer)
{
    if(auto* active = currentCounts(); active != nullptr && pointer != nullptr)
        ++active->deallocations;
    std::free(pointer);
}

// dyld redirects calls from other images; originals called here stay untouched.
// This lives in a test-only dylib, never in the shipping audio plugin.
struct Interposition {
    const void* replacement;
    const void* original;
};
__attribute__((used, section("__DATA,__interpose"))) static const Interposition interpositions[] {
    {reinterpret_cast<const void*>(&monitoredMalloc), reinterpret_cast<const void*>(&malloc)},
    {reinterpret_cast<const void*>(&monitoredCalloc), reinterpret_cast<const void*>(&calloc)},
    {reinterpret_cast<const void*>(&monitoredRealloc), reinterpret_cast<const void*>(&realloc)},
    {reinterpret_cast<const void*>(&monitoredFree), reinterpret_cast<const void*>(&free)}};
#endif
