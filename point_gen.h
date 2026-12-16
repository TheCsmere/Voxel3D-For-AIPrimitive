#ifndef POINT_GEN_H
#define POINT_GEN_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint16_t x, y, z;
} VoxelPoint;

typedef struct {
    VoxelPoint *points;
    size_t count;
    size_t capacity;
} PointList;

void point_list_init(PointList *list);
void point_list_free(PointList *list);
bool point_list_push(PointList *list, uint16_t x, uint16_t y, uint16_t z);

/* Декартово произведение X x Y x Z.
   x, y, z — массивы длины n (0/1). Результат добавляется в out. */
bool generate_points(const uint8_t *x, const uint8_t *y, const uint8_t *z,
                     size_t n, PointList *out);

#endif /* POINT_GEN_H */
