#include "voxel_data.h"
#include <string.h>

void voxel_init(VoxelData *data)
{
    if (!data) return;
    memset(data, 0, sizeof(*data));
}

uint8_t *voxel_axis(VoxelData *data, int axis)
{
    switch (axis) {
    case 0: return data->x;
    case 1: return data->y;
    case 2: return data->z;
    default: return NULL;
    }
}

const uint8_t *voxel_axis_const(const VoxelData *data, int axis)
{
    switch (axis) {
    case 0: return data->x;
    case 1: return data->y;
    case 2: return data->z;
    default: return NULL;
    }
}

void voxel_set(VoxelData *data, int axis, int index, uint8_t value)
{
    uint8_t *arr;
    if (!data || index < 0 || index >= GRID_SIZE) return;
    arr = voxel_axis(data, axis);
    if (arr) arr[index] = value ? 1 : 0;
}

uint8_t voxel_get(const VoxelData *data, int axis, int index)
{
    const uint8_t *arr;
    if (!data || index < 0 || index >= GRID_SIZE) return 0;
    arr = voxel_axis_const(data, axis);
    return arr ? arr[index] : 0;
}

bool voxel_is_filled(const VoxelData *data, int x, int y, int z)
{
    if (!data) return false;
    if (x < 0 || x >= GRID_SIZE || y < 0 || y >= GRID_SIZE || z < 0 || z >= GRID_SIZE)
        return false;
    return data->x[x] && data->y[y] && data->z[z];
}
