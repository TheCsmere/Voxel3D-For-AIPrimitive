#include "point_gen.h"
#include <stdlib.h>

void point_list_init(PointList *list)
{
    if (!list) return;
    list->points = NULL;
    list->count = 0;
    list->capacity = 0;
}

void point_list_free(PointList *list)
{
    if (!list) return;
    free(list->points);
    list->points = NULL;
    list->count = 0;
    list->capacity = 0;
}

bool point_list_push(PointList *list, uint16_t x, uint16_t y, uint16_t z)
{
    if (!list) return false;
    if (list->count == list->capacity) {
        size_t new_cap = list->capacity ? list->capacity * 2 : 4096;
        VoxelPoint *np = (VoxelPoint *)realloc(list->points, new_cap * sizeof(VoxelPoint));
        if (!np) return false;
        list->points = np;
        list->capacity = new_cap;
    }
    list->points[list->count].x = x;
    list->points[list->count].y = y;
    list->points[list->count].z = z;
    list->count++;
    return true;
}

bool generate_points(const uint8_t *x, const uint8_t *y, const uint8_t *z,
                     size_t n, PointList *out)
{
    size_t ix, iy, iz;
    if (!x || !y || !z || !out) return false;

    for (ix = 0; ix < n; ++ix) {
        if (!x[ix]) continue;
        for (iy = 0; iy < n; ++iy) {
            if (!y[iy]) continue;
            for (iz = 0; iz < n; ++iz) {
                if (!z[iz]) continue;
                if (!point_list_push(out, (uint16_t)ix, (uint16_t)iy, (uint16_t)iz))
                    return false;
            }
        }
    }
    return true;
}
