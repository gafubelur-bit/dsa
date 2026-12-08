#include "stack.h"
#include <stdlib.h>

/* ============================================================================
 * 1. TokenStack
 * ============================================================================ */
bool token_stack_init(TokenStack *s, int capacity) {
    if (!s || capacity <= 0) return false;
    s->data = (Token *)malloc((size_t)capacity * sizeof(Token));
    if (!s->data) return false;
    s->top = -1;
    s->capacity = capacity;
    return true;
}

void token_stack_free(TokenStack *s) {
    if (!s) return;
    free(s->data);
    s->data = NULL;
    s->top = -1;
    s->capacity = 0;
}

bool token_stack_is_empty(const TokenStack *s) {
    return !s || s->top < 0;
}

bool token_stack_is_full(const TokenStack *s) {
    return !s || s->top >= s->capacity - 1;
}

bool token_stack_push(TokenStack *s, Token item) {
    if (token_stack_is_full(s)) return false;
    s->data[++(s->top)] = item;
    return true;
}

bool token_stack_pop(TokenStack *s, Token *out) {
    if (token_stack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    s->top--;
    return true;
}

bool token_stack_peek(const TokenStack *s, Token *out) {
    if (token_stack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    return true;
}

/* ============================================================================
 * 2. DoubleStack
 * ============================================================================ */
bool double_stack_init(DoubleStack *s, int capacity) {
    if (!s || capacity <= 0) return false;
    s->data = (double *)malloc((size_t)capacity * sizeof(double));
    if (!s->data) return false;
    s->top = -1;
    s->capacity = capacity;
    return true;
}

void double_stack_free(DoubleStack *s) {
    if (!s) return;
    free(s->data);
    s->data = NULL;
    s->top = -1;
    s->capacity = 0;
}

bool double_stack_is_empty(const DoubleStack *s) {
    return !s || s->top < 0;
}

bool double_stack_is_full(const DoubleStack *s) {
    return !s || s->top >= s->capacity - 1;
}

bool double_stack_push(DoubleStack *s, double item) {
    if (double_stack_is_full(s)) return false;
    s->data[++(s->top)] = item;
    return true;
}

bool double_stack_pop(DoubleStack *s, double *out) {
    if (double_stack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    s->top--;
    return true;
}

bool double_stack_peek(const DoubleStack *s, double *out) {
    if (double_stack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    return true;
}

/* ============================================================================
 * 3. NodeStack
 * ============================================================================ */
bool node_stack_init(NodeStack *s, int capacity) {
    if (!s || capacity <= 0) return false;
    s->data = (ExprNode **)malloc((size_t)capacity * sizeof(ExprNode *));
    if (!s->data) return false;
    s->top = -1;
    s->capacity = capacity;
    return true;
}

void node_stack_free(NodeStack *s) {
    if (!s) return;
    free(s->data);
    s->data = NULL;
    s->top = -1;
    s->capacity = 0;
}

bool node_stack_is_empty(const NodeStack *s) {
    return !s || s->top < 0;
}

bool node_stack_is_full(const NodeStack *s) {
    return !s || s->top >= s->capacity - 1;
}

bool node_stack_push(NodeStack *s, ExprNode *item) {
    if (node_stack_is_full(s)) return false;
    s->data[++(s->top)] = item;
    return true;
}

bool node_stack_pop(NodeStack *s, ExprNode **out) {
    if (node_stack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    s->top--;
    return true;
}

bool node_stack_peek(const NodeStack *s, ExprNode **out) {
    if (node_stack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    return true;
}
