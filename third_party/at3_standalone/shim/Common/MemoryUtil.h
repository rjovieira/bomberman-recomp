/* Stand-in for PPSSPP's aligned allocation. Not part of the upstream decoder. */
#pragma once
#include <stdlib.h>
#ifdef _WIN32
#include <malloc.h>
static inline void *AllocateAlignedMemory(size_t size, size_t align) { return _aligned_malloc(size ? size : 1, align); }
static inline void FreeAlignedMemory(void *p) { _aligned_free(p); }
#else
static inline void *AllocateAlignedMemory(size_t size, size_t align) {
    void *p = NULL;
    return posix_memalign(&p, align, size ? size : 1) == 0 ? p : NULL;
}
static inline void FreeAlignedMemory(void *p) { free(p); }
#endif
