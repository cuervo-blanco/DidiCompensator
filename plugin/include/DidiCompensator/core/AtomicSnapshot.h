#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace didi_compensator::core {

// One publisher, any number of readers. Every payload access is atomic, unlike
// a seqlock over ordinary memory. Readers never make the publisher wait.
template <typename T>
class AtomicSnapshot
{
    static_assert(std::is_trivially_copyable_v<T>);
    static_assert(std::atomic<uint32_t>::is_always_lock_free);
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    static constexpr auto wordCount = (sizeof(T) + sizeof(uint32_t) - 1) / sizeof(uint32_t);

public:
    AtomicSnapshot()
    {
        publish(T {});
    }

    void publish(const T& value) noexcept
    {
        std::array<uint32_t, wordCount> copy {};
        std::memcpy(copy.data(), &value, sizeof(T));
        sequence.fetch_add(1);
        for(size_t i = 0; i < wordCount; ++i)
            words[i].store(copy[i]);
        sequence.fetch_add(1);
    }

    // On contention retain the caller's previous coherent value. No allocation,
    // mutex, or retry loop with an unbounded audio-thread execution time.
    [[nodiscard]] auto tryRead(T& destination) const noexcept -> bool
    {
        for(int attempt = 0; attempt < 3; ++attempt) {
            const auto before = sequence.load();
            if((before & 1u) != 0)
                continue;
            std::array<uint32_t, wordCount> copy {};
            for(size_t i = 0; i < wordCount; ++i)
                copy[i] = words[i].load();
            if(sequence.load() == before) {
                std::memcpy(&destination, copy.data(), sizeof(T));
                return true;
            }
        }
        return false;
    }

private:
    std::atomic<uint64_t> sequence {0};
    std::array<std::atomic<uint32_t>, wordCount> words {};
};

} // namespace didi_compensator::core
