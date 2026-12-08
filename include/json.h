#ifndef JSON_H
#define JSON_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} JsonBuilder;

void jb_init(JsonBuilder *jb);
void jb_free(JsonBuilder *jb);
void jb_append_raw(JsonBuilder *jb, const char *str);
void jb_append_char(JsonBuilder *jb, char c);
void jb_append_string(JsonBuilder *jb, const char *str);
void jb_append_int(JsonBuilder *jb, int val);
void jb_append_double(JsonBuilder *jb, double val);
void jb_append_bool(JsonBuilder *jb, bool val);

/**
 * Minimal JSON string field extractor:
 * Searches `json` for `"<key>": "<value>"` and unescapes the string into `out_val`.
 */
bool json_extract_string(const char *json, const char *key, char *out_val, size_t out_size);

#endif /* JSON_H */
