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
| **3** | Syntax Analysis (Recursive Descent, FIRST/FOLLOW, LL(1) table, LR(0)/SLR(1)/CLR(1)/LALR(1) tables, shift-reduce & operator-precedence parsing) | [cpp/ast.hpp](cpp/ast.hpp), [cpp/parser.hpp](cpp/parser.hpp), [cpp/grammar_tools.hpp](cpp/grammar_tools.hpp), [cpp/lr_tables.hpp](cpp/lr_tables.hpp) |
| **4** | Semantic Analysis, Symbol Table, SDT & Expression DAG | [cpp/semantic.hpp](cpp/semantic.hpp) |
| **5** | Intermediate Code Generation (Three-Address Code / TAC) | [cpp/tac.hpp](cpp/tac.hpp) |
| **6** | Code Optimization (CFG, Folding, Propagation, CSE, DCE, Strength Reduction, Loop-Invariant Code Motion, Global Optimization, DAG-based Optimization) | [cpp/optimizer.hpp](cpp/optimizer.hpp), [cpp/dag.hpp](cpp/dag.hpp) |
| **7** | Target Code Generation (`VisionASM`, register allocation, cost model, DAG-based code generation) & `VisionVM` | [cpp/codegen.hpp](cpp/codegen.hpp), [cpp/vm.hpp](cpp/vm.hpp), [cpp/main.cpp](cpp/main.cpp) |

## Project Structure
```text
.
├── cpp/                        # C++17 compiler & VisionVM (heap linked lists, zero STL containers)
├── docs/
│   ├── VISION_LANGUAGE_SPEC.md # Formal grammar & phase documentation
│   └── screenshots/            # Terminal captures used in this README
├── Test/
│   ├── program.vis             # Main sample program (all features)
│   ├── input_demo.vis          # hear (input) + show (output)
│   ├── optimizer_demo.vis      # Phase 6 demo: folding, propagation, CSE, strength reduction, DAG
│   ├── loop_demo.vis           # Phase 6 demo: loop-invariant code motion, global optimization
│   ├── scope_demo.vis          # Variable shadowing in nested blocks
│   ├── error_lexical.vis       # Expected lexical errors
│   ├── error_syntax.vis        # Expected syntax errors
│   └── error_semantic.vis      # Expected semantic errors
├── Makefile
└── README.md
```

## Build & Run (Linux / macOS)
Prerequisites: `g++` (C++17), `make`, `git`.
```bash
# Ubuntu / Debian
sudo apt update && sudo apt install -y g++ make git
# Fedora:  sudo dnf install -y gcc-c++ make git
# macOS:   xcode-select --install

g++ --version            # check the compiler
git clone https://github.com/theajmalrazaq/visionlang.git
cd visionlang
```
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

## Build & Run on Windows

### 1. Install a C++ compiler (one time)
You need `g++` with C++17 support. The easiest option is **MSYS2**:
1. Download and install MSYS2 from <https://www.msys2.org>.
2. Open the **MSYS2 UCRT64** terminal and run:
   ```bash
   pacman -S mingw-w64-ucrt-x86_64-gcc
   ```
3. Add `C:\msys64\ucrt64\bin` to your Windows **PATH** (Start → "Edit the system environment variables" → Environment Variables → Path → New).
4. Open a **new** terminal and check: `g++ --version`

### 2. Git Bash
```bash
cd ~/Desktop/CC/Project/visionlang        # go to the project folder

# Build (creates vision.exe)
g++ -std=c++17 -O2 -Wall -Icpp cpp/main.cpp -o vision.exe

# Run the sample program
./vision.exe Test/program.vis --run

# Show all 7 compiler phases, then run
./vision.exe Test/program.vis --phases --run

# Save the long phase output to a file
./vision.exe Test/program.vis --phases --run > phases.txt
```
If `make` is installed (`pacman -S mingw-w64-ucrt-x86_64-make`), you can also use `mingw32-make` and `mingw32-make run`.

