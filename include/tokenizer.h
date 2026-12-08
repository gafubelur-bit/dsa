#ifndef TOKENIZER_H
#define TOKENIZER_H

#include "common.h"

/**
 * Tokenizes a mathematical expression into a TokenList.
 * Supports multi-digit integers & decimals, +, -, *, /, ^, (),
 * unary operators (+, -), and functions: sqrt, sin, cos, tan, log, ln, abs.
 * Also records tokenization trace steps in `log` (if non-NULL).
 */
bool tokenize_expression(const char *expr, TokenList *out_tokens, TraceLog *log, char *err_buf, size_t err_size);

#endif /* TOKENIZER_H */
