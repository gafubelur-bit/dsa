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
  #include <time.h>
  #include <unistd.h>
  typedef int sock_t;
  #define INVALID_SOCK (-1)
  #define CLOSE_SOCK(s) close(s)
#endif

#include "http_server.h"
#include "common.h"
#include "tokenizer.h"
#include "shunting_yard.h"
#include "evaluator.h"
#include "expr_tree.h"
#include "json.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double get_time_us(void) {
#ifdef _WIN32
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart * 1000000.0 / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000000.0 + (double)ts.tv_nsec / 1000.0;
#endif
}

static void serialize_tree_node(JsonBuilder *jb, const ExprNode *node) {
    if (!node) {
        jb_append_raw(jb, "null");
        return;
    }
    jb_append_raw(jb, "{");
    jb_append_raw(jb, "\"id\":"); jb_append_int(jb, node->id);
    jb_append_raw(jb, ",\"label\":"); jb_append_string(jb, node->token.lexeme);
    jb_append_raw(jb, ",\"type\":"); jb_append_string(jb, token_type_name(node->token.type));
    jb_append_raw(jb, ",\"value\":"); jb_append_double(jb, node->eval_value);
    jb_append_raw(jb, ",\"left\":"); serialize_tree_node(jb, node->left);
    jb_append_raw(jb, ",\"right\":"); serialize_tree_node(jb, node->right);
    jb_append_raw(jb, "}");
}

static void serialize_traversal(JsonBuilder *jb, const TraversalResult *tr) {
    jb_append_raw(jb, "[");
    for (int i = 0; i < tr->count; i++) {
        if (i > 0) jb_append_raw(jb, ",");
        jb_append_raw(jb, "{\"id\":"); jb_append_int(jb, tr->ids[i]);
        jb_append_raw(jb, ",\"label\":"); jb_append_string(jb, tr->labels[i]);
        jb_append_raw(jb, "}");
    }
    jb_append_raw(jb, "]");
}

