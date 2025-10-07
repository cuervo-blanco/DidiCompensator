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
    return OSAtomicCompareAndSwap32Barrier(oldValue, newValue, theValue);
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

static inline bool isPow2(uint32_t x)
{
    return x && ((x & (x - 1)) == 0);
}
static inline uint32_t nextPow2(uint32_t x)
{
    if(x <= 1) {
        return 1;
    }
    --x;
    x |= x >> 1;
    x |= x >> 2;
    x |= x >> 4;
    x |= x >> 8;
    x |= x >> 16;
    return x + 1;
}
static inline uint32_t ceilDiv(uint32_t a, uint32_t b)
{
    return (a + b - 1) / b;
}
static inline uint32_t roundUpToMultiple(uint32_t x, uint32_t m)
{
    return ceilDiv(x, m) * m;
}

uint32_t chooseRingSize_pow2Blocks(uint32_t need, uint32_t block);

static std::vector<float> scalarProduct(float scalar, const std::vector<float>& x)
{
    std::vector<float> result;

    for(size_t i = 0; i < x.size(); ++i) {
        result[i] = scalar * x[i];
    }

    return result;
}

static std::vector<float> diff(const std::vector<float>& x)
{
    std::vector<float> result;

    for(size_t i = 1; i < x.size(); ++i) {
        result[i - 1] = x[i] - x[i - 1];
    }

    return result;
}

static std::vector<int> signVector(const std::vector<float>& x)
{
    std::vector<int> result(x.size());

    for(size_t i = 0; i < x.size(); ++i) {
        if(x[i] > 0) {
            result[i] = 1;
        } else if(x[i] < 0) {
            result[i] = -1;
        } else {
            result[i] = 0;
        }
    }

    return result;
}

static std::vector<int> selectElementsFromIndices(const std::vector<int>& x, const std::vector<int>& indices)
{
    std::vector<int> result(x.size());
    for(int i : indices) {
        result.push_back(x[(size_t) i]);
    }
    return result;
}

static std::vector<float> selectElementsFromIndices(const std::vector<float>& x, const std::vector<int>& indices)
{
    std::vector<float> result(x.size());
    for(int i : indices) {
        result.push_back(x[(size_t) i]);
    }
    return result;
}

static std::vector<float> vectorElementsProduct(const std::vector<float>& a, const std::vector<float>& b)
{
    std::vector<float> result;

    for(size_t i = 0; i < a.size(); ++i) {
        result[i] = a[i] * b[i];
    }

    return result;
}

static std::vector<int> findIndicesLessThan(const std::vector<float>& values, float threshold)
{
    std::vector<int> result;
    for(size_t i = 0; i < values.size(); ++i) {
        if(values[i] < threshold) {
            result.push_back(static_cast<int>(i) + 1);
        }
    }
    return result;
}

} // namespace audio_plugin::core
