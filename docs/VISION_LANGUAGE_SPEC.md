# Vision Programming Language — Specification & Compiler Design (Phases 1–7)

**Language Name:** `Vision` (`.vis`)  
**Theme:** Inspired by Marvel's *Vision Quest* — focused on clarity, identity, logic, and simple, easy-to-speak keywords.

---

## Phase 1: Language Specification and Grammar Design

### 1.1 Keywords & Reserved Words
All keywords are short, everyday English words (1–2 syllables) that are easy to speak and directly convey meaning:

| Category | Keywords | Meaning (Vision Quest Theme) |
| :--- | :--- | :--- |
| **Program & Functions** | `quest`, `mind`, `give` | Program entry block (`quest`), function (`mind` — Mind Stone), return (`give`) |
| **Data Types** | `num`, `real`, `char`, `echo`, `truth`, `void` | Integer, Float (`real` = becoming human), Character, String (`echo` = memory echo), Boolean (`truth`), Void (`void` = erased memory) |
| **Boolean Literals** | `true`, `false` | Boolean truth values |
| **Conditionals** | `sense`, `else` | `if` / `else` branching (Vision sensing conditions) |
| **Selection** | `recall`, `trace`, `base` | `switch` / `case` / `default` (recalling memory traces) |
| **Loops** | `cycle`, `hold`, `act`, `halt`, `next` | `for` (`cycle`), `while` (`hold`), `do-while` (`act ... hold`), `break` (`halt`), `continue` (`next`) |
| **I/O** | `speak`, `hear` | Output (`print`) and Input (`read`) |
| **Logical Operators** | `and`, `or`, `not` | Logical conjunction, disjunction, negation |

### 1.2 Identifiers, Literals, Operators, and Comments
- **Identifiers:** `[a-zA-Z_][a-zA-Z0-9_]*` (case-sensitive; cannot be a reserved keyword).
- **Literals:**
  - `num`: `[0-9]+` (e.g., `42`)
  - `real`: `[0-9]+\.[0-9]+` (e.g., `3.14`)
  - `char`: `'([^'\\\n]|\\.)'` (e.g., `'V'`)
  - `text`: `"([^"\\\n]|\\.)*"` (e.g., `"Westview"`)
  - `flag`: `true` | `false`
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

<giveup_stmt>  ::= "giveup" <expr>? ";"
<halt_stmt>    ::= "halt" ";"
<next_stmt>    ::= "next" ";"
<show_stmt>    ::= "show" "(" <expr_list>? ")" ";"
<hear_stmt>    ::= "hear" "(" <lvalue> ")" ";"
<expr_stmt>    ::= <expr> ";"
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
- **Dangling-Else Resolution:** Vision enforces braced blocks `{ ... }` for `check` and `else` bodies, completely eliminating the classic dangling-else shift/reduce ambiguity by design.
- **Left-Recursion Elimination:** Left-recursive expression rules (`E -> E + T | T`) are transformed into right-recursive LL(1) rules (`E -> T E'`, `E' -> + T E' | - T E' | ε`).
- **Left-Factoring:** Statement prefixes starting with `<IDENT>` (assignment vs. function call vs. array access) are factored using lookahead on `(`, `[`, or assignment operators.

### 1.6 Chomsky Hierarchy Classification
Vision's syntax is classified as a **Type-2 Context-Free Grammar (CFG)** because:
- Every production has a single non-terminal on the LHS (`A -> α`).
- Nested constructs (`{ ... }`, `( ... )`, nested `check`/`for`/`while`) require a pushdown stack (cannot be recognized by a Type-3 Regular Grammar / Finite Automaton).
- Context-sensitive constraints (type checking, scope rules, declaration-before-use) are enforced in Phase 4 (Semantic Analysis) rather than the CFG itself.

### 1.7 Overall Compiler Architecture
```
Source (.vis)
   │
   ▼
[Phase 2: Lexer (Two-Buffer + DFA)] ──► Tokens
   │
   ▼
[Phase 3: LL(1) Parser] ──────────────► AST
   │
   ▼
[Phase 4: Semantic Analyzer + DAG] ───► Validated AST + Symbol Table + DAG
   │
   ▼
[Phase 5: TAC Generator] ─────────────► Three-Address Code (TAC)
   │
   ▼
[Phase 6: Optimizer (CFG/CSE/DCE)] ───► Optimized TAC
   │
   ▼
[Phase 7: Target Codegen] ────────────► VisionASM Target Code ──► [VisionVM]
```

