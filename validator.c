#include "validator.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>

bool validate_bits(const char *s, size_t expected_len)
{
    size_t i;
    if (!s) return false;
    if (strlen(s) != expected_len) return false;
    for (i = 0; i < expected_len; ++i) {
        if (s[i] != '0' && s[i] != '1')
            return false;
    }
    return true;
}

/* Убирает пробельные символы с начала и конца [begin, end).
   Возвращает длину результата, begin сдвигается вперёд. */
static size_t trim_range(const char **begin, const char *end)
{
    const char *b = *begin;
    while (b < end && isspace((unsigned char)*b)) ++b;
    while (end > b && isspace((unsigned char)end[-1])) --end;
    *begin = b;
    return (size_t)(end - b);
}

static bool extract_labeled(const char *text, char label,
                            char *out, size_t out_size)
{
    const char *p = text;
    while (*p) {
        const char *line_end = strchr(p, '\n');
        const char *b = p;
        size_t len;
        if (!line_end) line_end = p + strlen(p);

        len = trim_range(&b, line_end);
        if (len >= 2 && b[0] == label && b[1] == ':') {
            const char *val = b + 2;
            size_t val_len;
            const char *val_end = b + len;
            val_len = trim_range(&val, val_end);
            if (val_len >= out_size) return false;
            memcpy(out, val, val_len);
            out[val_len] = '\0';
            return true;
        }

        if (!*line_end) break;
        p = line_end + 1;
    }
    return false;
}

bool parse_ai_response(const char *text,
                       size_t expected_len,
                       char *out_x, char *out_y, char *out_z,
                       char *err, size_t err_size)
{
    if (!text) {
        if (err && err_size) snprintf(err, err_size, "empty response");
        return false;
    }

    if (!extract_labeled(text, 'X', out_x, expected_len + 1)) {
        if (err && err_size) snprintf(err, err_size, "missing or malformed 'X:' line");
        return false;
    }
    if (!extract_labeled(text, 'Y', out_y, expected_len + 1)) {
        if (err && err_size) snprintf(err, err_size, "missing or malformed 'Y:' line");
        return false;
    }
    if (!extract_labeled(text, 'Z', out_z, expected_len + 1)) {
        if (err && err_size) snprintf(err, err_size, "missing or malformed 'Z:' line");
        return false;
    }

    if (!validate_bits(out_x, expected_len)) {
        if (err && err_size) snprintf(err, err_size,
            "invalid X array: expected %zu chars of '0'/'1'", expected_len);
        return false;
    }
    if (!validate_bits(out_y, expected_len)) {
        if (err && err_size) snprintf(err, err_size,
            "invalid Y array: expected %zu chars of '0'/'1'", expected_len);
        return false;
    }
    if (!validate_bits(out_z, expected_len)) {
        if (err && err_size) snprintf(err, err_size,
            "invalid Z array: expected %zu chars of '0'/'1'", expected_len);
        return false;
    }
    return true;
}
