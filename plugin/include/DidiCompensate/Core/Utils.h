#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

namespace audio_plugin::core {
inline bool atomicCompareAndSwap(int32_t oldValue, int32_t newValue, volatile int32_t* theValue)
{
#if TARGET_OS_WIN32
    long lRetVal = InterlockedCompareExchange((volatile long*) theValue, newValue, oldValue);
    return (oldValue == lRetVal);
#else
    return OSAtomicCompareAndSwap32Barrier(oldValue, newValue, (volatile int32_t*) theValue);
#endif
}

/**
* @brief Computes ⌈log₂(x)⌉ (the exponent of the smallest power of two ≥ x).
**/
inline uint32_t log2Ceil(uint32_t x)
{
    if(x <= 1) {
        return 0;
    }
    return 32u - static_cast<uint32_t>(std::countl_zero(x - 1));
}

/**
* @brief Returns the smallest power of two ≥ x.
**/
inline uint32_t nextPowerOfTwo(uint32_t x)
{
    if(x == 0) {
        return 1;
    }
    if(x > 0x80000000u) { // would overflow
        return 0;
    }
    return 1u << log2Ceil(x);
}

} // namespace audio_plugin::core
