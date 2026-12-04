# Vision Programming Language — Specification & Compiler Design (Phases 1–7)

**Language Name:** `Vision` (`.vis`)  
**Theme:** Inspired by Marvel's *Vision Quest* — focused on clarity, identity, logic, and simple, easy-to-speak keywords.  
**Implementation:** C++17, header files in `cpp/`, entry point `cpp/main.cpp`.

---

## Phase 1: Language Specification and Grammar Design

### 1.1 Keywords & Reserved Words
All keywords are short, everyday English words that are easy to speak and directly convey meaning:

| Category | Keywords | Meaning (Vision Quest Theme) |
| :--- | :--- | :--- |
| **Program & Functions** | `quest`, `func`, `giveup` | Program block (`quest`), function (`func`), return (`giveup`) |
| **Data Types** | `num`, `dec`, `char`, `text`, `truth`, `void` | Integer, Float (`dec` = decimal), Character, String, Boolean, Void |
| **Boolean Literals** | `true`, `false` | Boolean truth values |
| **Conditionals** | `if`, `else` | `if` / `else` / `else if` branching |
| **Selection** | `recall`, `trace`, `base` | `switch` / `case` / `default` (recalling memory traces) |
| **Loops** | `cycle`, `hold`, `act`, `halt`, `next` | `for` (`cycle`), `while` (`hold`), `do-while` (`act ... hold`), `break` (`halt`), `continue` (`next`) |
| **I/O** | `show`, `hear` | Output (`print`) and Input (`read`) |
| **Logical Operators** | `and`, `or`, `not` | Logical conjunction, disjunction, negation |

> Note: inside `cpp/tokens.hpp` some token *enum names* come from an earlier draft of the
> keywords (`MIND` = `func`, `GIVE` = `giveup`, `SENSE` = `if`, `SPEAK` = `show`,
> `ECHO` = `text`, `REAL` = `dec`). The keyword table `getKeywords()` maps the real
> source words to these tokens.

### 1.2 Identifiers, Literals, Operators, and Comments
- **Identifiers:** `[a-zA-Z_][a-zA-Z0-9_]*` (case-sensitive; cannot be a reserved keyword).
- **Literals:**
  - `num`: `[0-9]+` (e.g., `42`)
  - `dec`: `[0-9]+\.[0-9]+` (e.g., `3.14`)
  - `char`: `'([^'\\\n]|\\.)'` (e.g., `'V'`)
  - `text`: `"([^"\\\n]|\\.)*"` (e.g., `"Westview"`)
  - `truth`: `true` | `false`
- **Operators:**
  - Arithmetic: `+`, `-`, `*`, `/`, `%`
  - Relational: `>`, `<`, `>=`, `<=`, `==`, `!=`
  - Logical: `and`, `or`, `not`
  - Assignment: `=`, `+=`, `-=`, `*=`, `/=`
- **Comments:** Single-line `// ...` and multi-line `/* ... */`.
- **Delimiters:** `{`, `}`, `(`, `)`, `[`, `]`, `;`, `,`, `:`

### 1.3 Formal Grammar (BNF)

