#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_EXPR_LEN      1024
#define MAX_TOKENS        512
#define MAX_STACK_SIZE    256
#define MAX_TRACE_STEPS   1024
#define MAX_LEXEME_LEN    64
#define MAX_DESC_LEN      256
#define MAX_ERROR_LEN     256
#define MAX_TREE_NODES    512

typedef enum {
    TOK_NUMBER = 0,
    TOK_OPERATOR,
    TOK_UNARY_OP,
    TOK_FUNCTION,
    TOK_LPAREN,
    TOK_RPAREN
} TokenKind;

typedef struct {
    TokenKind type;
    char lexeme[MAX_LEXEME_LEN];
    double value;       /* Used when type == TOK_NUMBER */
    int start_pos;      /* Start index in original input string */
    int end_pos;        /* End index (exclusive) in original input string */
} Token;

typedef struct {
    Token items[MAX_TOKENS];
    int count;
} TokenList;

typedef enum {
    PHASE_TOKENIZE = 0,
    PHASE_SHUNTING_YARD,
    PHASE_POSTFIX_EVAL,
    PHASE_EXPR_TREE
} EnginePhase;

typedef struct {
    int step_index;
    EnginePhase phase;
    char action[48];
    char description[MAX_DESC_LEN];
    char current_token[MAX_LEXEME_LEN];

    /* Snapshot of Operator Stack (lexemes) */
    char op_stack[MAX_STACK_SIZE][MAX_LEXEME_LEN];
    int op_stack_size;

    /* Snapshot of Postfix Output Queue (lexemes) */
    char output_queue[MAX_TOKENS][MAX_LEXEME_LEN];
    int output_queue_size;

    /* Snapshot of Operand Stack (doubles) */
    double val_stack[MAX_STACK_SIZE];
    int val_stack_size;

    bool has_intermediate_result;
    double intermediate_result;
} TraceStep;

typedef struct {
    TraceStep *steps;
    int count;
    int capacity;
} TraceLog;

void trace_log_init(TraceLog *log);
void trace_log_free(TraceLog *log);
TraceStep *trace_log_next(TraceLog *log);

const char *token_type_name(TokenKind type);
const char *phase_name(EnginePhase phase);

#endif /* COMMON_H */
