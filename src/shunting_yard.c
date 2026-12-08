#include "shunting_yard.h"
#include "stack.h"
#include <stdio.h>
#include <string.h>

int op_precedence(const Token *tok) {
    if (!tok) return 0;
    if (tok->type == TOK_UNARY_OP) return 3;
    if (tok->type == TOK_OPERATOR) {
        switch (tok->lexeme[0]) {
            case '+':
            case '-': return 1;
            case '*':
            case '/': return 2;
            case '^': return 4;
            default:  return 0;
        }
    }
    return 0;
}

bool op_is_right_associative(const Token *tok) {
    if (!tok) return false;
    if (tok->type == TOK_UNARY_OP) return true;
    if (tok->type == TOK_OPERATOR && tok->lexeme[0] == '^') return true;
    return false;
}

static void record_sy_step(TraceLog *log, const char *action, const char *curr_tok,
                           const char *desc, const TokenStack *op_stack,
                           const TokenList *output) {
    if (!log) return;
    TraceStep *step = trace_log_next(log);
    if (!step) return;

    step->phase = PHASE_SHUNTING_YARD;
    snprintf(step->action, sizeof(step->action), "%s", action);
    snprintf(step->current_token, sizeof(step->current_token), "%s", curr_tok ? curr_tok : "");
    snprintf(step->description, sizeof(step->description), "%s", desc);

    int s_count = op_stack->top + 1;
    if (s_count > MAX_STACK_SIZE) s_count = MAX_STACK_SIZE;
    step->op_stack_size = s_count;
    for (int i = 0; i < s_count; i++) {
        snprintf(step->op_stack[i], MAX_LEXEME_LEN, "%s", op_stack->data[i].lexeme);
    }

    int o_count = output->count;
    if (o_count > MAX_TOKENS) o_count = MAX_TOKENS;
    step->output_queue_size = o_count;
    for (int i = 0; i < o_count; i++) {
        snprintf(step->output_queue[i], MAX_LEXEME_LEN, "%s", output->items[i].lexeme);
    }
}

