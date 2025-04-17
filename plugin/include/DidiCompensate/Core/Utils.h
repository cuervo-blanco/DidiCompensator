#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

namespace audio_plugin::core {
inline bool atomicCompareAndSwap(int32_t oldValue, int32_t newValue, volatile int32_t* theValue) {
#if TARGET_OS_WIN32
    long lRetVal = InterlockedCompareExchange((volatile long*) theValue, newValue, oldValue);
    return (oldValue == lRetVal);
#else
    return OSAtomicCompareAndSwap32Barrier(oldValue, newValue, (volatile int32_t*) theValue);
#endif
}

inline uint32_t countLeadingZeroes(uint32_t arg) {
#if defined(__GNUC__) || defined(__llvm___)
    #if(TARGET_CPU_X86 || TARGET_CPU_X86_64)
    if(arg == 0)
        return 32;
    #endif // TARGET_CPU_X86 || TARGET_CPU_X86_64
    return __builtin_clz(arg);
#elif TARGET_OS_WIN32
    uint32_t tmp;
    __asm {
        bsr eax, arg
        mov ecx, 63
        cmovz eax, ecx
        xor eax, 31
        mov tmp, eax // this moves the result in tmp to return.
    }
    return tmp;
#else
    #error "Unsupported architecture"
#endif // defined(__GNUC__)
}

inline uint32_t log2Ceil(uint32_t x) {
    return 32 - countLeadingZeroes(x - 1);
}

inline uint32_t nextPowerOfTwo(uint32_t x) {
    return 1 << log2Ceil(x);
}

} // namespace audio_plugin::core
