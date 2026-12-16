#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>
#include <stdbool.h>

typedef struct {
    const char *url;
    const char *api_key;
    const char *model;
    const char *output;
    const char *input;   /* --input <файл>: готовый ответ X:/Y:/Z: без API */
    const char *preset;  /* --preset cube|plane|empty: встроенная фигура без API */
    bool        mesh;    /* --mode mesh (по умолчанию) | points */
    size_t      size;    /* 16/32/64/128/256, по умолчанию 16 */
} Config;

/* Парсинг аргументов командной строки.
   При ошибке возвращает false и заполняет err. */
bool config_parse(int argc, char **argv, Config *cfg, char *err, size_t err_size);
void config_print_usage(const char *exe_name);

#endif /* CONFIG_H */
