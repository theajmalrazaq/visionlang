# visionlang

Vision Programming Language Compiler (Phases 1–7) implemented in C++17, inspired by Marvel's *Vision Quest*.

## Structure
- `cpp/` — Lexer, LL(1) Parser, Grammar Tools, Semantic Analyzer & DAG, TAC Generator, Optimizer, Target Codegen (`VisionASM`), and `VisionVM`
- `docs/VISION_LANGUAGE_SPEC.md` — Language specification, BNF grammar, and phase documentation
- `Test/program.vis` — Sample Vision program
- `Makefile` — Build configuration

## Build & Run
```bash
make
./vision Test/program.vis --run
./vision Test/program.vis --phases --run
```
