#pragma once

// JUCE 8.0.x relies on std::alignment_of_v in headers that don't
// consistently include <type_traits> under Apple Clang C++23 builds.
#include <type_traits>
