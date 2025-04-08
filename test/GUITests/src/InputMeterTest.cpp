#include <doctest/doctest.h>
#include "DidiCompensate/Visualizer.h"

TEST_CASE("InputLevelMeter - Level affects drawing") {
    InputLevelMeter meter;

    meter.setLevel(0.1f);
    meter.draw();

    CHECK(meter.isVisible() == false);
}
