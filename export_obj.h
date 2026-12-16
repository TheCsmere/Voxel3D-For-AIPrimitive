#ifndef EXPORT_OBJ_H
#define EXPORT_OBJ_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "point_gen.h"

/* Экспорт point cloud: каждая точка -> строка "v x y z", без граней */
bool export_obj_points(const char *path, const PointList *list);

/* Экспорт цельного объекта (mesh) из массивов X/Y/Z:
   заполненные воксели превращаются в поверхность — генерируются только
   грани на границе с пустым пространством, вершины общие (склеенные).
   x, y, z — массивы длины n (0/1).
   Если out_vertices/out_faces не NULL, в них записывается статистика. */
bool export_obj_mesh(const char *path,
                     const uint8_t *x, const uint8_t *y, const uint8_t *z,
                     size_t n,
                     size_t *out_vertices, size_t *out_faces);

/* Экспорт mesh по массиву заполненности:
   occupied[x + n * (y + n * z)] != 0 — воксель заполнен. */
bool export_obj_mesh_grid(const char *path, const uint8_t *occupied, size_t n,
                          size_t *out_vertices, size_t *out_faces);

#endif /* EXPORT_OBJ_H */