bool shunting_yard_convert(const TokenList *infix, TokenList *out_postfix, TraceLog *log, char *err_buf, size_t err_size) {
    if (!infix || !out_postfix) {
        snprintf(err_buf, err_size, "Internal error: NULL argument to Shunting Yard.");
        return false;
    }

    out_postfix->count = 0;
    TokenStack op_stack;
    if (!token_stack_init(&op_stack, MAX_STACK_SIZE)) {
        snprintf(err_buf, err_size, "Failed to allocate operator stack.");
        return false;
    }

    for (int i = 0; i < infix->count; i++) {
        Token tok = infix->items[i];

        if (tok.type == TOK_NUMBER) {
            if (out_postfix->count >= MAX_TOKENS) {
                token_stack_free(&op_stack);
                snprintf(err_buf, err_size, "Output queue overflow.");
                return false;
            }
            out_postfix->items[out_postfix->count++] = tok;

            char desc[MAX_DESC_LEN];
            snprintf(desc, sizeof(desc), "Number '%s' -> append directly to postfix output", tok.lexeme);
            record_sy_step(log, "PUSH_OUTPUT", tok.lexeme, desc, &op_stack, out_postfix);
        } else if (tok.type == TOK_FUNCTION) {
            if (i + 1 >= infix->count || infix->items[i + 1].type != TOK_LPAREN) {
                token_stack_free(&op_stack);
                snprintf(err_buf, err_size, "Function '%s' must be followed by '('.", tok.lexeme);
                return false;
            }
            if (!token_stack_push(&op_stack, tok)) {
                token_stack_free(&op_stack);
                snprintf(err_buf, err_size, "Operator stack overflow.");
                return false;
            }
            char desc[MAX_DESC_LEN];
            snprintf(desc, sizeof(desc), "Function '%s' -> push onto operator stack", tok.lexeme);
            record_sy_step(log, "PUSH_OP_STACK", tok.lexeme, desc, &op_stack, out_postfix);
        } else if (tok.type == TOK_OPERATOR || tok.type == TOK_UNARY_OP) {
            int p1 = op_precedence(&tok);
            bool right_assoc = op_is_right_associative(&tok);
            Token top_tok;

            while (token_stack_peek(&op_stack, &top_tok)) {
                if (top_tok.type != TOK_OPERATOR && top_tok.type != TOK_UNARY_OP) {
                    break;
                }
                int p2 = op_precedence(&top_tok);
                bool should_pop = (!right_assoc && p1 <= p2) || (right_assoc && p1 < p2);
                if (!should_pop) break;

                token_stack_pop(&op_stack, &top_tok);
                out_postfix->items[out_postfix->count++] = top_tok;

                char desc[MAX_DESC_LEN];
                snprintf(desc, sizeof(desc),
                         "Op '%s' (prec %d, %s) vs stack top '%s' (prec %d): pop '%s' to output",
                         tok.lexeme, p1, right_assoc ? "right-assoc" : "left-assoc",
                         top_tok.lexeme, p2, top_tok.lexeme);
                record_sy_step(log, "POP_OP_TO_OUTPUT", tok.lexeme, desc, &op_stack, out_postfix);
            }

            if (!token_stack_push(&op_stack, tok)) {
                token_stack_free(&op_stack);
                snprintf(err_buf, err_size, "Operator stack overflow.");
                return false;
            }
            char desc[MAX_DESC_LEN];
            snprintf(desc, sizeof(desc), "Push operator '%s' (prec %d) onto operator stack", tok.lexeme, p1);
            record_sy_step(log, "PUSH_OP_STACK", tok.lexeme, desc, &op_stack, out_postfix);
        } else if (tok.type == TOK_LPAREN) {
            if (!token_stack_push(&op_stack, tok)) {
                token_stack_free(&op_stack);
                snprintf(err_buf, err_size, "Operator stack overflow.");
                return false;
            }
            record_sy_step(log, "PUSH_LPAREN", "(", "Left parenthesis '(' -> push onto operator stack", &op_stack, out_postfix);
        } else if (tok.type == TOK_RPAREN) {
            bool found_lparen = false;
            Token top_tok;

            while (token_stack_pop(&op_stack, &top_tok)) {
                if (top_tok.type == TOK_LPAREN) {
                    found_lparen = true;
                    record_sy_step(log, "DISCARD_PAREN", ")", "Matched '(' and ')' -> discard parentheses", &op_stack, out_postfix);
                    break;
                }
                out_postfix->items[out_postfix->count++] = top_tok;
                char desc[MAX_DESC_LEN];
                snprintf(desc, sizeof(desc), "Right paren ')' -> pop '%s' from stack to output", top_tok.lexeme);
                record_sy_step(log, "POP_OP_TO_OUTPUT", ")", desc, &op_stack, out_postfix);
            }

            if (!found_lparen) {
                token_stack_free(&op_stack);
                snprintf(err_buf, err_size, "Mismatched parentheses: unexpected ')'.");
                return false;
            }

            if (token_stack_peek(&op_stack, &top_tok) && top_tok.type == TOK_FUNCTION) {
                token_stack_pop(&op_stack, &top_tok);
                out_postfix->items[out_postfix->count++] = top_tok;
                char desc[MAX_DESC_LEN];
                snprintf(desc, sizeof(desc), "Function '%s' at top of stack -> pop to output", top_tok.lexeme);
                record_sy_step(log, "POP_FUNC_TO_OUTPUT", top_tok.lexeme, desc, &op_stack, out_postfix);
            }
        }
    }

    Token rem;
    while (token_stack_pop(&op_stack, &rem)) {
        if (rem.type == TOK_LPAREN || rem.type == TOK_RPAREN) {
            token_stack_free(&op_stack);
            snprintf(err_buf, err_size, "Mismatched parentheses: unclosed '('.");
            return false;
        }
        out_postfix->items[out_postfix->count++] = rem;
        char desc[MAX_DESC_LEN];
        snprintf(desc, sizeof(desc), "End of input -> drain '%s' from operator stack to output", rem.lexeme);
        record_sy_step(log, "DRAIN_OP_STACK", rem.lexeme, desc, &op_stack, out_postfix);
    }

    token_stack_free(&op_stack);

    if (out_postfix->count == 0) {
        snprintf(err_buf, err_size, "Expression produced no evaluable tokens.");
        return false;
    }

    return true;
}
