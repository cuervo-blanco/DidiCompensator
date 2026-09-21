#pragma once

#include <cstddef>

namespace heap_activity {
struct Counts {
    std::size_t allocations = 0;
    std::size_t deallocations = 0;
};

// Measures only the calling thread. The test framework runs outside this scope.
void start() noexcept;
auto stop() noexcept -> Counts;
void escape(const void* memory) noexcept;
} // namespace heap_activity
