#define _CRT_SECURE_NO_WARNINGS
#include "http_client.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "winhttp.lib")

/* ------------------------------------------------------------------ */
/* Вспомогательные функции: экранирование и разбор JSON-строк          */
/* ------------------------------------------------------------------ */

static char *json_escape_alloc(const char *s)
{
    size_t len = strlen(s);
    char *out = (char *)malloc(len * 6 + 1);
    size_t o = 0, i;

    if (!out) return NULL;
    for (i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
        case '"':  out[o++] = '\\'; out[o++] = '"';  break;
        case '\\': out[o++] = '\\'; out[o++] = '\\'; break;
        case '\b': out[o++] = '\\'; out[o++] = 'b';  break;
        case '\f': out[o++] = '\\'; out[o++] = 'f';  break;
        case '\n': out[o++] = '\\'; out[o++] = 'n';  break;
        case '\r': out[o++] = '\\'; out[o++] = 'r';  break;
        case '\t': out[o++] = '\\'; out[o++] = 't';  break;
        default:
            if (c < 0x20) {
                o += (size_t)snprintf(out + o, 7, "\\u%04x", (unsigned)c);
            } else {
                out[o++] = (char)c;
            }
            break;
        }
    }
    out[o] = '\0';
    return out;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static const char *skip_ws(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
        ++p;
    return p;
}

/* Разбор JSON-строки, *pp указывает на открывающую кавычку.
   Результат — malloc-строка в UTF-8. */
