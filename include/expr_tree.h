#ifndef EXPR_TREE_H
#define EXPR_TREE_H

#include "common.h"

struct ExprNode {
    int id;
    Token token;
    double eval_value;
    struct ExprNode *left;
    struct ExprNode *right;
};
typedef struct ExprNode ExprNode;

typedef struct {
    int ids[MAX_TREE_NODES];
    char labels[MAX_TREE_NODES][MAX_LEXEME_LEN];
    int count;
} TraversalResult;

/**
 * Builds an Expression Tree (AST) from a postfix TokenList using a NodeStack.
 * Also computes `eval_value` at each node bottom-up.
 */
ExprNode *build_expr_tree(const TokenList *postfix, char *err_buf, size_t err_size);

/**
 * Frees all nodes in an Expression Tree.
 */
void free_expr_tree(ExprNode *root);

/**
 * Expression tree traversals (manual recursive implementations in C).
 */
void tree_preorder(const ExprNode *root, TraversalResult *out);
void tree_inorder(const ExprNode *root, TraversalResult *out);
void tree_postorder(const ExprNode *root, TraversalResult *out);

#endif /* EXPR_TREE_H */
