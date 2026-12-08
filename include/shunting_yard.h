#ifndef SHUNTING_YARD_H
#define SHUNTING_YARD_H

#include "common.h"

/**
 * Returns operator precedence:
 *   '+' / '-'          -> 1
 *   '*' / '/'          -> 2
 *   unary '+' / '-'    -> 3
 *   '^'                -> 4
 */
int op_precedence(const Token *tok);

/**
 * Returns true if the operator is right-associative ('^', unary '+' / '-').
 */
bool op_is_right_associative(const Token *tok);

/**
 * Converts an infix TokenList to a postfix TokenList using Dijkstra's Shunting Yard algorithm.
 * Records every push, pop, and output emission in `log`.
 */
bool shunting_yard_convert(const TokenList *infix, TokenList *out_postfix, TraceLog *log, char *err_buf, size_t err_size);

#endif /* SHUNTING_YARD_H */
