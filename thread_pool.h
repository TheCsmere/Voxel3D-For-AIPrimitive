#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <stdbool.h>

/* Пул потоков: 3 активных (X, Y, Z) + 1 резервный.
   Задача выполняется параллельно тремя потоками; после завершения всех
   трёх — барьер — управление возвращается вызывающему. */
typedef void (*AxisTaskFn)(void *ctx, int axis);

typedef struct VoxelPool VoxelPool;

VoxelPool *pool_create(void);
void       pool_destroy(VoxelPool *pool);

/* Выполнить fn(ctx, 0..2) в трёх потоках и дождаться барьера.
   Возвращает false, если пул не создан. */
bool pool_execute(VoxelPool *pool, AxisTaskFn fn, void *ctx);

#endif /* THREAD_POOL_H */
