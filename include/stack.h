#ifndef STACK_H
#define STACK_H

#include "common.h"

/* Forward declaration for ExprNode */
typedef struct ExprNode ExprNode;

/* ============================================================================
 * 1. TokenStack (Used in Shunting Yard for operators, functions, parentheses)
 * ============================================================================ */
typedef struct {
    Token *data;
    int top;
    int capacity;
} TokenStack;

bool token_stack_init(TokenStack *s, int capacity);
void token_stack_free(TokenStack *s);
bool token_stack_is_empty(const TokenStack *s);
bool token_stack_is_full(const TokenStack *s);
bool token_stack_push(TokenStack *s, Token item);
bool token_stack_pop(TokenStack *s, Token *out);
bool token_stack_peek(const TokenStack *s, Token *out);

/* ============================================================================
 * 2. DoubleStack (Used in Postfix Evaluation for numeric operands)
 * ============================================================================ */
typedef struct {
    double *data;
    int top;
    int capacity;
} DoubleStack;

bool double_stack_init(DoubleStack *s, int capacity);
void double_stack_free(DoubleStack *s);
bool double_stack_is_empty(const DoubleStack *s);
bool double_stack_is_full(const DoubleStack *s);
bool double_stack_push(DoubleStack *s, double item);
bool double_stack_pop(DoubleStack *s, double *out);
bool double_stack_peek(const DoubleStack *s, double *out);

/* ============================================================================
 * 3. NodeStack (Used in Expression Tree Construction)
 * ============================================================================ */
typedef struct {
    ExprNode **data;
    int top;
    int capacity;
} NodeStack;

bool node_stack_init(NodeStack *s, int capacity);
void node_stack_free(NodeStack *s);
bool node_stack_is_empty(const NodeStack *s);
bool node_stack_is_full(const NodeStack *s);
bool node_stack_push(NodeStack *s, ExprNode *item);
bool node_stack_pop(NodeStack *s, ExprNode **out);
bool node_stack_peek(const NodeStack *s, ExprNode **out);

#endif /* STACK_H */
