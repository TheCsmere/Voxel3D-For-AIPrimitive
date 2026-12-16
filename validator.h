#ifndef VALIDATOR_H
#define VALIDATOR_H

#include <stddef.h>
#include <stdbool.h>

/* Проверка строки: только '0'/'1' и длина ровно expected_len */
bool validate_bits(const char *s, size_t expected_len);

/* Разбор ответа нейросети вида:
     X: 0101...
     Y: 0101...
     Z: 0101...
   Каждая строка проверяется validate_bits с длиной expected_len.
   При успехе в out_x/out_y/out_z записываются проверенные строки
   (буферы должны иметь размер expected_len + 1). */
bool parse_ai_response(const char *text,
                       size_t expected_len,
                       char *out_x, char *out_y, char *out_z,
                       char *err, size_t err_size);

#endif /* VALIDATOR_H */
