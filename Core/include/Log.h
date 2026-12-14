#pragma once
#include <cstdio>

#define PRISM_LOG(fmt, ...)                     \
    do {                                        \
        std::printf(fmt "\n", ##__VA_ARGS__);   \
        std::fflush(stdout);                    \
    } while (0)

#if defined(PRISM_ENABLE_SYSTEM_LOGS) && PRISM_ENABLE_SYSTEM_LOGS
#define PRISM_SYS_LOG(fmt, ...)                 \
    do {                                        \
        std::printf(fmt "\n", ##__VA_ARGS__);   \
        std::fflush(stdout);                    \
    } while (0)
#else
#define PRISM_SYS_LOG(fmt, ...) ((void)0)
#endif
