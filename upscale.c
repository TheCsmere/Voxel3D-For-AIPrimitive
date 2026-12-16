#include "upscale.h"

bool is_valid_size(size_t size)
{
    return size == 16 || size == 32 || size == 64 || size == 128 || size == 256;
}

bool upscale_axis(const uint8_t *src, uint8_t *dst, size_t target_size)
{
    size_t k, i, j;
    if (!src || !dst) return false;
    if (!is_valid_size(target_size)) return false;

    k = target_size / GRID_SIZE;
    for (i = 0; i < GRID_SIZE; ++i) {
        uint8_t val = src[i] ? 1 : 0;
        for (j = 0; j < k; ++j)
            dst[i * k + j] = val;
    }
    return true;
}