```bnf
<program>      ::= "quest" <IDENT> "{" <decl_or_stmt>* "}"
<decl_or_stmt> ::= <func_decl> | <stmt>
<func_decl>    ::= "func" <type> <IDENT> "(" <param_list>? ")" <block>
<param_list>   ::= <param> ( "," <param> )*
<param>        ::= <type> <IDENT>
<type>         ::= "num" | "dec" | "char" | "text" | "truth" | "void"

<block>        ::= "{" <stmt>* "}"
<stmt>         ::= <var_decl> | <arr_decl> | <assign_stmt> | <if_stmt>
                 | <recall_stmt> | <hold_stmt> | <act_hold_stmt> | <cycle_stmt>
                 | <giveup_stmt> | <halt_stmt> | <next_stmt>
                 | <show_stmt> | <hear_stmt> | <expr_stmt> | <block>

<var_decl>     ::= <type> <IDENT> ( "=" <expr> )? ";"
<arr_decl>     ::= <type> <IDENT> "[" <INT_LIT>? "]" ( "=" "{" <expr_list>? "}" )? ";"
<assign_stmt>  ::= <lvalue> ( "=" | "+=" | "-=" | "*=" | "/=" ) <expr> ";"
<lvalue>       ::= <IDENT> ( "[" <expr> "]" )?

<if_stmt>      ::= "if" "(" <expr> ")" <block> ( "else" ( <if_stmt> | <block> ) )?
<recall_stmt>  ::= "recall" "(" <expr> ")" "{" <trace_clause>* "}"
<trace_clause> ::= ( "trace" <expr> | "base" ) ":" <stmt>*

<hold_stmt>    ::= "hold" "(" <expr> ")" <block>
<act_hold_stmt>::= "act" <block> "hold" "(" <expr> ")" ";"
<cycle_stmt>   ::= "cycle" "(" <cycle_init>? ";" <expr>? ";" <cycle_step>? ")" <block>
<cycle_init>   ::= <type> <IDENT> "=" <expr> | <lvalue> <assign_op> <expr>
<cycle_step>   ::= <lvalue> <assign_op> <expr>

<giveup_stmt>  ::= "giveup" <expr>? ";"
<halt_stmt>    ::= "halt" ";"
<next_stmt>    ::= "next" ";"
<show_stmt>    ::= "show" "(" <expr_list>? ")" ";"
<hear_stmt>    ::= "hear" "(" <lvalue> ")" ";"
<expr_stmt>    ::= <expr> ";"
<expr_list>    ::= <expr> ( "," <expr> )*

<expr>         ::= <or_expr>
<or_expr>      ::= <and_expr> ( "or" <and_expr> )*
<and_expr>     ::= <eq_expr> ( "and" <eq_expr> )*
<eq_expr>      ::= <rel_expr> ( ( "==" | "!=" ) <rel_expr> )*
<rel_expr>     ::= <add_expr> ( ( ">" | "<" | ">=" | "<=" ) <add_expr> )*
<add_expr>     ::= <mul_expr> ( ( "+" | "-" ) <mul_expr> )*
<mul_expr>     ::= <unary> ( ( "*" | "/" | "%" ) <unary> )*
<unary>        ::= ( "-" | "not" ) <unary> | <primary>
<primary>      ::= <literal> | <IDENT> | <IDENT> "[" <expr> "]"
                 | <IDENT> "(" <expr_list>? ")" | "(" <expr> ")"
```

### 1.4 Operator Precedence & Associativity (Lowest to Highest)
1. `or` (left-associative)
2. `and` (left-associative)
3. `==`, `!=` (left-associative)
4. `>`, `<`, `>=`, `<=` (left-associative)
5. `+`, `-` (left-associative)
6. `*`, `/`, `%` (left-associative)
7. Unary `-`, `not` (right-associative)
8. Primary: literals, identifiers, `arr[idx]`, `call(...)`, `(expr)`

### 1.5 Ambiguity Resolution, Left-Recursion Elimination & Left-Factoring
- **Dangling-Else Resolution:** Vision requires braced blocks `{ ... }` for `if` and `else` bodies, so every `else` belongs to exactly one `if`. This removes the classic dangling-else shift/reduce ambiguity by design.
- **Left-Recursion Elimination:** Left-recursive expression rules (`E -> E + T | T`) are transformed into right-recursive LL(1) rules (`E -> T E'`, `E' -> + T E' | - T E' | ε`). In the parser each `E'` loop is a `while` loop (e.g. `parseAdditive()`), which keeps left associativity.
- **Left-Factoring:** Statements starting with `<IDENT>` (assignment vs. function call vs. array access) share the same prefix. The parser first reads an expression and then looks at the next token (`=`, `+=`, ... or `;`) to decide.

### 1.6 Chomsky Hierarchy Classification
Vision's syntax is a **Type-2 Context-Free Grammar (CFG)** because:
- Every production has a single non-terminal on the LHS (`A -> α`).
- Nested constructs (`{ ... }`, `( ... )`, nested `if`/`cycle`/`hold`) need a pushdown stack, so they cannot be recognized by a Type-3 Regular Grammar / Finite Automaton.
- Context-sensitive rules (type checking, scope rules, declare-before-use) are checked in Phase 4 (Semantic Analysis), not by the CFG itself.

