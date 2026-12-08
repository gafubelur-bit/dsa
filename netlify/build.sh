#!/usr/bin/env bash
set -euo pipefail

mkdir -p netlify/functions

gcc -std=c11 -Wall -Wextra -O2 -Iinclude \
  src/main.c \
  src/common.c \
  src/stack.c \
  src/tokenizer.c \
  src/shunting_yard.c \
  src/evaluator.c \
  src/expr_tree.c \
  src/json.c \
  src/engine_api.c \
  src/http_server.c \
  -static -o netlify/functions/engine -lm
