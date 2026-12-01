# Vision (`visionlang`)

A custom programming language and complete 7-phase **C++17** compiler inspired by Marvel's *Vision Quest*, built for Compiler Construction.

## Features & Keywords
Vision uses short, easy-to-speak keywords:

| Category | Keywords |
| :--- | :--- |
| **Program & Functions** | `quest`, `func`, `giveup` |
| **Data Types** | `num` (int), `dec` (float), `char`, `text` (string), `truth` (bool), `void` |
| **Boolean Literals** | `true`, `false` |
| **Conditionals & Selection** | `if`, `else`, `recall` (switch), `trace` (case), `base` (default) |
| **Loops & Control** | `cycle` (for), `hold` (while), `act ... hold` (do-while), `halt` (break), `next` (continue) |
| **I/O & Logical** | `show(...)`, `hear(...)`, `and`, `or`, `not` |

## Compiler Architecture (Phases 1–7)
| Phase | Description | Implementation |
| :---: | :--- | :--- |
| **1** | Language Specification, BNF Grammar, Chomsky Hierarchy | [docs/VISION_LANGUAGE_SPEC.md](docs/VISION_LANGUAGE_SPEC.md) |
| **2** | Lexical Analysis (Two-buffer sentinel + DFA/FSM) | [cpp/tokens.hpp](cpp/tokens.hpp), [cpp/lexer.hpp](cpp/lexer.hpp) |
| **3** | Syntax Analysis (LL(1) Recursive Descent + FIRST/FOLLOW) | [cpp/ast.hpp](cpp/ast.hpp), [cpp/parser.hpp](cpp/parser.hpp), [cpp/grammar_tools.hpp](cpp/grammar_tools.hpp) |
| **4** | Semantic Analysis, Symbol Table, SDT & Expression DAG | [cpp/semantic.hpp](cpp/semantic.hpp) |
| **5** | Intermediate Code Generation (Three-Address Code / TAC) | [cpp/tac.hpp](cpp/tac.hpp) |
| **6** | Code Optimization (CFG, Folding, Propagation, CSE, DCE) | [cpp/optimizer.hpp](cpp/optimizer.hpp) |
| **7** | Target Code Generation (`VisionASM`) & `VisionVM` | [cpp/codegen.hpp](cpp/codegen.hpp), [cpp/vm.hpp](cpp/vm.hpp), [cpp/main.cpp](cpp/main.cpp) |

## Project Structure
```text
.
├── cpp/                        # C++17 compiler & VisionVM (heap linked lists, zero STL containers)
├── docs/
│   └── VISION_LANGUAGE_SPEC.md # Formal grammar & phase documentation
├── Test/
│   └── program.vis             # Sample Vision program
├── Makefile
└── README.md
```

## Build & Run
```bash
# Build the compiler
make

# Compile and execute the test program
./vision Test/program.vis --run

# Print all 7 compiler phases and execute
./vision Test/program.vis --phases --run
# or simply:
make run
```