static bool parse_json_string(const char **pp, char **out)
{
    const char *p = *pp;
    size_t cap = 256, len = 0;
    char *buf;

    if (*p != '"') return false;
    ++p;

    buf = (char *)malloc(cap);
    if (!buf) return false;

    while (*p && *p != '"') {
        char tmp[4];
        size_t tlen = 0;
        unsigned char c = (unsigned char)*p++;

        if (c == '\\') {
            char e = *p++;
            switch (e) {
            case '"':  tmp[0] = '"';  tlen = 1; break;
            case '\\': tmp[0] = '\\'; tlen = 1; break;
            case '/':  tmp[0] = '/';  tlen = 1; break;
            case 'b':  tmp[0] = '\b'; tlen = 1; break;
            case 'f':  tmp[0] = '\f'; tlen = 1; break;
            case 'n':  tmp[0] = '\n'; tlen = 1; break;
            case 'r':  tmp[0] = '\r'; tlen = 1; break;
            case 't':  tmp[0] = '\t'; tlen = 1; break;
            case 'u': {
                unsigned cp = 0;
                int i;
                for (i = 0; i < 4; ++i) {
                    int h = hexval(*p);
                    if (h < 0) { free(buf); return false; }
                    cp = (cp << 4) | (unsigned)h;
                    ++p;
                }
                if (cp < 0x80) {
                    tmp[0] = (char)cp; tlen = 1;
                } else if (cp < 0x800) {
                    tmp[0] = (char)(0xC0 | (cp >> 6));
                    tmp[1] = (char)(0x80 | (cp & 0x3F));
                    tlen = 2;
                } else {
                    tmp[0] = (char)(0xE0 | (cp >> 12));
                    tmp[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
                    tmp[2] = (char)(0x80 | (cp & 0x3F));
                    tlen = 3;
                }
                break;
            }
            default:
                free(buf);
                return false;
            }
        } else {
            tmp[0] = (char)c;
            tlen = 1;
        }

        if (len + tlen + 1 > cap) {
            char *nb;
            while (len + tlen + 1 > cap) cap *= 2;
            nb = (char *)realloc(buf, cap);
            if (!nb) { free(buf); return false; }
            buf = nb;
        }
        memcpy(buf + len, tmp, tlen);
        len += tlen;
    }

    if (*p != '"') { free(buf); return false; }
    buf[len] = '\0';
    *out = buf;
    *pp = p + 1;
    return true;
}

/* Находит "content" : "..." в теле ответа и возвращает значение */
static char *extract_content(const char *body)
{
    const char *p = body;
    const char *key = "\"content\"";

    while ((p = strstr(p, key)) != NULL) {
        const char *q = skip_ws(p + strlen(key));
        if (*q == ':') {
            q = skip_ws(q + 1);
            if (*q == '"') {
                char *res = NULL;
                if (parse_json_string(&q, &res))
                    return res;
            }
        }
        p += strlen(key);
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* WinHTTP                                                             */
/* ------------------------------------------------------------------ */

static wchar_t *to_wide(const char *s)
{
    int need = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w;
    if (need <= 0) return NULL;
    w = (wchar_t *)malloc((size_t)need * sizeof(wchar_t));
    if (!w) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, need);
    return w;
}

static bool read_all(HINTERNET request, char **out, size_t *out_len)
{
    size_t cap = 4096, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) return false;

    for (;;) {
        char chunk[8192];
        DWORD got = 0;

        if (!WinHttpReadData(request, chunk, (DWORD)sizeof(chunk), &got)) {
            free(buf);
            return false;
        }
        if (got == 0) break;

        if (len + got + 1 > cap) {
            while (len + got + 1 > cap) cap *= 2;
            {
                char *nb = (char *)realloc(buf, cap);
                if (!nb) { free(buf); return false; }
                buf = nb;
            }
        }
        memcpy(buf + len, chunk, got);
        len += got;
    }

    buf[len] = '\0';
    *out = buf;
    if (out_len) *out_len = len;
    return true;
}

static char *build_request_body(const char *model, const char *prompt)
{
    static const char *fmt =
        "{\"model\":\"%s\",\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}],"
        "\"temperature\":0.7}";
    char *em = json_escape_alloc(model);
    char *ep = json_escape_alloc(prompt);
    char *body;
    int need;

    if (!em || !ep) {
        free(em);
        free(ep);
        return NULL;
    }

    need = snprintf(NULL, 0, fmt, em, ep);
    if (need < 0) {
        free(em);
        free(ep);
        return NULL;
    }
    body = (char *)malloc((size_t)need + 1);
    if (body)
        snprintf(body, (size_t)need + 1, fmt, em, ep);

    free(em);
    free(ep);
    return body;
}

bool http_chat_completion(const HttpRequest *req, char **out_text,
                          char *err, size_t err_size)
{
    bool result = false;
    wchar_t *wurl = NULL;
    wchar_t *wkey = NULL;
    wchar_t *headers = NULL;
    char *body = NULL;
    char *response = NULL;
    size_t response_len = 0;

    HINTERNET session = NULL;
    HINTERNET connect = NULL;
    HINTERNET request = NULL;

    wchar_t host[256];
    wchar_t path[2048];
    URL_COMPONENTS uc;

    if (!req || !req->url || !req->api_key || !req->model || !req->prompt || !out_text) {
        if (err && err_size) snprintf(err, err_size, "invalid HTTP request arguments");
        return false;
    }
    *out_text = NULL;

    wurl = to_wide(req->url);
    wkey = to_wide(req->api_key);
    if (!wurl || !wkey) {
        if (err && err_size) snprintf(err, err_size, "out of memory");
        goto cleanup;
    }

    ZeroMemory(&uc, sizeof(uc));
    ZeroMemory(host, sizeof(host));
    ZeroMemory(path, sizeof(path));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = (DWORD)(sizeof(host) / sizeof(host[0]) - 1);
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = (DWORD)(sizeof(path) / sizeof(path[0]) - 1);

    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
        if (err && err_size) snprintf(err, err_size, "invalid URL: %s", req->url);
        goto cleanup;
    }
    host[uc.dwHostNameLength] = L'\0';
    path[uc.dwUrlPathLength] = L'\0';

    session = WinHttpOpen(L"Voxel3D/1.0",
                          WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                          WINHTTP_NO_PROXY_NAME,
                          WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        if (err && err_size) snprintf(err, err_size, "WinHttpOpen failed (%lu)", GetLastError());
        goto cleanup;
    }
    WinHttpSetTimeouts(session, 10000, 15000, 60000, 120000);

    connect = WinHttpConnect(session, host, uc.nPort, 0);
    if (!connect) {
        if (err && err_size) snprintf(err, err_size, "WinHttpConnect failed (%lu)", GetLastError());
        goto cleanup;
    }

    request = WinHttpOpenRequest(connect, L"POST", path, NULL,
                                 WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES,
                                 (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0);
    if (!request) {
        if (err && err_size) snprintf(err, err_size, "WinHttpOpenRequest failed (%lu)", GetLastError());
        goto cleanup;
    }

    headers = (wchar_t *)malloc((wcslen(wkey) + 128) * sizeof(wchar_t));
    if (!headers) {
        if (err && err_size) snprintf(err, err_size, "out of memory");
        goto cleanup;
    }
    swprintf(headers, wcslen(wkey) + 128,
             L"Content-Type: application/json\r\nAuthorization: Bearer %s\r\n", wkey);

    body = build_request_body(req->model, req->prompt);
    if (!body) {
        if (err && err_size) snprintf(err, err_size, "failed to build request body");
        goto cleanup;
    }

    if (!WinHttpSendRequest(request, headers, (DWORD)-1L,
                            (LPVOID)body, (DWORD)strlen(body),
                            (DWORD)strlen(body), 0)) {
        if (err && err_size) snprintf(err, err_size, "WinHttpSendRequest failed (%lu)", GetLastError());
        goto cleanup;
    }

    if (!WinHttpReceiveResponse(request, NULL)) {
        if (err && err_size) snprintf(err, err_size, "WinHttpReceiveResponse failed (%lu)", GetLastError());
        goto cleanup;
    }

    {
        DWORD status = 0;
        DWORD status_size = sizeof(status);
        if (!WinHttpQueryHeaders(request,
                                 WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX,
                                 &status, &status_size, WINHTTP_NO_HEADER_INDEX)) {
            if (err && err_size) snprintf(err, err_size, "failed to query HTTP status");
            goto cleanup;
        }

        if (!read_all(request, &response, &response_len)) {
            if (err && err_size) snprintf(err, err_size, "failed to read HTTP response");
            goto cleanup;
        }

        if (status < 200 || status >= 300) {
            if (err && err_size) {
                snprintf(err, err_size, "HTTP %lu: %.400s", (unsigned long)status, response);
            }
            goto cleanup;
        }
    }

    {
        char *content = extract_content(response);
        if (!content) {
            if (err && err_size) {
                snprintf(err, err_size, "no 'content' field in API response: %.300s", response);
            }
            goto cleanup;
        }
        *out_text = content;
        result = true;
    }

cleanup:
    if (request) WinHttpCloseHandle(request);
    if (connect) WinHttpCloseHandle(connect);
    if (session) WinHttpCloseHandle(session);
    free(response);
    free(body);
    free(headers);
    free(wkey);
    free(wurl);
    return result;
}