### 1.7 Language Rules (Semantics)
- A program is one `quest Name { ... }` block. Functions (`func`) are declared inside it.
- Functions can use only their parameters and their own local variables (no access to `quest`-level variables).
- Variables are block-scoped. An inner block may declare a variable with the same name as an outer one (shadowing); the outer variable is not changed.
- `if`, `hold`, `act-hold` and `cycle` conditions must be of type `truth`.
- `num` values are automatically widened to `dec` when needed (`dec d = 5;`). `num / num` is integer division.
- `recall` works on `num`, `char` or `text`. Like C, a `trace` falls through to the next one unless it ends with `halt`.
- A non-`void` function must reach `giveup <value>;` on every path.

### 1.8 Overall Compiler Architecture
```
Source (.vis)
   │
   ▼
[Phase 2: Lexer (Two-Buffer + DFA)] ──► Tokens
   │
   ▼
[Phase 3: LL(1) Recursive-Descent Parser] ──► AST
   │
   ▼
[Phase 4: Semantic Analyzer + DAG] ───► Checked AST + Symbol Table + SDT Trace + DAG
   │
   ▼
[Phase 5: TAC Generator] ─────────────► Three-Address Code (TAC)
   │
   ▼
[Phase 6: Optimizer (CFG/CSE/DCE/Loop/Global/DAG)] ► Optimized TAC
   │
   ▼
[Phase 7: Target Codegen] ────────────► VisionASM Target Code ──► [VisionVM]
```

---

## Phase 2: Lexical Analysis (`cpp/tokens.hpp`, `cpp/lexer.hpp`)
- **Input Buffering:** `InputBuffer` implements a two-buffer sentinel (`\0`) scheme.
- **Regular Expressions & FSM:**
  - `IDENT / KEYWORD`: `[a-zA-Z_][a-zA-Z0-9_]*` (keywords found with the `getKeywords()` lookup table).
  - `INT_LIT`: `[0-9]+`, `REAL_LIT`: `[0-9]+\.[0-9]+`.
  - `TEXT_LIT` / `CHAR_LIT`: quote-delimited with escape sequences (`\n`, `\t`, `\\`, `\"`, `\'`).
  - `OP`: `+=`, `-=`, `*=`, `/=`, `>=`, `<=`, `==`, `!=`, `+`, `-`, `*`, `/`, `%`, `>`, `<`, `=`.
- **Lexical Errors:** Unterminated strings/chars/comments, malformed reals (`3.`), and invalid characters are reported with exact `line:column`. See `Test/error_lexical.vis`.

---

## Phase 3: Syntax Analysis (`cpp/parser.hpp`, `cpp/grammar_tools.hpp`, `cpp/lr_tables.hpp`)
- **Recursive Descent LL(1) Parser:** one function per grammar rule, with panic-mode recovery that skips to `;`, `}` or a statement keyword. See `Test/error_syntax.vis`.
- **LL(1) theory (`grammar_tools.hpp`):** left-recursion elimination and left factoring of the expression grammar, `FIRST`/`FOLLOW` sets and the LL(1) parsing table `M[A, a]` (0 conflicts → the grammar is LL(1)).
- **Bottom-up theory (`lr_tables.hpp`)** on the classic grammar `E -> E + T | T`, `T -> T * F | F`, `F -> ( E ) | id`:
  - **LR(0):** canonical collection of LR(0) item sets (12 states, CLOSURE/GOTO) and the LR(0) table. It has 2 shift/reduce conflicts (`s8/r2`, `s8/r1`), so the grammar is **not** LR(0).
  - **SLR(1):** same states, reduce `A -> α` only on `FOLLOW(A)` → 0 conflicts.
  - **CLR(1):** canonical LR(1) item sets with lookaheads (22 states) and the CLR(1) table → 0 conflicts.
  - **LALR(1):** LR(1) states with the same core are merged (22 → 12 states) → 0 conflicts.
  - **Shift-reduce parsing:** full stack/input/action trace of `id + id * id` with the SLR(1) table.
  - **Operator-precedence parsing:** precedence relation table (`<`, `>`, `=`) and a parse trace of `id + id * id`.
- Run `./vision --grammar` to print all of this without a source file (also printed by `--phases`).

---

