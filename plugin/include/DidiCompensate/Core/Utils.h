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
    if(x <= 1)
        return 1;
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

static void scalarProduct(float scalar, std::vector<float> in, std::vector<float>& out)
{
    out = std::vector<float>(in.size());

    for(size_t i = 0; i < in.size(); ++i) {
        out[i] = scalar * in[i];
    }
}

static void diff(std::vector<float> x, std::vector<float>& y)
{
    y = std::vector<float>(x.size() - 1);

    for(size_t i = 1; i < x.size(); ++i) {
        y[i - 1] = x[i] - x[i - 1];
    }
}

static void signVector(std::vector<float> x, std::vector<int>& y)
{
    y = std::vector<int>(x.size());

    for(size_t i = 0; i < x.size(); ++i) {
        if(x[i] > 0) {
            y[i] = 1;
        } else if(x[i] < 0) {
            y[i] = -1;
        } else {
            y[i] = 0;
        }
    }
}

static void selectElementsFromIndices(std::vector<int> x, const std::vector<int>& indices, std::vector<int>& y)
{
    for(int i : indices) {
        y.push_back(x[(size_t) i]);
    }
}

static void selectElementsFromIndices(std::vector<float> x, const std::vector<int>& indices, std::vector<float>& y)
{
    for(int i : indices) {
        y.push_back(x[(size_t) i]);
    }
}

static void vectorElementsProduct(std::vector<float> a, std::vector<float> b, std::vector<float>& y)
{
    y = std::vector<float>(a.size());

    for(size_t i = 0; i < a.size(); ++i) {
        y[i] = a[i] * b[i];
    }
}

static void findIndicesLessThan(std::vector<float> x, float sel, std::vector<int>& indices)
{
    for(size_t i = 0; i < x.size(); ++i) {
        if(x[i] < sel) {
            indices.push_back((int) i + 1);
        }
    }
}

} // namespace audio_plugin::core