---

## Phase 2: Lexical Analysis
- **Input Buffering:** `InputBuffer` implements a two-buffer sentinel (`\0`) scheme in `vision/lexer.py`.
- **Regular Expressions & FSM:**
  - `IDENT / KEYWORD`: `[a-zA-Z_][a-zA-Z0-9_]*` (keywords matched via `KEYWORDS` lookup table).
  - `INT_LIT`: `[0-9]+`, `REAL_LIT`: `[0-9]+\.[0-9]+`.
  - `TEXT_LIT` / `CHAR_LIT`: quote-delimited with escape sequence handling (`\n`, `\t`, `\\`, `\"`, `\'`).
  - `OP`: `+=`, `-=`, `*=`, `/=`, `>=`, `<=`, `==`, `!=`, `+`, `-`, `*`, `/`, `%`, `>`, `<`, `=`.
- **Lexical Errors:** Unterminated strings/chars/comments, malformed reals (`3.`), and invalid characters are recorded with exact `line:column` coordinates.

---

## Phase 3: Syntax Analysis
- **Recursive Descent LL(1) Parser:** Implemented in `vision/parser.py` with panic-mode synchronization on `;`, `}`, and statement keywords.
- **Grammar Theory Demonstrator:** `vision/grammar_tools.py` programmatically computes and prints:
  - `FIRST` and `FOLLOW` sets
  - `LL(1)` parsing table
  - `LR(0)` / `SLR(1)` canonical item sets and `GOTO` transitions

---

## Phase 4: Syntax-Directed Translation & Semantic Analysis
- **Symbol Table & Scopes:** Nested `Scope` chain (`global -> task -> block/loop`). Detects undeclared and redeclared identifiers.
- **Type Checking & Conversion:** Enforces type compatibility across assignments, conditions (`flag`), array indices (`num`), and `return` statements; performs implicit widening `num -> real`.
- **Overloading:** Supports `task` overloading by parameter type signature (name mangling `name__t1_t2`) and `+` operator overloading (`num + num`, `real + real`, `text + text`).
- **AST & Expression DAG:** `ExpressionDAGBuilder` constructs a deduplicated DAG for expressions; `sdt_trace` logs S-attributed and L-attributed evaluations.

---

## Phase 5: Intermediate Code Generation (TAC)
Translates all constructs into Three-Address Code (`TACInstr`):
- `ASSIGN`, `BINOP`, `UNARY`
- `LABEL`, `GOTO`, `IF_FALSE`, `IF_TRUE`
- `FUNC_BEGIN`, `FUNC_END`, `PARAM`, `CALL`, `RETURN`
- `ARR_ALLOC`, `ARR_STORE`, `ARR_LOAD`
- `SHOW`, `ASK`, `ASK_ARR`

---

## Phase 6: Code Optimization
Implemented in `vision/optimizer.py`:
- **Basic Blocks & CFG:** Splits TAC at leaders/jumps and links successor blocks.
- **Constant Folding:** Evaluates constant expressions at compile time (e.g., `2 + 3 * 4` -> `14`).
- **Constant & Copy Propagation:** Substitutes known constants and copies within basic blocks.
- **Common Subexpression Elimination (CSE):** Reuses previously computed expressions.
- **Strength Reduction (Machine-Dependent):** `x * 2 -> x + x`, `x * 1 -> x`, `x + 0 -> x`.
- **Dead-Code Elimination (DCE):** Removes unused compiler temporaries.

---

## Phase 7: Target Code Generation (`VisionASM`)
Implemented in `vision/codegen.py` and executed by `vision/vm.py`:
- **Register Allocation:** `R0`–`R7` register descriptor with round-robin spill eviction.
- **Instruction Selection & Cost Model:** Each `VisionASM` opcode has an explicit cycle cost (`MOV=1`, `ADD/SUB=1`, `LOAD/STORE=2`, `MUL=3`, `DIV/MOD=4`, `CALL=4`).
- **Execution:** `VisionVM` simulates registers, memory, arrays, and call stack to run the compiled target code.
