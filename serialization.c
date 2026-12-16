#include "serialization.h"
#include <string.h>

void serialize_array(const uint8_t *arr, size_t n, char *out)
{
    size_t i;
    if (!arr || !out) return;
    for (i = 0; i < n; ++i)
        out[i] = arr[i] ? '1' : '0';
    out[n] = '\0';
}

bool deserialize_array(const char *str, uint8_t *arr, size_t n)
{
    size_t i;
    if (!str || !arr) return false;
    if (strlen(str) != n) return false;
    for (i = 0; i < n; ++i) {
        if (str[i] != '0' && str[i] != '1')
            return false;
    }
    for (i = 0; i < n; ++i)
        arr[i] = (uint8_t)(str[i] - '0');
    return true;
}
