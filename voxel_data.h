#ifndef VOXEL_DATA_H
#define VOXEL_DATA_H

#include <stdint.h>
#include <stdbool.h>

#define GRID_SIZE 16
#define MAX_GRID_SIZE 256

/* Массив из 16 элементов, каждый — 0 или 1 */
typedef uint8_t coord_array_t[GRID_SIZE];

/* Основная структура — три массива координат */
typedef struct {
    coord_array_t x;
    coord_array_t y;
    coord_array_t z;
} VoxelData;

/* axis: 0 = X, 1 = Y, 2 = Z */
void         voxel_init(VoxelData *data);
uint8_t     *voxel_axis(VoxelData *data, int axis);
const uint8_t *voxel_axis_const(const VoxelData *data, int axis);
void         voxel_set(VoxelData *data, int axis, int index, uint8_t value);
uint8_t      voxel_get(const VoxelData *data, int axis, int index);
bool         voxel_is_filled(const VoxelData *data, int x, int y, int z);

#endif /* VOXEL_DATA_H */
