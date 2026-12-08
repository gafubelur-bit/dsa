#include "tokenizer.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool is_supported_function(const char *name) {
    return strcmp(name, "sqrt") == 0 ||
           strcmp(name, "sin") == 0 ||
           strcmp(name, "cos") == 0 ||
           strcmp(name, "tan") == 0 ||
           strcmp(name, "log") == 0 ||
           strcmp(name, "ln") == 0 ||
           strcmp(name, "abs") == 0;
}

static bool is_operator_char(char c) {
    return c == '+' || c == '-' || c == '*' || c == '/' || c == '^';
}

bool tokenize_expression(const char *expr, TokenList *out_tokens, TraceLog *log, char *err_buf, size_t err_size) {
    if (!expr || !out_tokens) {
        snprintf(err_buf, err_size, "Internal error: NULL argument to tokenizer.");
        return false;
    }

    out_tokens->count = 0;
    int len = (int)strlen(expr);
    if (len == 0) {
        snprintf(err_buf, err_size, "Expression is empty.");
        return false;
    }

    int i = 0;
    bool expect_operand = true; /* True at start, after '(' or after any operator */

    while (i < len) {
        if (isspace((unsigned char)expr[i])) {
            i++;
            continue;
        }

        if (out_tokens->count >= MAX_TOKENS) {
            snprintf(err_buf, err_size, "Expression exceeds maximum token limit (%d).", MAX_TOKENS);
            return false;
        }

        Token tok;
        memset(&tok, 0, sizeof(Token));
        tok.start_pos = i;

        /* 1. Numbers: digits or leading dot followed by digits */
        if (isdigit((unsigned char)expr[i]) || (expr[i] == '.' && i + 1 < len && isdigit((unsigned char)expr[i + 1]))) {
            int start = i;
            int dot_count = 0;
            while (i < len && (isdigit((unsigned char)expr[i]) || expr[i] == '.')) {
                if (expr[i] == '.') {
                    dot_count++;
                    if (dot_count > 1) {
                        snprintf(err_buf, err_size, "Invalid number format (multiple decimals) at position %d.", i);
                        return false;
                    }
                }
                i++;
            }
            int tok_len = i - start;
            if (tok_len >= MAX_LEXEME_LEN) {
                snprintf(err_buf, err_size, "Number token too long at position %d.", start);
                return false;
            }
            memcpy(tok.lexeme, expr + start, (size_t)tok_len);
            tok.lexeme[tok_len] = '\0';
            tok.type = TOK_NUMBER;
            tok.value = strtod(tok.lexeme, NULL);
            tok.end_pos = i;

            out_tokens->items[out_tokens->count++] = tok;
            expect_operand = false;

            if (log) {
                TraceStep *step = trace_log_next(log);
                if (step) {
                    step->phase = PHASE_TOKENIZE;
                    snprintf(step->action, sizeof(step->action), "TOKEN_NUMBER");
                    snprintf(step->current_token, sizeof(step->current_token), "%s", tok.lexeme);
                    snprintf(step->description, sizeof(step->description),
                             "Scanned number '%s' (value = %.6g) at [%d..%d)",
                             tok.lexeme, tok.value, tok.start_pos, tok.end_pos);
                }
            }
            continue;
        }

        /* 2. Identifiers / Mathematical Functions */
        if (isalpha((unsigned char)expr[i])) {
            int start = i;
            while (i < len && isalpha((unsigned char)expr[i])) {
                i++;
            }
            int tok_len = i - start;
            if (tok_len >= MAX_LEXEME_LEN) {
                snprintf(err_buf, err_size, "Identifier too long at position %d.", start);
                return false;
            }
            char name[MAX_LEXEME_LEN];
            for (int k = 0; k < tok_len; k++) {
                name[k] = (char)tolower((unsigned char)expr[start + k]);
            }
            name[tok_len] = '\0';

            if (!is_supported_function(name)) {
                snprintf(err_buf, err_size, "Unknown function or identifier '%s' at position %d.", name, start);
                return false;
            }

            tok.type = TOK_FUNCTION;
            snprintf(tok.lexeme, sizeof(tok.lexeme), "%s", name);
            tok.end_pos = i;

            out_tokens->items[out_tokens->count++] = tok;
            expect_operand = true;

            if (log) {
                TraceStep *step = trace_log_next(log);
                if (step) {
                    step->phase = PHASE_TOKENIZE;
                    snprintf(step->action, sizeof(step->action), "TOKEN_FUNCTION");
                    snprintf(step->current_token, sizeof(step->current_token), "%s", tok.lexeme);
                    snprintf(step->description, sizeof(step->description),
                             "Identified function '%s()' at [%d..%d)",
                             tok.lexeme, tok.start_pos, tok.end_pos);
                }
            }
            continue;
        }

        /* 3. Parentheses */
        if (expr[i] == '(') {
            tok.type = TOK_LPAREN;
            snprintf(tok.lexeme, sizeof(tok.lexeme), "(");
            tok.end_pos = ++i;
            out_tokens->items[out_tokens->count++] = tok;
            expect_operand = true;

            if (log) {
                TraceStep *step = trace_log_next(log);
                if (step) {
                    step->phase = PHASE_TOKENIZE;
                    snprintf(step->action, sizeof(step->action), "TOKEN_LPAREN");
                    snprintf(step->current_token, sizeof(step->current_token), "(");
                    snprintf(step->description, sizeof(step->description),
                             "Scanned left parenthesis '(' at position %d", tok.start_pos);
                }
            }
            continue;
        }

        if (expr[i] == ')') {
            tok.type = TOK_RPAREN;
            snprintf(tok.lexeme, sizeof(tok.lexeme), ")");
            tok.end_pos = ++i;
            out_tokens->items[out_tokens->count++] = tok;
            expect_operand = false;

            if (log) {
                TraceStep *step = trace_log_next(log);
                if (step) {
                    step->phase = PHASE_TOKENIZE;
                    snprintf(step->action, sizeof(step->action), "TOKEN_RPAREN");
                    snprintf(step->current_token, sizeof(step->current_token), ")");
                    snprintf(step->description, sizeof(step->description),
                             "Scanned right parenthesis ')' at position %d", tok.start_pos);
                }
            }
            continue;
        }

        /* 4. Operators (including unary + and -) */
        if (is_operator_char(expr[i])) {
            char op = expr[i];
            tok.end_pos = ++i;

            if (expect_operand && (op == '-' || op == '+')) {
                tok.type = TOK_UNARY_OP;
                snprintf(tok.lexeme, sizeof(tok.lexeme), "u%c", op);
            } else if (expect_operand) {
                snprintf(err_buf, err_size, "Unexpected binary operator '%c' at position %d.", op, tok.start_pos);
                return false;
            } else {
                tok.type = TOK_OPERATOR;
                snprintf(tok.lexeme, sizeof(tok.lexeme), "%c", op);
            }

            out_tokens->items[out_tokens->count++] = tok;
            expect_operand = true;

            if (log) {
                TraceStep *step = trace_log_next(log);
                if (step) {
                    step->phase = PHASE_TOKENIZE;
                    snprintf(step->action, sizeof(step->action),
                             tok.type == TOK_UNARY_OP ? "TOKEN_UNARY_OP" : "TOKEN_OPERATOR");
                    snprintf(step->current_token, sizeof(step->current_token), "%s", tok.lexeme);
                    snprintf(step->description, sizeof(step->description),
                             tok.type == TOK_UNARY_OP
                                 ? "Detected unary operator '%s' at position %d"
                                 : "Scanned binary operator '%s' at position %d",
                             tok.lexeme, tok.start_pos);
                }
            }
            continue;
        }

        snprintf(err_buf, err_size, "Invalid character '%c' at position %d.", expr[i], i);
        return false;
    }

    if (out_tokens->count == 0) {
        snprintf(err_buf, err_size, "Expression contains no valid tokens.");
        return false;
    }

    return true;
}
