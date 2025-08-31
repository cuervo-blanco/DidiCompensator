#pragma once
#include <atomic>
#include <cstdint>

class Clock
{
private:
    double sampleRate = 44100.0;
    int64_t elapsed = 0;
    int64_t target = 0;
    bool running = false;
    std::atomic<bool> done {false};

public:
    void prepare(double sr) noexcept
    {
        sampleRate = (sr > 0.0 ? sr : 44100.0);
        reset();
    }

    void start(double ms) noexcept
    {
        target = (int64_t) (ms * 0.001 * sampleRate + 0.5);
        elapsed = 0;
        done.store(false, std::memory_order_relaxed);
        running = (target > 0);
    }

    bool processBlockSamples(int numSamples) noexcept
    {
        if(! running || done.load(std::memory_order_relaxed)) {
            return false;
        }
        elapsed += (int64_t) numSamples;
        if(elapsed >= target) {
            done.store(true, std::memory_order_relaxed);
            running = false;
            return true;
        }
        return false;
    }

    bool isDone() const noexcept
    {
        return done.load(std::memory_order_relaxed);
    }

    void reset() noexcept
    {
        running = false;
        done.store(false, std::memory_order_relaxed);
        elapsed = target = 0;
    }
};
