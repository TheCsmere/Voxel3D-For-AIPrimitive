#define _CRT_SECURE_NO_WARNINGS
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "upscale.h"

void config_print_usage(const char *exe_name)
{
    fprintf(stderr,
        "Usage: %s --url <url> --key <api-key> --model <model> --output <file.obj> [--size 16|32|64|128|256] [--mode mesh|points]\n"
        "       %s --preset <cube|plane|empty> --output <file.obj> [--size ...] [--mode ...]\n"
        "       %s --input <shape.txt> --output <file.obj> [--size ...] [--mode ...]\n",
        exe_name ? exe_name : "voxel3d",
        exe_name ? exe_name : "voxel3d",
        exe_name ? exe_name : "voxel3d");
}

bool config_parse(int argc, char **argv, Config *cfg, char *err, size_t err_size)
{
    int i;
    if (!cfg) return false;

    memset(cfg, 0, sizeof(*cfg));
    cfg->size = 16;
    cfg->mesh = true;

    for (i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        const char *val = NULL;
        bool has_value = false;

        /* Поддержка формы --key=value */
        const char *eq = strchr(arg, '=');
        char name[64];

        if (strncmp(arg, "--", 2) != 0) {
            snprintf(err, err_size, "unexpected argument: %s", arg);
            return false;
        }

        if (eq) {
            size_t nlen = (size_t)(eq - arg);
            if (nlen >= sizeof(name)) {
                snprintf(err, err_size, "unknown option: %.*s", (int)nlen, arg);
                return false;
            }
            memcpy(name, arg, nlen);
            name[nlen] = '\0';
            val = eq + 1;
            has_value = true;
        } else {
            if (strlen(arg) >= sizeof(name)) {
                snprintf(err, err_size, "unknown option: %s", arg);
                return false;
            }
            strcpy(name, arg);
        }

        if (!has_value) {
            if (i + 1 >= argc) {
                snprintf(err, err_size, "option %s requires a value", name);
                return false;
            }
            val = argv[++i];
        }

        if (strcmp(name, "--url") == 0) {
            cfg->url = val;
        } else if (strcmp(name, "--key") == 0) {
            cfg->api_key = val;
        } else if (strcmp(name, "--model") == 0) {
            cfg->model = val;
        } else if (strcmp(name, "--output") == 0) {
            cfg->output = val;
        } else if (strcmp(name, "--input") == 0) {
            cfg->input = val;
        } else if (strcmp(name, "--preset") == 0) {
            cfg->preset = val;
        } else if (strcmp(name, "--mode") == 0) {
            if (strcmp(val, "mesh") == 0) {
                cfg->mesh = true;
            } else if (strcmp(val, "points") == 0) {
                cfg->mesh = false;
            } else {
                snprintf(err, err_size,
                    "invalid --mode '%s' (allowed: mesh, points)", val);
                return false;
            }
        } else if (strcmp(name, "--size") == 0) {
            char *end = NULL;
            unsigned long v = strtoul(val, &end, 10);
            if (!val[0] || (end && *end != '\0') || !is_valid_size((size_t)v)) {
                snprintf(err, err_size,
                    "invalid --size '%s' (allowed: 16, 32, 64, 128, 256)", val);
                return false;
            }
            cfg->size = (size_t)v;
        } else {
            snprintf(err, err_size, "unknown option: %s", name);
            return false;
        }
    }

    if (!cfg->output) { snprintf(err, err_size, "missing required option --output"); return false; }

    if (cfg->input && cfg->preset) {
        snprintf(err, err_size, "--input and --preset cannot be used together");
        return false;
    }

    if (cfg->preset) {
        if (strcmp(cfg->preset, "cube") != 0 &&
            strcmp(cfg->preset, "plane") != 0 &&
            strcmp(cfg->preset, "empty") != 0) {
            snprintf(err, err_size,
                "invalid --preset '%s' (allowed: cube, plane, empty)", cfg->preset);
            return false;
        }
    } else if (cfg->input) {
        /* офлайн-режим: API не нужен */
    } else {
        if (!cfg->url)     { snprintf(err, err_size, "missing required option --url");     return false; }
        if (!cfg->api_key) { snprintf(err, err_size, "missing required option --key");     return false; }
        if (!cfg->model)   { snprintf(err, err_size, "missing required option --model");   return false; }
    }

    return true;
}