### 3. PowerShell
```powershell
cd C:\Users\<YourName>\Desktop\CC\Project\visionlang

# Build (creates vision.exe)
g++ -std=c++17 -O2 -Wall -Icpp cpp\main.cpp -o vision.exe

# Run the sample program
.\vision.exe Test\program.vis --run

# Show all 7 compiler phases, then run
.\vision.exe Test\program.vis --phases --run

# Save the long phase output to a file
.\vision.exe Test\program.vis --phases --run | Out-File phases.txt
```

### 4. Try the other test programs
| Command | What you should see |
| :--- | :--- |
| `./vision.exe Test/program.vis --run` | `Identity restored: White Vision`, `V`, `98.5`, `Mind stone online`, `Mode: Quest`, `40`, `40`, `2`, `2`, `13` |
| `./vision.exe Test/input_demo.vis --run` | Asks for age and name (type them and press Enter) |
| `./vision.exe Test/optimizer_demo.vis --phases --run` | Type `3`, `4`, `10` → prints `10 7 7 6 4 14`; compare *ORIGINAL TAC* with *Optimized TAC* |
| `./vision.exe Test/loop_demo.vis --phases --run` | Type `2`, `3` → prints `40 6 0`; Phase 6 shows *Loop Optimization* (`t2 = a * k` moved before the loop) |
| `./vision.exe Test/scope_demo.vis --run` | `99 1 0 1 7` (one per line) |
| `./vision.exe --grammar` | Phase 3 theory: FIRST/FOLLOW, LL(1) table, LR(0)/SLR(1)/CLR(1)/LALR(1) item sets & tables, shift-reduce and operator-precedence traces |
| `./vision.exe Test/error_lexical.vis --run` | 2 × `LexicalError` |
| `./vision.exe Test/error_syntax.vis --run` | 2 × `SyntaxError` |
| `./vision.exe Test/error_semantic.vis --run` | 7 × `SemanticError` |

In PowerShell, use `.\vision.exe` and `Test\...` instead of `./vision.exe` and `Test/...`.

### Command-line options
| Option | Meaning |
| :--- | :--- |
| `--run` | Run the compiled program in VisionVM |
| `--phases` | Print the output of every compiler phase (tokens, grammar theory, symbol table, SDT trace, DAG, TAC, CFG, block DAGs, optimized TAC, VisionASM, DAG-based code) |
| `--grammar` | Print only the Phase 3 parsing theory (no `.vis` file needed) |

## Screenshots
Terminal captures from real runs of the compiler (Git Bash on Windows looks the same).

**Build and run the sample program**

![Build and run](docs/screenshots/01_build_and_run.png)

**Input with `hear()`**

![Input demo](docs/screenshots/02_input_demo.png)

**Lexical, syntax and semantic error detection**

![Errors](docs/screenshots/03_errors.png)

**Phase 3 – SLR(1) and LALR(1) parsing tables** (`./vision.exe --grammar`)

![SLR and LALR tables](docs/screenshots/04_slr_lalr_tables.png)

**Phase 3 – Shift-reduce parsing and operator-precedence parsing**

![Shift-reduce parse](docs/screenshots/05_shift_reduce.png)

**Phase 6 – Loop-invariant code motion and global optimization**

![Optimization](docs/screenshots/06_optimization.png)

**Phase 6/7 – Block DAGs and DAG-based code generation**

![DAG](docs/screenshots/07_dag.png)

**Demo programs**

![Demo programs](docs/screenshots/08_tests.png)

### Common problems
- **`g++: command not found`** – the compiler folder is not in PATH, or the terminal was opened before you changed PATH. Open a new terminal.
- **PowerShell says `vision.exe` is not recognized** – write `.\vision.exe`, not `vision.exe`.
- **The program waits and prints nothing** – it is waiting for input from `hear(...)`. Type a value and press Enter.
