# Mathematical Expression Engine – Interactive DSA Visualizer

A hybrid **C11 + HTML5/CSS3/JS** educational application where all data structures and algorithms are implemented manually in C11 and served via a lightweight C11 HTTP/JSON server to an interactive developer-style visualizer.

## Architecture

- **Core DSA Engine (`src/`, `include/`)**:
  - `stack.c`: Manual `TokenStack`, `DoubleStack`, and `NodeStack` (`init`, `push`, `pop`, `peek`, `is_empty`, `is_full`).
  - `tokenizer.c`: Lexical scanner for multi-digit numbers, decimals, operators (`+`, `-`, `*`, `/`, `^`), unary operators (`u-`, `u+`), parentheses, and functions (`sqrt`, `sin`, `cos`, `tan`, `log`, `ln`, `abs`).
  - `shunting_yard.c`: Dijkstra's Shunting Yard algorithm with precedence, associativity, unary operators, functions, and full step-by-step trace logging.
  - `evaluator.c`: IEEE-754 `double` postfix evaluator with domain & division-by-zero checks and step-by-step trace logging.
  - `expr_tree.c`: AST builder (`NodeStack`) and manual Preorder, Inorder, and Postorder traversals.
  - `json.c` & `http_server.c`: Lightweight C11 JSON serializer/parser and Winsock2/POSIX HTTP server.
- **Frontend (`public/`)**:
  - Interactive scientific calculator keypad, keyboard/paste support, live token stream, animated operator & operand stacks, SVG expression tree with traversal animation, and clickable execution trace log.

## Build & Run (Windows + GCC in VS Code)

1. Open this folder in Visual Studio Code.
2. Ensure MinGW-w64 `gcc` is installed and on your `PATH`.
3. Press `Ctrl+Shift+B` (or run `build.bat`) to compile `build/math_engine.exe`.
4. Run `build\math_engine.exe 8080 public` (or run the VS Code task **Run C11 Engine Server**).
5. Open `http://127.0.0.1:8080` in your browser.

## Deploy to Netlify

The Netlify build compiles the C11 engine for its Linux runtime, publishes the
`public/` frontend, and packages the compiled engine with the serverless
functions.

1. Push this repository to GitHub and import it in Netlify using **Add new
   site → Import an existing project**.
2. Keep the build settings from `netlify.toml` (build command
   `bash netlify/build.sh`, publish directory `public`).
3. Deploy. Netlify rebuilds the C engine and functions on each push.

The `/api/health` and `/api/evaluate` routes are handled by Netlify Functions;
no separate C server or environment variables are needed.

### Quick CLI Self-Test Mode
```powershell
.\build\math_engine.exe --eval "3 + 4 * 2 / (1 - 5)^2"
```
