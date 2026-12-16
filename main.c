#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "voxel_data.h"
#include "serialization.h"
#include "validator.h"
#include "http_client.h"
#include "thread_pool.h"
#include "point_gen.h"
#include "upscale.h"
#include "export_obj.h"

/* --- Задачи для потокового пула --- */

typedef struct {
    VoxelData *data;
    char *out[3];
} SerializeCtx;

static void serialize_task(void *ctx, int axis)
{
    SerializeCtx *c = (SerializeCtx *)ctx;
    serialize_array(voxel_axis(c->data, axis), GRID_SIZE, c->out[axis]);
}

typedef struct {
    VoxelData *data;
    const char *in[3];
    bool ok[3];
} DeserializeCtx;

static void deserialize_task(void *ctx, int axis)
{
    DeserializeCtx *c = (DeserializeCtx *)ctx;
    c->ok[axis] = deserialize_array(c->in[axis],
                                    voxel_axis(c->data, axis),
                                    GRID_SIZE);
}

/* --- Офлайн-режим: готовый ответ из файла или встроенный пресет --- */

static char *read_file_text(const char *path)
{
    FILE *f = fopen(path, "rb");
    long sz;
    char *buf;
    size_t got;

    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);

    buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = '\0';

    /* Пропустить UTF-8 BOM, если есть */
    if (got >= 3 &&
        (unsigned char)buf[0] == 0xEF &&
        (unsigned char)buf[1] == 0xBB &&
        (unsigned char)buf[2] == 0xBF) {
        memmove(buf, buf + 3, got - 2);
    }
    return buf;
}

static void build_preset_answer(const char *preset, char *out, size_t out_size)
{
    static const char *all1 = "1111111111111111";
    static const char *all0 = "0000000000000000";
    const char *x = all1, *y = all1, *z = all1;

    if (strcmp(preset, "plane") == 0) {
        z = "1000000000000000";
    } else if (strcmp(preset, "empty") == 0) {
        x = all0; y = all0; z = all0;
    }
    snprintf(out, out_size, "X: %s\nY: %s\nZ: %s", x, y, z);
}

