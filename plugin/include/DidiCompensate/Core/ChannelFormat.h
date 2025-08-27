#include <iostream>

namespace audio_plugin::core {
enum class ChannelFormat : uint8_t {
    mono = 1,
    stereo = 2,
    lcr = 3,
    quad = 4,
    surround50 = 5,
    surround51 = 6,
    surround70 = 7,
    surround71 = 8,
};
} // namespace audio_plugin::core
