#pragma once
#include <cstdio>

extern int g_failures;

#define CHECK(x) \
    do { \
        if (!(x)) { \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); \
            ++g_failures; \
        } \
    } while (0)