int main(int argc, char **argv)
{
    Config cfg;
    char err[512] = {0};

    VoxelData data;
    VoxelPool *pool = NULL;
    char *answer = NULL;
    PointList points;
    int exit_code = 1;

    /* 1. Config */
    if (!config_parse(argc, argv, &cfg, err, sizeof(err))) {
        fprintf(stderr, "Error: %s\n", err);
        config_print_usage(argc > 0 ? argv[0] : NULL);
        return 1;
    }

    /* 2. Data: инициализация (все нули) */
    voxel_init(&data);
    point_list_init(&points);

    pool = pool_create();
    if (!pool) {
        fprintf(stderr, "Error: failed to create thread pool\n");
        return 1;
    }

    /* 3. Serialization (3 потока: X, Y, Z) */
    {
        char sx[GRID_SIZE + 1], sy[GRID_SIZE + 1], sz[GRID_SIZE + 1];
        SerializeCtx sctx;
        char prompt[64];

        sctx.data = &data;
        sctx.out[0] = sx;
        sctx.out[1] = sy;
        sctx.out[2] = sz;

        if (!pool_execute(pool, serialize_task, &sctx)) {
            fprintf(stderr, "Error: serialization task failed\n");
            goto cleanup;
        }

        /* 4. Источник ответа: пресет / файл / HTTP-клиент */
        if (cfg.preset) {
            char preset_text[128];
            printf("Offline mode: preset '%s'\n", cfg.preset);
            build_preset_answer(cfg.preset, preset_text, sizeof(preset_text));
            answer = (char *)malloc(strlen(preset_text) + 1);
            if (!answer) {
                fprintf(stderr, "Error: out of memory\n");
                goto cleanup;
            }
            strcpy(answer, preset_text);
        } else if (cfg.input) {
            printf("Offline mode: input file '%s'\n", cfg.input);
            answer = read_file_text(cfg.input);
            if (!answer) {
                fprintf(stderr, "Error: failed to read '%s'\n", cfg.input);
                goto cleanup;
            }
        } else {
            HttpRequest req;
            snprintf(prompt, sizeof(prompt), "X: %s\nY: %s\nZ: %s", sx, sy, sz);
            printf("Request:\n%s\n", prompt);

            req.url = cfg.url;
            req.api_key = cfg.api_key;
            req.model = cfg.model;
            req.prompt = prompt;

            if (!http_chat_completion(&req, &answer, err, sizeof(err))) {
                fprintf(stderr, "Error: HTTP request failed: %s\n", err);
                goto cleanup;
            }
        }

        printf("Source response:\n%s\n", answer);

        /* 5. Validator */
        {
            char rx[GRID_SIZE + 1], ry[GRID_SIZE + 1], rz[GRID_SIZE + 1];
            DeserializeCtx dctx;

            if (!parse_ai_response(answer, GRID_SIZE, rx, ry, rz, err, sizeof(err))) {
                fprintf(stderr, "Error: validation failed: %s\n", err);
                goto cleanup;
            }

            /* 6. Deserialization (3 потока параллельно + барьер) */
            dctx.data = &data;
            dctx.in[0] = rx;
            dctx.in[1] = ry;
            dctx.in[2] = rz;
            dctx.ok[0] = dctx.ok[1] = dctx.ok[2] = false;

            if (!pool_execute(pool, deserialize_task, &dctx)) {
                fprintf(stderr, "Error: deserialization task failed\n");
                goto cleanup;
            }
            if (!dctx.ok[0] || !dctx.ok[1] || !dctx.ok[2]) {
                fprintf(stderr, "Error: deserialization failed\n");
                goto cleanup;
            }
        }
    }

    /* 7-9. Upscaling, генерация и экспорт (.obj) */
    {
        const uint8_t *ax = data.x, *ay = data.y, *az = data.z;
        size_t grid = GRID_SIZE;
        uint8_t *ux = NULL, *uy = NULL, *uz = NULL;

        /* 8. Upscaling */
        if (cfg.size > GRID_SIZE) {
            ux = (uint8_t *)calloc(cfg.size, 1);
            uy = (uint8_t *)calloc(cfg.size, 1);
            uz = (uint8_t *)calloc(cfg.size, 1);

            if (!ux || !uy || !uz) {
                fprintf(stderr, "Error: out of memory during upscaling\n");
                free(ux); free(uy); free(uz);
                goto cleanup;
            }

            upscale_axis(data.x, ux, cfg.size);
            upscale_axis(data.y, uy, cfg.size);
            upscale_axis(data.z, uz, cfg.size);

            ax = ux; ay = uy; az = uz;
            grid = cfg.size;
            printf("Upscaled to %zux%zux%zu\n", grid, grid, grid);
        }

        if (cfg.mesh) {
            /* Цельный объект: поверхность с гранями и общими вершинами */
            size_t nv = 0, nf = 0;
            if (!export_obj_mesh(cfg.output, ax, ay, az, grid, &nv, &nf)) {
                fprintf(stderr, "Error: failed to write '%s'\n", cfg.output);
                free(ux); free(uy); free(uz);
                goto cleanup;
            }
            printf("Mesh (%zux%zux%zu): %zu vertices, %zu faces\n",
                   grid, grid, grid, nv, nf);
            printf("Exported mesh to %s\n", cfg.output);
        } else {
            /* Point cloud: каждая точка — отдельная вершина без граней */
            if (!generate_points(ax, ay, az, grid, &points)) {
                fprintf(stderr, "Error: failed to generate points\n");
                free(ux); free(uy); free(uz);
                goto cleanup;
            }
            printf("Generated points (%zux%zux%zu): %zu\n",
                   grid, grid, grid, points.count);
            if (!export_obj_points(cfg.output, &points)) {
                fprintf(stderr, "Error: failed to write '%s'\n", cfg.output);
                free(ux); free(uy); free(uz);
                goto cleanup;
            }
            printf("Exported %zu points to %s\n", points.count, cfg.output);
        }

        free(ux); free(uy); free(uz);
    }

    exit_code = 0;

cleanup:
    point_list_free(&points);
    free(answer);
    if (pool) pool_destroy(pool);
    return exit_code;
}
