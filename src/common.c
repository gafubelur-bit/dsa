#include "common.h"
#include <stdlib.h>
#include <string.h>

void trace_log_init(TraceLog *log) {
    log->capacity = 128;
    log->count = 0;
    log->steps = (TraceStep *)calloc((size_t)log->capacity, sizeof(TraceStep));
}

void trace_log_free(TraceLog *log) {
    free(log->steps);
    log->steps = NULL;
    log->count = 0;
    log->capacity = 0;
}

TraceStep *trace_log_next(TraceLog *log) {
    if (!log) return NULL;
    if (log->count >= MAX_TRACE_STEPS) {
        return NULL;
    }
    if (log->count >= log->capacity) {
        int new_cap = log->capacity * 2;
        if (new_cap > MAX_TRACE_STEPS) new_cap = MAX_TRACE_STEPS;
        TraceStep *grown = (TraceStep *)realloc(log->steps, (size_t)new_cap * sizeof(TraceStep));
        if (!grown) return NULL;
        log->steps = grown;
        log->capacity = new_cap;
    }
    TraceStep *step = &log->steps[log->count];
    memset(step, 0, sizeof(TraceStep));
    step->step_index = log->count;
    log->count++;
    return step;
}

const char *token_type_name(TokenKind type) {
    switch (type) {
        case TOK_NUMBER:   return "NUMBER";
        case TOK_OPERATOR: return "OPERATOR";
        case TOK_UNARY_OP: return "UNARY_OP";
        case TOK_FUNCTION: return "FUNCTION";
        case TOK_LPAREN:   return "LPAREN";
        case TOK_RPAREN:   return "RPAREN";
        default:           return "UNKNOWN";
    }
}

const char *phase_name(EnginePhase phase) {
    switch (phase) {
        case PHASE_TOKENIZE:      return "tokenize";
        case PHASE_SHUNTING_YARD: return "shunting_yard";
        case PHASE_POSTFIX_EVAL:  return "postfix_eval";
        case PHASE_EXPR_TREE:     return "expr_tree";
        default:                  return "unknown";
    }
}
