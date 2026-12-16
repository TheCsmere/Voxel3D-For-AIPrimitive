#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H

#include <stddef.h>
#include <stdbool.h>

typedef struct {
    const char *url;      /* URL OpenAI-совместимого API (chat/completions) */
    const char *api_key;  /* API-ключ */
    const char *model;    /* Имя модели */
    const char *prompt;   /* Текст запроса (X/Y/Z строки) */
} HttpRequest;

/* Отправляет POST-запрос, извлекает поле content из ответа.
   При успехе *out_text — malloc-строка (освобождает вызывающий).
   При ошибке возвращает false и заполняет err. */
bool http_chat_completion(const HttpRequest *req, char **out_text,
                          char *err, size_t err_size);

#endif /* HTTP_CLIENT_H */
