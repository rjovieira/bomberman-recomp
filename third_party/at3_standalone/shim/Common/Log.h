/* Stand-in for PPSSPP's logging: errors to stderr, the rest dropped. Not part
 * of the upstream decoder. */
#pragma once
#include <cstdio>
#define DEBUG_LOG(cat, ...) ((void)0)
#define INFO_LOG(cat, ...)  ((void)0)
#define WARN_LOG(cat, ...)  ((void)0)
#define ERROR_LOG(cat, ...) (std::fprintf(stderr, __VA_ARGS__), std::fputc('\n', stderr))
