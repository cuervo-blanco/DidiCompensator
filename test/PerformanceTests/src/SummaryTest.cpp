#include "Summary.h"
#include <doctest/doctest.h>
#include <limits>

TEST_CASE("performance: nearest-rank tails and strict deadline misses")
{
    std::vector<double> samples(1000);
    std::iota(samples.begin(), samples.end(), 1.0);
    const auto s = performance::summarize(samples, 999);
    CHECK(s.mean == 500.5);
    CHECK(s.p99 == 990);
    CHECK(s.p999 == 999);
    CHECK(s.maximum == 1000);
    CHECK(s.misses == 1);
    CHECK(performance::summarize({0.5}, 0.5).misses == 0);
    CHECK(performance::summarize({0.5}, 1).p999 == 0.5);
}

TEST_CASE("performance: missing or invalid evidence cannot pass")
{
    CHECK_THROWS_AS(performance::summarize({}, 1), std::invalid_argument);
    CHECK_THROWS_AS(performance::summarize({-1}, 1), std::invalid_argument);
    CHECK_THROWS_AS(performance::summarize({1}, 0), std::invalid_argument);
    CHECK_THROWS_AS(performance::summarize({std::numeric_limits<double>::quiet_NaN()}, 1), std::invalid_argument);
}

TEST_CASE("performance: never discard a wall-clock miss as scheduler noise")
{
    using performance::classify;
    using performance::summarize;
    const auto comfortable = summarize({0.1, 0.5}, 1);
    const auto marginal = summarize({0.1, 0.8}, 1);
    const auto missed = summarize({0.1, 1.1}, 1);
    CHECK(classify(comfortable, comfortable, 1) == "measured_headroom");
    CHECK(classify(marginal, comfortable, 1) == "limited_headroom");
    CHECK(classify(missed, comfortable, 1) == "wall_overrun");
    CHECK(classify(missed, missed, 1) == "cpu_overrun");
}
