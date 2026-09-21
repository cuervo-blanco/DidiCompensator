
#include "DidiCompensator/core/Utils.h"

namespace didi_compensator::core {
auto chooseRingSize_pow2Blocks(uint32_t need, uint32_t block) -> uint32_t
{
    uint32_t blocksNeeded = ceilDiv(need, block);
    uint32_t blocksPow2 = nextPow2(blocksNeeded);
    return blocksPow2 * block;
}
} // namespace didi_compensator::core
