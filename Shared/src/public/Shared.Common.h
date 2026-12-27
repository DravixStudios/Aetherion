#pragma once
#include <cstdint>
// TODO: Contemplate no-spdlog use case
#include <spdlog/spdlog.h>

/* OS Detection */
#if defined(_MSC_VER)
#define PLATFORM_WINDOWS 1
#else
#define PLATFORM_WINDOWS 0
#endif

#if defined(__APPLE__)
#define PLATFORM_APPLE 1
#else
#define PLATFORM_APPLE 0
#endif

#if defined(__linux__)
#define PLATFORM_LINUX 1
#else
#define PLATFORM_LINUX 0
#endif

#define CURRENT_PLATFORM(platform) ((platform) != 0)

/* Architecture detection */
#if defined(__x86_64__) || defined(_M_X64)
#define ARCH_X64 1
#else
#define ARCH_X64 0
#endif

#if defined(__i386__) || defined(_M_IX86) || defined(i386) || defined(__i386)
#define ARCH_X86 1
#else
#define ARCH_X86 0
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
#define ARCH_ARM64 1
#else
#define ARCH_ARM64 0
#endif

#if (defined(__arm__) || defined(_M_ARM)) && !ARCH_ARM64
#define ARCH_ARM32 1
#else
#define ARCH_ARM32 0
#endif

#if ARCH_ARM32 || ARCH_ARM64
#define ARCH_ARM 1
#else
#define ARCH_ARM 0
#endif

#if defined(__riscv)
#define ARCH_RISCV 1
#if __riscv_xlen == 64
#define ARCH_RISCV64 1
#define ARCH_RISCV32 0
#else
#define ARCH_RISCV64 0
#define ARCH_RISCV32 1
#endif // __riscv_xlen == 64
#else
#define ARCH_RISCV 0
#define ARCH_RISCV64 0
#define ARCH_RISCV32 0
#endif // __riscv

#define CURRENT_ARCH(arch) ((arch) != 0)

/* Bitness helpers */
#if ARCH_X64 || ARCH_ARM64 || ARCH_RISCV64
#define ARCH_64BIT 1
#define ARCH_32BIT 0
#elif ARCH_X86 || ARCH_ARM32 || ARCH_RISCV32
#define ARCH_64BIT 0
#define ARCH_32BIT 1
#else
#define ARCH_64BIT 0
#define ARCH_32BIT 0
#endif

#define MAYBE_UNUSED [[maybe_unused]]

#if IS_DEBUG_BUILD
 #if defined(_MSC_VER)
 #define DEBUG_BREAK() __debugbreak()
 #elif defined(__APPLE__)
 #define DEBUG_BREAK() __builtin_debugtrap();
 #elif defined(__linux__)
 #include <signal.h>
 #define DEBUG_BREAK() raise(SIGTRAP)
 #endif
#define FORCE_CRASH() (*reinterpret_cast<volatile int *>(0) = 0)

namespace DebugAssert {

    inline void Assert(
        const char* condition,
        const char* file,
        const uint32_t nLine,
        const bool bShouldBreak = false,
        const char* msg = nullptr
    ) {
        spdlog::error(
            "Assert failed: Condition: {}. File: {}:{}. Desc: {}",
            condition,
            file,
            nLine,
            msg ? msg : ""
        );

        if (bShouldBreak)
            DEBUG_BREAK();
    }

}

#define ASSERT(cond) \
        do { \
            if (!(cond)) { \
                DebugAssert::Assert(#cond, __FILE__, __LINE__, true); \
            } \
        } while (false)

#define ASSERT_DESC(cond, msg) \
        do { \
            if (!(cond)) { \
                DebugAssert::Assert(#cond, __FILE__, __LINE__, true, msg); \
            } \
        } while (false)
#else
#define ASSERT(cond) ((void)0)
#define ASSERT_DESC(cond, msg) ((void)0)
#define FORCE_CRASH() ((void)0)
#endif
