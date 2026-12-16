#ifndef UPSCALE_H
#define UPSCALE_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "voxel_data.h"

/* Апскейл массива длины GRID_SIZE (16) до target_size (16/32/64/128/256).
   k = target_size / GRID_SIZE; X'[i*k .. i*k+k-1] = X[i].
   dst должен иметь размер target_size. */
bool upscale_axis(const uint8_t *src, uint8_t *dst, size_t target_size);

/* Проверка допустимого размера апскейла */
bool is_valid_size(size_t size);

#endif /* UPSCALE_H */
