
#include "DidiCompensate/core/Utils.h"

namespace audio_plugin::core {
uint32_t chooseRingSize_pow2Blocks(uint32_t need, uint32_t block)
{
    uint32_t blocksNeeded = ceilDiv(need, block);
    uint32_t blocksPow2 = nextPow2(blocksNeeded);
    return blocksPow2 * block;
}
} // namespace audio_plugin::core
