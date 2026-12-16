#include "thread_pool.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>

#define ACTIVE_THREADS 3
#define RESERVED_THREAD 3
#define TOTAL_THREADS 4

typedef struct {
    VoxelPool *pool;
    int index;
} WorkerArg;

struct VoxelPool {
    CRITICAL_SECTION cs;
    CONDITION_VARIABLE cv_start;
    CONDITION_VARIABLE cv_done;

    AxisTaskFn fn;
    void *ctx;

    unsigned generation;
    int completed;
    bool shutdown;

    HANDLE threads[TOTAL_THREADS];
    WorkerArg args[TOTAL_THREADS];
};

static DWORD WINAPI worker_proc(LPVOID param)
{
    WorkerArg *wa = (WorkerArg *)param;
    VoxelPool *p = wa->pool;
    int index = wa->index;
    unsigned seen_generation = 0;

    for (;;) {
        AxisTaskFn fn = NULL;
        void *ctx = NULL;

        EnterCriticalSection(&p->cs);

        while (!p->shutdown && p->generation == seen_generation)
            SleepConditionVariableCS(&p->cv_start, &p->cs, INFINITE);

        if (p->shutdown) {
            LeaveCriticalSection(&p->cs);
            break;
        }

        seen_generation = p->generation;
        fn = p->fn;
        ctx = p->ctx;

        LeaveCriticalSection(&p->cs);

        /* Резервный поток (index == 3) не участвует в активной работе,
           он просто просыпается и снова ждёт (задел на будущее). */
        if (index < ACTIVE_THREADS && fn != NULL)
            fn(ctx, index);

        EnterCriticalSection(&p->cs);
        if (index < ACTIVE_THREADS) {
            p->completed++;
            if (p->completed >= ACTIVE_THREADS)
                WakeAllConditionVariable(&p->cv_done);
        }
        LeaveCriticalSection(&p->cs);
    }

    return 0;
}

VoxelPool *pool_create(void)
{
    VoxelPool *p = (VoxelPool *)calloc(1, sizeof(*p));
    int i;
    if (!p) return NULL;

    InitializeCriticalSection(&p->cs);
    InitializeConditionVariable(&p->cv_start);
    InitializeConditionVariable(&p->cv_done);
    p->generation = 0;
    p->completed = 0;
    p->shutdown = false;

    for (i = 0; i < TOTAL_THREADS; ++i) {
        p->args[i].pool = p;
        p->args[i].index = i;
        p->threads[i] = CreateThread(NULL, 0, worker_proc, &p->args[i], 0, NULL);
        if (!p->threads[i]) {
            /* Завершаем уже созданные потоки */
            EnterCriticalSection(&p->cs);
            p->shutdown = true;
            WakeAllConditionVariable(&p->cv_start);
            LeaveCriticalSection(&p->cs);
            while (--i >= 0) {
                WaitForSingleObject(p->threads[i], INFINITE);
                CloseHandle(p->threads[i]);
            }
            DeleteCriticalSection(&p->cs);
            free(p);
            return NULL;
        }
    }
    return p;
}

void pool_destroy(VoxelPool *pool)
{
    int i;
    if (!pool) return;

    EnterCriticalSection(&pool->cs);
    pool->shutdown = true;
    WakeAllConditionVariable(&pool->cv_start);
    LeaveCriticalSection(&pool->cs);

    for (i = 0; i < TOTAL_THREADS; ++i) {
        WaitForSingleObject(pool->threads[i], INFINITE);
        CloseHandle(pool->threads[i]);
    }

    DeleteCriticalSection(&pool->cs);
    free(pool);
}

bool pool_execute(VoxelPool *pool, AxisTaskFn fn, void *ctx)
{
    if (!pool || !fn) return false;

    EnterCriticalSection(&pool->cs);
    pool->fn = fn;
    pool->ctx = ctx;
    pool->completed = 0;
    pool->generation++;
    WakeAllConditionVariable(&pool->cv_start);

    /* Барьер: ждём завершения всеми тремя активными потоками */
    while (pool->completed < ACTIVE_THREADS)
        SleepConditionVariableCS(&pool->cv_done, &pool->cs, INFINITE);

    pool->fn = NULL;
    pool->ctx = NULL;
    LeaveCriticalSection(&pool->cs);
    return true;
}
