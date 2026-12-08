#ifdef _WIN32
  #define _WIN32_WINNT 0x0601
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
  typedef SOCKET sock_t;
  #define INVALID_SOCK INVALID_SOCKET
  #define CLOSE_SOCK(s) closesocket(s)
#else
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <sys/socket.h>
  #include <unistd.h>
  typedef int sock_t;
  #define INVALID_SOCK (-1)
  #define CLOSE_SOCK(s) close(s)
#endif

#include "http_server.h"
#include "engine_api.h"
#include "common.h"
#include "json.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void handle_evaluate_api(const char *body, JsonBuilder *resp_json) {
    char expr[MAX_EXPR_LEN] = {0};
    if (!json_extract_string(body, "expression", expr, sizeof(expr))) {
        jb_append_raw(resp_json, "{\"ok\":false,\"error\":\"Missing 'expression' field in JSON request.\"}");
        return;
    }

    evaluate_expression_to_json(expr, resp_json);
}

static void send_all(sock_t client, const char *data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(client, data + sent, (int)(len - sent), 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void send_response(sock_t client, int status, const char *status_text,
                          const char *content_type, const char *body, size_t body_len) {
    char header[512];
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Connection: close\r\n\r\n",
        status, status_text, content_type, body_len);
    send_all(client, header, (size_t)hlen);
    if (body && body_len > 0) {
        send_all(client, body, body_len);
    }
}

static const char *mime_type_for_path(const char *path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    if (strcmp(ext, ".html") == 0) return "text/html; charset=utf-8";
    if (strcmp(ext, ".css") == 0)  return "text/css; charset=utf-8";
    if (strcmp(ext, ".js") == 0)   return "application/javascript; charset=utf-8";
    if (strcmp(ext, ".json") == 0) return "application/json; charset=utf-8";
    if (strcmp(ext, ".svg") == 0)  return "image/svg+xml";
    if (strcmp(ext, ".png") == 0)  return "image/png";
    return "text/plain; charset=utf-8";
}

static void serve_static_file(sock_t client, const char *public_dir, const char *url_path) {
    if (strstr(url_path, "..") != NULL) {
        const char *msg = "403 Forbidden";
        send_response(client, 403, "Forbidden", "text/plain", msg, strlen(msg));
        return;
    }

    char rel_path[512];
    if (strcmp(url_path, "/") == 0) {
        snprintf(rel_path, sizeof(rel_path), "index.html");
    } else {
        const char *clean = (url_path[0] == '/') ? url_path + 1 : url_path;
        snprintf(rel_path, sizeof(rel_path), "%s", clean);
    }

    char full_path[1024];
    snprintf(full_path, sizeof(full_path), "%s/%s", public_dir, rel_path);

    FILE *f = fopen(full_path, "rb");
    if (!f) {
        const char *msg = "404 Not Found";
        send_response(client, 404, "Not Found", "text/plain", msg, strlen(msg));
        return;
    }

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsize < 0) fsize = 0;

    char *buf = (char *)malloc((size_t)fsize + 1);
    if (!buf) {
        fclose(f);
        const char *msg = "500 Internal Server Error";
        send_response(client, 500, "Internal Server Error", "text/plain", msg, strlen(msg));
        return;
    }

    size_t read_bytes = fread(buf, 1, (size_t)fsize, f);
    fclose(f);

    send_response(client, 200, "OK", mime_type_for_path(full_path), buf, read_bytes);
    free(buf);
}

static int parse_content_length(const char *headers) {
    const char *p = headers;
    while (*p) {
        if ((p == headers || *(p - 1) == '\n') &&
            tolower((unsigned char)p[0]) == 'c' &&
            tolower((unsigned char)p[1]) == 'o') {
            /* Case-insensitive check for Content-Length: */
            const char *target = "content-length:";
            size_t tlen = strlen(target);
            bool match = true;
            for (size_t i = 0; i < tlen; i++) {
                if (tolower((unsigned char)p[i]) != target[i]) {
                    match = false;
                    break;
                }
            }
            if (match) {
                return atoi(p + tlen);
            }
        }
        p++;
    }
    return 0;
}

static void handle_client(sock_t client, const char *public_dir) {
    size_t cap = 8192;
    size_t len = 0;
    char *req = (char *)malloc(cap);
    if (!req) return;

    const char *header_end = NULL;
    while (1) {
        if (len + 1024 >= cap) {
            cap *= 2;
            if (cap > 1048576) break; /* 1 MB safety cap */
            char *grown = (char *)realloc(req, cap);
            if (!grown) break;
            req = grown;
        }
        int n = recv(client, req + len, 1024, 0);
        if (n <= 0) break;
        len += (size_t)n;
        req[len] = '\0';

        header_end = strstr(req, "\r\n\r\n");
        if (header_end) {
            size_t header_bytes = (size_t)(header_end - req) + 4;
            int content_len = parse_content_length(req);
            if ((int)(len - header_bytes) >= content_len) {
                break;
            }
        }
    }

    if (len == 0) {
        free(req);
        return;
    }

    char method[16] = {0};
    char path[512] = {0};
    sscanf(req, "%15s %511s", method, path);

    /* Strip query string if present */
    char *q = strchr(path, '?');
    if (q) *q = '\0';

    if (strcmp(method, "OPTIONS") == 0) {
        send_response(client, 204, "No Content", "text/plain", "", 0);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/api/health") == 0) {
        const char *ok_json = "{\"status\":\"ok\",\"engine\":\"C11 DSA Expression Engine\"}";
        send_response(client, 200, "OK", "application/json; charset=utf-8", ok_json, strlen(ok_json));
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/evaluate") == 0) {
        const char *body = header_end ? (header_end + 4) : "";
        JsonBuilder jb;
        jb_init(&jb);
        handle_evaluate_api(body, &jb);
        send_response(client, 200, "OK", "application/json; charset=utf-8", jb.data, jb.len);
        jb_free(&jb);
    } else if (strcmp(method, "GET") == 0) {
        serve_static_file(client, public_dir, path);
    } else {
        const char *msg = "405 Method Not Allowed";
        send_response(client, 405, "Method Not Allowed", "text/plain", msg, strlen(msg));
    }

    free(req);
}

int http_server_start(int port, const char *public_dir) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        return 1;
    }
#endif

    sock_t server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == INVALID_SOCK) {
        fprintf(stderr, "Failed to create socket.\n");
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons((unsigned short)port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "Failed to bind port %d.\n", port);
        CLOSE_SOCK(server_fd);
        return 1;
    }

    if (listen(server_fd, 32) < 0) {
        fprintf(stderr, "Listen failed.\n");
        CLOSE_SOCK(server_fd);
        return 1;
    }

    printf("============================================================\n");
    printf("  MATHEMATICAL EXPRESSION ENGINE - C11 DSA BACKEND SERVER\n");
    printf("  Listening at : http://127.0.0.1:%d\n", port);
    printf("  Serving UI   : %s\n", public_dir);
    printf("  Press Ctrl+C to stop.\n");
    printf("============================================================\n");
    fflush(stdout);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        sock_t client = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client == INVALID_SOCK) continue;
        handle_client(client, public_dir);
        CLOSE_SOCK(client);
    }

    CLOSE_SOCK(server_fd);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
