#ifndef ENGINE_API_H
#define ENGINE_API_H

#include "json.h"

/**
 * Evaluates `expr` through Tokenizer -> Shunting Yard -> Postfix Evaluator -> Expr Tree
 * and appends the full JSON response object to `resp_json`.
 */
void evaluate_expression_to_json(const char *expr, JsonBuilder *resp_json);

#endif /* ENGINE_API_H */
