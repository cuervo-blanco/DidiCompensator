#pragma once
#include <cmath>

namespace didi_compensator::processing {
inline auto smoothingForSamples(float amountAt128, int samples, double sampleRate) noexcept -> float
{
    return static_cast<float>(1.0 - std::pow(1.0 - amountAt128, samples * 48000.0 / (128.0 * sampleRate)));
}
} // namespace didi_compensator::processing
