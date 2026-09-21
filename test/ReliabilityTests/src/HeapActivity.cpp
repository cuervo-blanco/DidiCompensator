#include "HeapActivity.h"

#include <cstdlib>

namespace {
thread_local bool watching = false;
thread_local heap_activity::Counts counts;
const void* volatile escapedMemory = nullptr;
} // namespace

void heap_activity::start() noexcept
{
    counts = {};
    watching = true;
}

auto heap_activity::stop() noexcept -> Counts
{
    watching = false;
    return counts;
}

void heap_activity::escape(const void* memory) noexcept
{
    escapedMemory = memory;
}

#if DIDI_HEAP_MONITOR_ENABLED

static auto monitoredMalloc(std::size_t size) -> void*
{
    if(watching)
        ++counts.allocations;
    return std::malloc(size);
}

static auto monitoredCalloc(std::size_t count, std::size_t size) -> void*
{
    if(watching)
        ++counts.allocations;
    return std::calloc(count, size);
}

static auto monitoredRealloc(void* pointer, std::size_t size) -> void*
{
    if(watching)
        ++counts.allocations;
    return std::realloc(pointer, size);
}

static void monitoredFree(void* pointer)
{
    if(watching && pointer != nullptr)
        ++counts.deallocations;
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
