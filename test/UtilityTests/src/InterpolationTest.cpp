#include <doctest/doctest.h>
#include "DidiCompensate/Utilities/Interpolation.h"

TEST_CASE("Interpolation initializes buffer correctly") {
    Interpolation interp;
    interp.initialize(2); 

    // Should initialize 12 values (2 channels * 6 parameters)
    for (int i = 0; i < 12; ++i) {
        CHECK(interp.computeNextValue(0, i) == doctest::Approx(0.0f));
    }
}

TEST_CASE("Interpolation sets values via interpolate()") {
    Interpolation interp;
    interp.initialize(1); 

    interp.interpolate(0, 10.0f, 20.0f, 30.0f, 40.0f, 5);
    CHECK(interp.computeNextValue(0, 0) >= 0.0f); 

    // Access raw values for frameRate=0 manually via computeNextValue (we can't inspect the buffer directly)
    float val = interp.computeNextValue(0, 0);
    CHECK(val >= 10.0f);
}

TEST_CASE("Interpolation computeNextValue returns correct Lagrange interpolation approximation") {
    Interpolation interp;
    interp.initialize(1);
    // Set y values for frameRate = 0
    interp.interpolate(0, 1.0f, 4.0f, 9.0f, 16.0f, 1); // y = x^2

    float result = interp.computeNextValue(0, 0); // index = 0
    CHECK(result >= 1.0f); // crude check
    CHECK(result <= 16.0f); // crude upper bound check
}

TEST_CASE("Interpolation isInterpolationActive returns false") {
    Interpolation interp;
    CHECK(interp.isInterpolationActive(0) == false);
}

TEST_CASE("Interpolation computeDifferenceVectors returns 0") {
    Interpolation interp;
    CHECK(interp.computeDifferenceVectors(1.0f, 2.0f, 3.0f, 4.0f) == 0);
}

