#pragma once

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace performance {
struct Summary {
    double mean {}, p99 {}, p999 {}, maximum {};
    size_t misses {};
};

inline auto summarize(std::vector<double> samples, double deadline) -> Summary
{
    if(samples.empty() || ! std::isfinite(deadline) || deadline <= 0
       || std::any_of(samples.begin(), samples.end(), [](double x) { return ! std::isfinite(x) || x < 0; }))
        throw std::invalid_argument("Invalid timing samples or deadline");
    std::sort(samples.begin(), samples.end());
    // Nearest-rank percentiles: include the tail even in small smoke-test runs.
    const auto percentile = [&](double p) {
        return samples[static_cast<size_t>(std::ceil(p * static_cast<double>(samples.size()))) - 1];
    };
    return {std::accumulate(samples.begin(), samples.end(), 0.0) / static_cast<double>(samples.size()),
            percentile(0.99),
            percentile(0.999),
            samples.back(),
            static_cast<size_t>(std::count_if(samples.begin(), samples.end(), [=](double x) { return x > deadline; }))};
}

inline auto classify(const Summary& wall, const Summary& cpu, double deadline) -> std::string_view
{
    if(cpu.misses != 0)
        return "cpu_overrun";
    if(wall.misses != 0)
        return "wall_overrun";
    if(wall.p999 > deadline * 0.7)
        return "limited_headroom";
    return "measured_headroom";
}
} // namespace performance
