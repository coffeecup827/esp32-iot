#pragma once

#include <cstdio>

#define ESP_LOGE(tag, format, ...) \
    do { \
        (void)(tag); \
        std::fprintf(stderr, format "\n" __VA_OPT__(,) __VA_ARGS__); \
    } while (0)
