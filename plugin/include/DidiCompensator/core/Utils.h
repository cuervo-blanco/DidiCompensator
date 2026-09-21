#pragma once

#include <bit>
#include <cstdint>

/**
* @brief Computes ⌈log₂(x)⌉ (the exponent of the smallest power of two ≥ x).
**/
namespace didi_compensator::core {
inline auto log2Ceil(uint32_t x) -> uint32_t
{
    if(x <= 1) {
        return 0;
    }
    return 32u - static_cast<uint32_t>(std::countl_zero(x - 1));
}

/**
* @brief Returns the smallest power of two ≥ x.
**/
inline auto nextPowerOfTwo(uint32_t x) -> uint32_t
{
    if(x == 0) {
        return 1;
    }
    if(x > 0x80000000u) { // would overflow
        return 0;
    }
    return 1u << log2Ceil(x);
}

static inline auto isPow2(uint32_t x) -> bool
{
    return x && ((x & (x - 1)) == 0);
}
static inline auto nextPow2(uint32_t x) -> uint32_t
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
static inline auto ceilDiv(uint32_t a, uint32_t b) -> uint32_t
{
    return (a + b - 1) / b;
}
static inline auto roundUpToMultiple(uint32_t x, uint32_t m) -> uint32_t
{
    return ceilDiv(x, m) * m;
}

auto chooseRingSize_pow2Blocks(uint32_t need, uint32_t block) -> uint32_t;
} // namespace didi_compensator::core
