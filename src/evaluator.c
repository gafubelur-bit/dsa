#include "evaluator.h"
#include "stack.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static void record_eval_step(TraceLog *log, const char *action, const char *curr_tok,
                             const char *desc, const DoubleStack *val_stack,
                             bool has_res, double res_val) {
    if (!log) return;
    TraceStep *step = trace_log_next(log);
    if (!step) return;

    step->phase = PHASE_POSTFIX_EVAL;
    snprintf(step->action, sizeof(step->action), "%s", action);
    snprintf(step->current_token, sizeof(step->current_token), "%s", curr_tok ? curr_tok : "");
    snprintf(step->description, sizeof(step->description), "%s", desc);

    int count = val_stack->top + 1;
    if (count > MAX_STACK_SIZE) count = MAX_STACK_SIZE;
    step->val_stack_size = count;
    for (int i = 0; i < count; i++) {
        step->val_stack[i] = val_stack->data[i];
    }

    step->has_intermediate_result = has_res;
    step->intermediate_result = res_val;
}

bool apply_math_function(const char *func_name, double arg, double *out_val, char *err_buf, size_t err_size) {
    if (strcmp(func_name, "sqrt") == 0) {
        if (arg < 0.0) {
            snprintf(err_buf, err_size, "Math domain error: sqrt(%.6g) of negative number.", arg);
            return false;
        }
        *out_val = sqrt(arg);
        return true;
    }
    if (strcmp(func_name, "sin") == 0) {
        *out_val = sin(arg);
        return true;
    }
    if (strcmp(func_name, "cos") == 0) {
        *out_val = cos(arg);
        return true;
    }
    if (strcmp(func_name, "tan") == 0) {
        *out_val = tan(arg);
        return true;
    }
    if (strcmp(func_name, "log") == 0) {
        if (arg <= 0.0) {
            snprintf(err_buf, err_size, "Math domain error: log(%.6g) requires positive argument.", arg);
            return false;
        }
        *out_val = log10(arg);
        return true;
    }
    if (strcmp(func_name, "ln") == 0) {
        if (arg <= 0.0) {
            snprintf(err_buf, err_size, "Math domain error: ln(%.6g) requires positive argument.", arg);
            return false;
        }
        *out_val = log(arg);
        return true;
    }
    if (strcmp(func_name, "abs") == 0) {
        *out_val = fabs(arg);
        return true;
    }

    snprintf(err_buf, err_size, "Unsupported function '%s'.", func_name);
    return false;
}

bool evaluate_postfix(const TokenList *postfix, double *out_result, TraceLog *log, char *err_buf, size_t err_size) {
    if (!postfix || !out_result) {
        snprintf(err_buf, err_size, "Internal error: NULL argument to evaluator.");
        return false;
    }

    DoubleStack stack;
    if (!double_stack_init(&stack, MAX_STACK_SIZE)) {
        snprintf(err_buf, err_size, "Failed to allocate operand stack.");
        return false;
    }

    for (int i = 0; i < postfix->count; i++) {
        Token tok = postfix->items[i];

        if (tok.type == TOK_NUMBER) {
            if (!double_stack_push(&stack, tok.value)) {
                double_stack_free(&stack);
                snprintf(err_buf, err_size, "Operand stack overflow.");
                return false;
            }
            char desc[MAX_DESC_LEN];
            snprintf(desc, sizeof(desc), "Push operand %.10g onto operand stack", tok.value);
            record_eval_step(log, "PUSH_OPERAND", tok.lexeme, desc, &stack, true, tok.value);
        } else if (tok.type == TOK_UNARY_OP) {
            double a = 0.0;
            if (!double_stack_pop(&stack, &a)) {
                double_stack_free(&stack);
                snprintf(err_buf, err_size, "Syntax error: missing operand for unary '%s'.", tok.lexeme);
                return false;
            }
            double res = (strcmp(tok.lexeme, "u-") == 0) ? -a : a;
            double_stack_push(&stack, res);

            char desc[MAX_DESC_LEN];
            snprintf(desc, sizeof(desc), "Apply unary '%s' to %.10g = %.10g -> push result", tok.lexeme, a, res);
            record_eval_step(log, "APPLY_UNARY_OP", tok.lexeme, desc, &stack, true, res);
        } else if (tok.type == TOK_FUNCTION) {
            double a = 0.0;
            if (!double_stack_pop(&stack, &a)) {
                double_stack_free(&stack);
                snprintf(err_buf, err_size, "Syntax error: missing argument for function '%s()'.", tok.lexeme);
                return false;
            }
            double res = 0.0;
            if (!apply_math_function(tok.lexeme, a, &res, err_buf, err_size)) {
                double_stack_free(&stack);
                return false;
            }
            double_stack_push(&stack, res);

            char desc[MAX_DESC_LEN];
            snprintf(desc, sizeof(desc), "Evaluate %s(%.10g) = %.10g -> push result", tok.lexeme, a, res);
            record_eval_step(log, "APPLY_FUNCTION", tok.lexeme, desc, &stack, true, res);
        } else if (tok.type == TOK_OPERATOR) {
            double b = 0.0, a = 0.0;
            if (!double_stack_pop(&stack, &b) || !double_stack_pop(&stack, &a)) {
                double_stack_free(&stack);
                snprintf(err_buf, err_size, "Syntax error: insufficient operands for operator '%s'.", tok.lexeme);
                return false;
            }

            double res = 0.0;
            char op = tok.lexeme[0];
            switch (op) {
                case '+': res = a + b; break;
                case '-': res = a - b; break;
                case '*': res = a * b; break;
                case '/':
                    if (b == 0.0) {
                        double_stack_free(&stack);
                        snprintf(err_buf, err_size, "Math error: division by zero (%.10g / 0).", a);
                        return false;
                    }
                    res = a / b;
                    break;
                case '^':
                    res = pow(a, b);
                    break;
                default:
                    double_stack_free(&stack);
                    snprintf(err_buf, err_size, "Unknown operator '%s'.", tok.lexeme);
                    return false;
            }

            if (isnan(res) || isinf(res)) {
                double_stack_free(&stack);
                snprintf(err_buf, err_size, "Math error: operation '%.10g %c %.10g' produced non-finite result.", a, op, b);
                return false;
            }

            double_stack_push(&stack, res);
            char desc[MAX_DESC_LEN];
            snprintf(desc, sizeof(desc), "Pop %.10g and %.10g -> compute %.10g %c %.10g = %.10g -> push",
                     b, a, a, op, b, res);
            record_eval_step(log, "APPLY_BINARY_OP", tok.lexeme, desc, &stack, true, res);
        }
    }

    double final_val = 0.0;
    if (!double_stack_pop(&stack, &final_val) || !double_stack_is_empty(&stack)) {
        double_stack_free(&stack);
        snprintf(err_buf, err_size, "Syntax error: malformed expression (extra operands or missing operators).");
        return false;
    }

    double_stack_free(&stack);
    *out_result = final_val;
    return true;
}
