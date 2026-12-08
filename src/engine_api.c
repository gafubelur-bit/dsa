#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#else
  #define _POSIX_C_SOURCE 200809L
  #include <time.h>
#endif

#include "engine_api.h"
#include "common.h"
#include "tokenizer.h"
#include "shunting_yard.h"
#include "evaluator.h"
#include "expr_tree.h"

#include <stddef.h>

static double engine_get_time_us(void) {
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

void evaluate_expression_to_json(const char *expr, JsonBuilder *resp_json) {
    if (!expr) {
        jb_append_raw(resp_json, "{\"ok\":false,\"error\":\"Missing expression.\"}");
        return;
    }

    double t_start = engine_get_time_us();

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

    double elapsed_us = engine_get_time_us() - t_start;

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
