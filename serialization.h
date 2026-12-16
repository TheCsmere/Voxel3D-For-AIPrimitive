#ifndef SERIALIZATION_H
#define SERIALIZATION_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* serialize_array: массив 0/1 -> строка из '0'/'1'.
   out должен вмещать n + 1 байт (включая '\0'). */
void serialize_array(const uint8_t *arr, size_t n, char *out);

/* deserialize_array: строка '0'/'1' -> массив 0/1.
   Возвращает false, если строка невалидна. */
bool deserialize_array(const char *str, uint8_t *arr, size_t n);

#endif /* SERIALIZATION_H */
