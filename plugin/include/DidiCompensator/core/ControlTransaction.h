#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>

namespace didi_compensator::core {
// Control threads only. Nested metadata writes belong to the outer transaction.
// Audio reads the sequence and retains its last settings while it is odd.
class ControlTransaction
{
public:
    ControlTransaction(std::recursive_mutex& mutex, std::atomic<uint64_t>& counter, int& nesting)
        : lock(mutex), sequence(counter), depth(nesting)
    {
        if(depth++ == 0)
            sequence.fetch_add(1);
    }
    ~ControlTransaction()
    {
        if(--depth == 0)
            sequence.fetch_add(1);
    }

private:
    std::lock_guard<std::recursive_mutex> lock;
    std::atomic<uint64_t>& sequence;
    int& depth;
};
} // namespace didi_compensator::core
