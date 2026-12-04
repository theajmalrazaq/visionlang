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
│   ├── program.vis             # Main sample program (all features)
│   ├── input_demo.vis          # hear (input) + show (output)
│   ├── optimizer_demo.vis      # Phase 6 demo: folding, propagation, CSE, strength reduction
│   ├── scope_demo.vis          # Variable shadowing in nested blocks
│   ├── error_lexical.vis       # Expected lexical errors
│   ├── error_syntax.vis        # Expected syntax errors
│   └── error_semantic.vis      # Expected semantic errors
├── Makefile
└── README.md
```

## Build & Run (Linux / macOS)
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
| `./vision.exe Test/scope_demo.vis --run` | `99 1 0 1 7` (one per line) |
| `./vision.exe Test/error_lexical.vis --run` | 2 × `LexicalError` |
| `./vision.exe Test/error_syntax.vis --run` | 2 × `SyntaxError` |
| `./vision.exe Test/error_semantic.vis --run` | 7 × `SemanticError` |

In PowerShell, use `.\vision.exe` and `Test\...` instead of `./vision.exe` and `Test/...`.

### Command-line options
| Option | Meaning |
| :--- | :--- |
| `--run` | Run the compiled program in VisionVM |
| `--phases` | Print the output of every compiler phase (tokens, FIRST/FOLLOW, symbol table, SDT trace, DAG, TAC, CFG, optimized TAC, VisionASM) |

### Common problems
- **`g++: command not found`** – the compiler folder is not in PATH, or the terminal was opened before you changed PATH. Open a new terminal.
- **PowerShell says `vision.exe` is not recognized** – write `.\vision.exe`, not `vision.exe`.
- **The program waits and prints nothing** – it is waiting for input from `hear(...)`. Type a value and press Enter.
