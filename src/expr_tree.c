#include "expr_tree.h"
#include "evaluator.h"
#include "stack.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ExprNode *create_node(int id, Token tok, double eval_val, ExprNode *left, ExprNode *right) {
    ExprNode *node = (ExprNode *)calloc(1, sizeof(ExprNode));
    if (!node) return NULL;
    node->id = id;
    node->token = tok;
    node->eval_value = eval_val;
    node->left = left;
    node->right = right;
    return node;
}

ExprNode *build_expr_tree(const TokenList *postfix, char *err_buf, size_t err_size) {
    if (!postfix || postfix->count == 0) {
        snprintf(err_buf, err_size, "Cannot build expression tree from empty postfix list.");
        return NULL;
    }

    NodeStack stack;
    if (!node_stack_init(&stack, MAX_STACK_SIZE)) {
        snprintf(err_buf, err_size, "Failed to allocate node stack for expression tree.");
        return NULL;
    }

    int next_id = 0;
    for (int i = 0; i < postfix->count; i++) {
        Token tok = postfix->items[i];

        if (tok.type == TOK_NUMBER) {
            ExprNode *node = create_node(next_id++, tok, tok.value, NULL, NULL);
            if (!node || !node_stack_push(&stack, node)) {
                free_expr_tree(node);
                while (!node_stack_is_empty(&stack)) {
                    ExprNode *tmp = NULL;
                    node_stack_pop(&stack, &tmp);
                    free_expr_tree(tmp);
                }
                node_stack_free(&stack);
                snprintf(err_buf, err_size, "Node stack overflow while building expression tree.");
                return NULL;
            }
        } else if (tok.type == TOK_UNARY_OP || tok.type == TOK_FUNCTION) {
            ExprNode *child = NULL;
            if (!node_stack_pop(&stack, &child)) {
                while (!node_stack_is_empty(&stack)) {
                    ExprNode *tmp = NULL;
                    node_stack_pop(&stack, &tmp);
                    free_expr_tree(tmp);
                }
                node_stack_free(&stack);
                snprintf(err_buf, err_size, "Missing operand for '%s' in expression tree.", tok.lexeme);
                return NULL;
            }

            double val = 0.0;
            if (tok.type == TOK_UNARY_OP) {
                val = (strcmp(tok.lexeme, "u-") == 0) ? -child->eval_value : child->eval_value;
            } else {
                if (!apply_math_function(tok.lexeme, child->eval_value, &val, err_buf, err_size)) {
                    free_expr_tree(child);
                    while (!node_stack_is_empty(&stack)) {
                        ExprNode *tmp = NULL;
                        node_stack_pop(&stack, &tmp);
                        free_expr_tree(tmp);
                    }
                    node_stack_free(&stack);
                    return NULL;
                }
            }

            ExprNode *node = create_node(next_id++, tok, val, child, NULL);
            if (!node || !node_stack_push(&stack, node)) {
                free_expr_tree(node ? node : child);
                node_stack_free(&stack);
                snprintf(err_buf, err_size, "Failed to push unary/function node.");
                return NULL;
            }
        } else if (tok.type == TOK_OPERATOR) {
            ExprNode *right = NULL;
            ExprNode *left = NULL;
            if (!node_stack_pop(&stack, &right) || !node_stack_pop(&stack, &left)) {
                free_expr_tree(right);
                free_expr_tree(left);
                while (!node_stack_is_empty(&stack)) {
                    ExprNode *tmp = NULL;
                    node_stack_pop(&stack, &tmp);
                    free_expr_tree(tmp);
                }
                node_stack_free(&stack);
                snprintf(err_buf, err_size, "Missing operands for binary operator '%s' in expression tree.", tok.lexeme);
                return NULL;
            }

            double val = 0.0;
            switch (tok.lexeme[0]) {
                case '+': val = left->eval_value + right->eval_value; break;
                case '-': val = left->eval_value - right->eval_value; break;
                case '*': val = left->eval_value * right->eval_value; break;
                case '/': val = (right->eval_value != 0.0) ? (left->eval_value / right->eval_value) : NAN; break;
                case '^': val = pow(left->eval_value, right->eval_value); break;
                default:  val = NAN; break;
            }

            ExprNode *node = create_node(next_id++, tok, val, left, right);
            if (!node || !node_stack_push(&stack, node)) {
                free_expr_tree(node);
                node_stack_free(&stack);
                snprintf(err_buf, err_size, "Failed to push binary operator node.");
                return NULL;
            }
        }
    }

    ExprNode *root = NULL;
    if (!node_stack_pop(&stack, &root) || !node_stack_is_empty(&stack)) {
        free_expr_tree(root);
        while (!node_stack_is_empty(&stack)) {
            ExprNode *tmp = NULL;
            node_stack_pop(&stack, &tmp);
            free_expr_tree(tmp);
        }
        node_stack_free(&stack);
        snprintf(err_buf, err_size, "Malformed expression tree.");
        return NULL;
    }

    node_stack_free(&stack);
    return root;
}

void free_expr_tree(ExprNode *root) {
    if (!root) return;
    free_expr_tree(root->left);
    free_expr_tree(root->right);
    free(root);
}

static void record_traversal_visit(const ExprNode *node, TraversalResult *out) {
    if (!node || !out || out->count >= MAX_TREE_NODES) return;
    out->ids[out->count] = node->id;
    snprintf(out->labels[out->count], MAX_LEXEME_LEN, "%s", node->token.lexeme);
    out->count++;
}

void tree_preorder(const ExprNode *root, TraversalResult *out) {
    if (!root) return;
    record_traversal_visit(root, out);
    tree_preorder(root->left, out);
    tree_preorder(root->right, out);
}

void tree_inorder(const ExprNode *root, TraversalResult *out) {
    if (!root) return;
    if (root->token.type == TOK_UNARY_OP || root->token.type == TOK_FUNCTION) {
        record_traversal_visit(root, out);
        tree_inorder(root->left, out);
        return;
    }
    tree_inorder(root->left, out);
    record_traversal_visit(root, out);
    tree_inorder(root->right, out);
}

void tree_postorder(const ExprNode *root, TraversalResult *out) {
    if (!root) return;
    tree_postorder(root->left, out);
    tree_postorder(root->right, out);
    record_traversal_visit(root, out);
}
