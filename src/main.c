#include "http_server.h"
#include "engine_api.h"
#include "json.h"
#include "tokenizer.h"
#include "shunting_yard.h"
#include "evaluator.h"
#include "expr_tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int run_cli_self_test(const char *expr) {
    TokenList infix = {0};
    TokenList postfix = {0};
    TraceLog log;
    trace_log_init(&log);
    char err[MAX_ERROR_LEN] = {0};
    double result = 0.0;

    if (!tokenize_expression(expr, &infix, &log, err, sizeof(err))) {
        fprintf(stderr, "Tokenize error: %s\n", err);
        trace_log_free(&log);
        return 1;
    }
    if (!shunting_yard_convert(&infix, &postfix, &log, err, sizeof(err))) {
        fprintf(stderr, "Shunting Yard error: %s\n", err);
        trace_log_free(&log);
        return 1;
    }
    if (!evaluate_postfix(&postfix, &result, &log, err, sizeof(err))) {
        fprintf(stderr, "Eval error: %s\n", err);
        trace_log_free(&log);
        return 1;
    }
    ExprNode *root = build_expr_tree(&postfix, err, sizeof(err));
    if (!root) {
        fprintf(stderr, "Tree error: %s\n", err);
        trace_log_free(&log);
        return 1;
    }

    printf("Expression : %s\n", expr);
    printf("Postfix    : ");
    for (int i = 0; i < postfix.count; i++) {
        printf("%s ", postfix.items[i].lexeme);
    }
    printf("\nResult     : %.12g\n", result);
    printf("Trace steps: %d\n", log.count);

    free_expr_tree(root);
    trace_log_free(&log);
    return 0;
}

static int run_cli_json(const char *expr) {
    JsonBuilder jb;
    jb_init(&jb);
    evaluate_expression_to_json(expr, &jb);
    if (jb.data) {
        printf("%s\n", jb.data);
    }
    jb_free(&jb);
    return 0;
}

int main(int argc, char *argv[]) {
    int port = 8080;
    const char *public_dir = "public";

    if (argc >= 3 && strcmp(argv[1], "--eval") == 0) {
        return run_cli_self_test(argv[2]);
    }
    if (argc >= 3 && strcmp(argv[1], "--json") == 0) {
        return run_cli_json(argv[2]);
    }
    if (argc >= 2) {
        int parsed = atoi(argv[1]);
        if (parsed > 0 && parsed <= 65535) port = parsed;
    }
    if (argc >= 3) {
        public_dir = argv[2];
    }

    return http_server_start(port, public_dir);
}