## Phase 4: Syntax-Directed Translation & Semantic Analysis (`cpp/semantic.hpp`)
- **Symbol Table & Scopes:** Nested `Scope` chain (`global -> func -> block/loop`). Detects undeclared and redeclared identifiers.
- **Type Checking & Conversion:** Checks assignments, conditions (`truth`), array indices (`num`) and `giveup` values; widens `num -> dec`.
- **Function Return Check:** a non-`void` `func` must return on every path (`if` needs both branches to return).
- **Overloading:** `func` overloading by parameter types (name mangling `name__t1_t2`) and `+` operator overloading (`num + num`, `dec + dec`, `text + text`).
- **AST, SDT & Expression DAG:** `ExpressionDAGBuilder` builds a shared DAG for expressions. `sdtTrace` logs S-attributed (computed from children, e.g. expression types) and L-attributed (inherited from context, e.g. declared types) evaluations. Both are printed with `--phases`.
- See `Test/error_semantic.vis` for every error kind.

---

## Phase 5: Intermediate Code Generation (`cpp/tac.hpp`)
Translates all constructs into Three-Address Code (`TACInstr`):
- `ASSIGN`, `BINOP`, `UNARY`
- `LABEL`, `GOTO`, `IF_FALSE`, `IF_TRUE`
- `FUNC_BEGIN`, `FUNC_END`, `PARAM`, `CALL`, `RETURN`
- `ARR_ALLOC`, `ARR_STORE`, `ARR_LOAD`
- `SHOW`, `ASK`, `ASK_ARR`

Shadowed variables get a unique TAC name (`x__1`) so an inner `x` never overwrites an outer `x`. See `Test/scope_demo.vis`.

---

## Phase 6: Code Optimization (`cpp/optimizer.hpp`, `cpp/dag.hpp`)
Runs 3 rounds of the passes below and prints the original and optimized TAC (with a log line for each pass that changed something):
- **Basic Blocks & CFG:** Splits TAC at leaders/jumps and links successor blocks (printed as `B0 -> B4, B1`).
- **Constant Folding:** Evaluates constant expressions at compile time (e.g., `2 * 3 + 4` -> `10`).
- **Constant & Copy Propagation:** Substitutes known constants and copies within basic blocks.
- **Common Subexpression Elimination (CSE):** Reuses an earlier result of the same expression, and forgets it as soon as one of its operands is changed.
- **Strength Reduction (Machine-Dependent):** `x * 2 -> x + x`, `x * 1 -> x`, `x + 0 -> x`.
- **Dead-Code Elimination (DCE):** Removes unused compiler temporaries.
- **Loop Optimization (loop-invariant code motion):** A loop is found from a back edge (a jump to a label above it); the loop body runs from that label to the last jump back to it. `t = x op y` is invariant when `x` and `y` are constants or are never changed inside the loop; such instructions are moved in front of the loop label so they run once. `/` and `%` are not moved (they could fail on zero even when the loop body never runs).
- **Global Optimization (across basic blocks):** removes unreachable code after `goto`/`return`, jumps to the very next label, and labels that no jump uses (this joins basic blocks, so the local passes can do more in the next round).
- **DAG-based Optimization:** each straight-line block of the ORIGINAL TAC is turned into a DAG (cut at labels, jumps, `hear`, calls and array accesses). Leaves are starting values (`a0`, `5`), inner nodes are operators, and each node lists the names that hold its value. A shared node is a repeated expression that only needs to be computed once.

See `Test/optimizer_demo.vis` and `Test/loop_demo.vis` (run with `--phases`).

---

## Phase 7: Target Code Generation (`cpp/codegen.hpp`, `cpp/vm.hpp`)
- **Register Allocation:** `R0`–`R7` register descriptor with round-robin eviction. When a temporary loses its register it is saved to memory first (spill), temporaries used after a label/jump/call are also kept in memory, and the registers of the current instruction's operands are pinned so they are not reused mid-instruction.
- **Instruction Selection & Cost Model:** Each `VisionASM` opcode has a cycle cost (`MOV/ADD/SUB=1`, `LOAD/STORE/JZ/PUSH/OUT/IN=2`, `MUL/ALOAD/ASTORE=3`, `DIV/MOD/CALL=4`).
- **DAG-based Code Generation:** for every block DAG of the optimized TAC, each operator node is computed once (children before parents), temporaries stay in registers and only changed variables are stored. Variables whose old value is still used in the block are stored last. This is printed as a separate listing per block; `VisionVM` runs the linear code.
- **Execution:** `VisionVM` simulates registers, memory, arrays and a call stack. It reports runtime errors (division by zero, array index out of range, step limit for endless loops) as `RuntimeError: ...`.
