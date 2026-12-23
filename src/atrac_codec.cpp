// psprecomp's psp_atrac_codec on the ATRAC3/ATRAC3plus decoders in
// third_party/at3_standalone (LGPL 2.1+). The decoder writes planar floats;
// the firmware hands the game interleaved s16.
#include "at3_decoders.h"

extern "C" {
#include <psprecomp/hle.h>
}

#include <cmath>
#include <cstdlib>

namespace {

struct Dec {
    ATRAC3Context *at3 = nullptr;
    ATRAC3PContext *at3p = nullptr;
    int channels = 0;
};

void *open(uint32_t codec, uint32_t channels, uint32_t block, const uint8_t *extra, uint32_t extra_len) {
    Dec *d = new Dec;
    d->channels = (int)channels;
    int align = (int)block;
    if (codec == 0xFFFE) d->at3p = atrac3p_alloc((int)channels, &align);
    else if (codec == 0x0270) d->at3 = atrac3_alloc((int)channels, &align, extra, (int)extra_len);
    if (!d->at3 && !d->at3p) { delete d; return nullptr; }
    return d;
}

int decode(void *p, const uint8_t *frame, uint32_t len, int16_t *out) {
    Dec *d = static_cast<Dec *>(p);
    static float l[2048], r[2048];
    float *planes[2] = { l, r };
    int n = 0;
    const int used = d->at3p ? atrac3p_decode_frame(d->at3p, planes, &n, frame, (int)len)
                             : atrac3_decode_frame(d->at3, planes, &n, frame, (int)len);
    if (used < 0 || n <= 0 || n > 2048) return -1;
    for (int i = 0; i < n; i++)
        for (int c = 0; c < d->channels; c++) {
            const float v = planes[c][i] * 32768.0f;
            out[i * d->channels + c] = (int16_t)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : std::lrintf(v));
        }
    return 0;
}

void reset(void *p) {
    Dec *d = static_cast<Dec *>(p);
    if (d->at3p) atrac3p_flush_buffers(d->at3p);
    if (d->at3) atrac3_flush_buffers(d->at3);
}

void close(void *p) {
    Dec *d = static_cast<Dec *>(p);
    if (d->at3p) atrac3p_free(d->at3p);
    if (d->at3) atrac3_free(d->at3);
    delete d;
}

const psp_atrac_codec CODEC = { open, decode, reset, close };

}  // namespace

extern "C" const psp_atrac_codec *bomberman_atrac_codec(void) { return &CODEC; }
