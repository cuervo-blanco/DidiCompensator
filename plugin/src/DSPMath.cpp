namespace dsp_math {
inline uint32_t NextPowerOfTwo(uint32_t x) {
    return 1 << Log2Ceil(x);
}

// base 2 log of next power of two greater or equal to x
inline uint32_t Log2Ceil(uint32_t x) {
    return 32 - CountLeadingZeroes(x - 1);
}

inline uint32_t CountLeadingZeroes(uint32_t arg) {
    // GNUC / LLVM have a builtin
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

} // namespace dsp_math
