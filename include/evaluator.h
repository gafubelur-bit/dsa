#ifndef EVALUATOR_H
#define EVALUATOR_H

#include "common.h"

/**
 * Evaluates a postfix TokenList using a DoubleStack in double precision.
 * Records every push and arithmetic/function operation in `log`.
 */
bool evaluate_postfix(const TokenList *postfix, double *out_result, TraceLog *log, char *err_buf, size_t err_size);

/**
 * Helper to apply a mathematical function by name to a single argument.
 */
bool apply_math_function(const char *func_name, double arg, double *out_val, char *err_buf, size_t err_size);

#endif /* EVALUATOR_H */
