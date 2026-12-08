#include "json.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void jb_ensure(JsonBuilder *jb, size_t extra) {
    if (jb->len + extra + 1 <= jb->cap) return;
    size_t new_cap = jb->cap ? jb->cap * 2 : 1024;
    while (new_cap < jb->len + extra + 1) {
        new_cap *= 2;
    }
    char *grown = (char *)realloc(jb->data, new_cap);
    if (!grown) return;
    jb->data = grown;
    jb->cap = new_cap;
}

void jb_init(JsonBuilder *jb) {
    jb->cap = 4096;
    jb->len = 0;
    jb->data = (char *)malloc(jb->cap);
    if (jb->data) jb->data[0] = '\0';
}

void jb_free(JsonBuilder *jb) {
    free(jb->data);
    jb->data = NULL;
    jb->len = 0;
    jb->cap = 0;
}

void jb_append_raw(JsonBuilder *jb, const char *str) {
    if (!str) return;
    size_t slen = strlen(str);
    jb_ensure(jb, slen);
    if (!jb->data) return;
    memcpy(jb->data + jb->len, str, slen);
    jb->len += slen;
    jb->data[jb->len] = '\0';
}

void jb_append_char(JsonBuilder *jb, char c) {
    jb_ensure(jb, 1);
    if (!jb->data) return;
    jb->data[jb->len++] = c;
    jb->data[jb->len] = '\0';
}

void jb_append_string(JsonBuilder *jb, const char *str) {
    jb_append_char(jb, '"');
    if (str) {
        for (const unsigned char *p = (const unsigned char *)str; *p; p++) {
            switch (*p) {
                case '"':  jb_append_raw(jb, "\\\""); break;
                case '\\': jb_append_raw(jb, "\\\\"); break;
                case '\b': jb_append_raw(jb, "\\b"); break;
                case '\f': jb_append_raw(jb, "\\f"); break;
                case '\n': jb_append_raw(jb, "\\n"); break;
                case '\r': jb_append_raw(jb, "\\r"); break;
                case '\t': jb_append_raw(jb, "\\t"); break;
                default:
                    if (*p < 0x20) {
                        char esc[8];
                        snprintf(esc, sizeof(esc), "\\u%04x", *p);
                        jb_append_raw(jb, esc);
                    } else {
                        jb_append_char(jb, (char)*p);
                    }
                    break;
            }
        }
    }
    jb_append_char(jb, '"');
}

void jb_append_int(JsonBuilder *jb, int val) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", val);
    jb_append_raw(jb, buf);
}

void jb_append_double(JsonBuilder *jb, double val) {
    if (isnan(val) || isinf(val)) {
        jb_append_raw(jb, "null");
        return;
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "%.12g", val);
    jb_append_raw(jb, buf);
}

void jb_append_bool(JsonBuilder *jb, bool val) {
    jb_append_raw(jb, val ? "true" : "false");
}

bool json_extract_string(const char *json, const char *key, char *out_val, size_t out_size) {
    if (!json || !key || !out_val || out_size == 0) return false;

    char pattern[128];
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);

    const char *p = json;
    while ((p = strstr(p, pattern)) != NULL) {
        p += strlen(pattern);
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p != ':') continue;
        p++;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p != '"') return false;
        p++;

        size_t out_idx = 0;
        while (*p && *p != '"') {
            if (*p == '\\' && *(p + 1)) {
                p++;
                char decoded = *p;
                switch (*p) {
                    case '"':  decoded = '"'; break;
                    case '\\': decoded = '\\'; break;
                    case '/':  decoded = '/'; break;
                    case 'b':  decoded = '\b'; break;
                    case 'f':  decoded = '\f'; break;
                    case 'n':  decoded = '\n'; break;
                    case 'r':  decoded = '\r'; break;
                    case 't':  decoded = '\t'; break;
                    default:   decoded = *p; break;
                }
                if (out_idx + 1 < out_size) out_val[out_idx++] = decoded;
            } else {
                if (out_idx + 1 < out_size) out_val[out_idx++] = *p;
            }
            p++;
        }
        out_val[out_idx] = '\0';
        return (*p == '"');
    }

    return false;
}