static void handle_evaluate_api(const char *body, JsonBuilder *resp_json) {
    char expr[MAX_EXPR_LEN] = {0};
    if (!json_extract_string(body, "expression", expr, sizeof(expr))) {
        jb_append_raw(resp_json, "{\"ok\":false,\"error\":\"Missing 'expression' field in JSON request.\"}");
        return;
    }

    double t_start = get_time_us();

    TokenList infix = {0};
    TokenList postfix = {0};
    TraceLog trace;
    trace_log_init(&trace);

    char err[MAX_ERROR_LEN] = {0};
    double result = 0.0;
    ExprNode *tree_root = NULL;

    bool ok = tokenize_expression(expr, &infix, &trace, err, sizeof(err));
    if (ok) {
        ok = shunting_yard_convert(&infix, &postfix, &trace, err, sizeof(err));
    }
    if (ok) {
        ok = evaluate_postfix(&postfix, &result, &trace, err, sizeof(err));
    }
    if (ok) {
        tree_root = build_expr_tree(&postfix, err, sizeof(err));
        if (!tree_root) ok = false;
    }

    double elapsed_us = get_time_us() - t_start;

    jb_append_raw(resp_json, "{");
    jb_append_raw(resp_json, "\"ok\":"); jb_append_bool(resp_json, ok);
    jb_append_raw(resp_json, ",\"expression\":"); jb_append_string(resp_json, expr);
    jb_append_raw(resp_json, ",\"elapsed_us\":"); jb_append_double(resp_json, elapsed_us);

    if (!ok) {
        jb_append_raw(resp_json, ",\"error\":"); jb_append_string(resp_json, err);
    } else {
        jb_append_raw(resp_json, ",\"result\":"); jb_append_double(resp_json, result);
    }

    /* Infix tokens */
    jb_append_raw(resp_json, ",\"infix_tokens\":[");
    for (int i = 0; i < infix.count; i++) {
        if (i > 0) jb_append_raw(resp_json, ",");
        jb_append_raw(resp_json, "{\"type\":"); jb_append_string(resp_json, token_type_name(infix.items[i].type));
        jb_append_raw(resp_json, ",\"lexeme\":"); jb_append_string(resp_json, infix.items[i].lexeme);
        jb_append_raw(resp_json, ",\"value\":"); jb_append_double(resp_json, infix.items[i].value);
        jb_append_raw(resp_json, ",\"start\":"); jb_append_int(resp_json, infix.items[i].start_pos);
        jb_append_raw(resp_json, ",\"end\":"); jb_append_int(resp_json, infix.items[i].end_pos);
        jb_append_raw(resp_json, "}");
    }
    jb_append_raw(resp_json, "]");

    /* Postfix tokens */
    jb_append_raw(resp_json, ",\"postfix_tokens\":[");
    for (int i = 0; i < postfix.count; i++) {
        if (i > 0) jb_append_raw(resp_json, ",");
        jb_append_raw(resp_json, "{\"type\":"); jb_append_string(resp_json, token_type_name(postfix.items[i].type));
        jb_append_raw(resp_json, ",\"lexeme\":"); jb_append_string(resp_json, postfix.items[i].lexeme);
        jb_append_raw(resp_json, ",\"value\":"); jb_append_double(resp_json, postfix.items[i].value);
        jb_append_raw(resp_json, "}");
    }
    jb_append_raw(resp_json, "]");

    /* Trace steps */
    jb_append_raw(resp_json, ",\"trace\":[");
    for (int i = 0; i < trace.count; i++) {
        const TraceStep *s = &trace.steps[i];
        if (i > 0) jb_append_raw(resp_json, ",");
        jb_append_raw(resp_json, "{");
        jb_append_raw(resp_json, "\"step_index\":"); jb_append_int(resp_json, s->step_index);
        jb_append_raw(resp_json, ",\"phase\":"); jb_append_string(resp_json, phase_name(s->phase));
        jb_append_raw(resp_json, ",\"action\":"); jb_append_string(resp_json, s->action);
        jb_append_raw(resp_json, ",\"current_token\":"); jb_append_string(resp_json, s->current_token);
        jb_append_raw(resp_json, ",\"description\":"); jb_append_string(resp_json, s->description);

        jb_append_raw(resp_json, ",\"op_stack\":[");
        for (int k = 0; k < s->op_stack_size; k++) {
            if (k > 0) jb_append_raw(resp_json, ",");
            jb_append_string(resp_json, s->op_stack[k]);
        }
        jb_append_raw(resp_json, "]");

        jb_append_raw(resp_json, ",\"output_queue\":[");
        for (int k = 0; k < s->output_queue_size; k++) {
            if (k > 0) jb_append_raw(resp_json, ",");
            jb_append_string(resp_json, s->output_queue[k]);
        }
        jb_append_raw(resp_json, "]");

        jb_append_raw(resp_json, ",\"val_stack\":[");
        for (int k = 0; k < s->val_stack_size; k++) {
            if (k > 0) jb_append_raw(resp_json, ",");
            jb_append_double(resp_json, s->val_stack[k]);
        }
        jb_append_raw(resp_json, "]");

        jb_append_raw(resp_json, ",\"has_intermediate_result\":"); jb_append_bool(resp_json, s->has_intermediate_result);
        jb_append_raw(resp_json, ",\"intermediate_result\":"); jb_append_double(resp_json, s->intermediate_result);
        jb_append_raw(resp_json, "}");
    }
    jb_append_raw(resp_json, "]");

    /* Expression tree & traversals */
    jb_append_raw(resp_json, ",\"tree\":");
    serialize_tree_node(resp_json, tree_root);

    if (tree_root) {
        TraversalResult pre = {0}, ino = {0}, post = {0};
        tree_preorder(tree_root, &pre);
        tree_inorder(tree_root, &ino);
        tree_postorder(tree_root, &post);

        jb_append_raw(resp_json, ",\"traversals\":{");
        jb_append_raw(resp_json, "\"preorder\":"); serialize_traversal(resp_json, &pre);
        jb_append_raw(resp_json, ",\"inorder\":"); serialize_traversal(resp_json, &ino);
        jb_append_raw(resp_json, ",\"postorder\":"); serialize_traversal(resp_json, &post);
        jb_append_raw(resp_json, "}");
    } else {
        jb_append_raw(resp_json, ",\"traversals\":null");
    }

    jb_append_raw(resp_json, "}");

    free_expr_tree(tree_root);
    trace_log_free(&trace);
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
