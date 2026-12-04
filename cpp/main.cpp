#include "codegen.hpp"
#include "grammar_tools.hpp"
#include "lexer.hpp"
#include "lr_tables.hpp"
#include "optimizer.hpp"
#include "parser.hpp"
#include "semantic.hpp"
#include "tac.hpp"
#include "vm.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace std;
using namespace vision;

int main(int argc, char** argv) {
    if (argc < 2) {
        cerr << "Usage: ./vision <file.vis> [--phases] [--run]\n";
        cerr << "       ./vision --grammar      (Phase 3 parsing theory only)\n";
        return 1;
    }
    string filePath;
    bool showPhases = false;
    bool runVm = false;
    bool grammarOnly = false;
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--phases") showPhases = true;
        else if (arg == "--run") runVm = true;
        else if (arg == "--grammar") grammarOnly = true;
        else filePath = arg;
    }

    // Phase 3 theory does not need a source file: FIRST/FOLLOW, LL(1) table,
    // LR(0)/SLR(1)/CLR(1)/LALR(1) tables, shift-reduce and operator-precedence parsing.
    if (grammarOnly) {
        cout << formatGrammarReport();
        cout << formatLRReport();
        return 0;
    }

    ifstream ifs(filePath);
    if (!ifs) {
        cerr << "File not found: " << filePath << "\n";
        return 1;
    }
    ostringstream buf;
    buf << ifs.rdbuf();
    string src = buf.str();

    Lexer lexer(src);
    TokenList tokens = lexer.tokenize();
    if (!lexer.errors.empty()) {
        for (size_t i = 0; i < lexer.errors.size(); i++) cerr << lexer.errors[i].str() << "\n";
        return 1;
    }
    if (showPhases) {
        cout << "=== PHASE 2: LEXICAL ANALYSIS (TOKENS) ===\n";
        for (size_t i = 0; i < tokens.size(); i++) {
            if (tokens[i].type != TokenType::EOF_TOK) cout << "  " << tokens[i].toString() << "\n";
        }
    }

    Parser parser(tokens);
    Program ast = parser.parse();
    if (!parser.errors.empty()) {
        for (size_t i = 0; i < parser.errors.size(); i++) cerr << parser.errors[i] << "\n";
        return 1;
    }
    if (showPhases) {
        cout << "\n=== PHASE 3: SYNTAX ANALYSIS (AST & GRAMMAR THEORY) ===\n";
        cout << "  Parsed Quest: " << ast.name << " | Minds: " << ast.tasks.size()
             << " | Top-level statements: " << ast.statements.size() << "\n";
        cout << formatGrammarReport();
        cout << formatLRReport();
    }

    SemanticAnalyzer sem;
    sem.analyze(ast);
    if (!sem.errors.empty()) {
        for (size_t i = 0; i < sem.errors.size(); i++) cerr << sem.errors[i] << "\n";
        return 1;
    }
    if (showPhases) {
        cout << "\n=== PHASE 4: SEMANTIC ANALYSIS, SYMBOL TABLE, SDT & DAG ===\n  Symbol Table:\n";
        for (size_t i = 0; i < sem.allSymbols.size(); i++) {
            const Symbol& s = sem.allSymbols[i];
            cout << "    scope=" << s.scopeLevel << " " << s.kind << " " << s.typeName << " " << s.name;
            if (s.arraySize > 0) cout << "[" << s.arraySize << "]";
            cout << " (line " << s.line << ")\n";
        }
        cout << "\n  SDT Trace (S-attributed / L-attributed evaluation):\n";
        for (size_t i = 0; i < sem.sdtTrace.size(); i++) cout << "    " << sem.sdtTrace[i] << "\n";

        cout << "\n  Expression DAG (" << sem.dagBuilder.nodes.size() << " shared nodes):\n";
        for (size_t i = 0; i < sem.dagBuilder.nodes.size(); i++) {
            const DAGNode& n = sem.dagBuilder.nodes[i];
            cout << "    n" << n.id << ": " << n.op;
            if (!n.value.empty()) cout << " " << n.value;
            if (n.left != -1) cout << "  left=n" << n.left;
            if (n.right != -1) cout << "  right=n" << n.right;
            if (!n.typeName.empty()) cout << "  : " << n.typeName;
            cout << "\n";
        }
    }

    TACGenerator tacGen(sem.resolvedCalls);
    TACList tac = tacGen.generate(ast);
    if (showPhases) {
        cout << "\n=== PHASE 5: INTERMEDIATE CODE GENERATION (ORIGINAL TAC) ===\n";
        for (size_t i = 0; i < tac.size(); i++) cout << tac[i].format() << "\n";
    }

    TACOptimizer opt(tac);
    OptimizationReport report = opt.optimize();
    if (showPhases) {
        cout << "\n=== PHASE 6: CODE OPTIMIZATION ===\n";
        cout << "  Original TAC instructions : " << report.originalCount << "\n";
        cout << "  Optimized TAC instructions: " << report.optimizedCount << "\n";
        cout << "  Basic Blocks (CFG)        : " << report.blocks.size() << "\n";
        for (size_t i = 0; i < report.appliedPasses.size(); i++) cout << "    - " << report.appliedPasses[i] << "\n";

        cout << "\n  Control-Flow Graph (block -> successors):\n";
        for (size_t i = 0; i < report.blocks.size(); i++) {
            const BasicBlock& b = report.blocks[i];
            cout << "    B" << b.id << " [" << b.label << "] (" << b.instrs.size() << " instr) -> ";
            if (b.succs.empty()) cout << "exit";
            for (size_t k = 0; k < b.succs.size(); k++) {
                if (k) cout << ", ";
                cout << "B" << b.succs[k];
            }
            cout << "\n";
        }
        // DAG-based optimization: one DAG per basic block. A reused node is a
        // common subexpression; temporaries that only live inside the DAG never
        // need to be stored to memory.
        // Built from the ORIGINAL TAC: a "shared" node is a repeated expression
        // that only needs to be computed once.
        cout << "\n  DAG-based Optimization (DAGs of the ORIGINAL TAC, one per straight-line block):\n";
        int dagBlocks = 0, dagInstr = 0, dagNodes = 0, dagReused = 0;
        BlockDAGList originalDags = buildDAGs(tac);
        for (size_t i = 0; i < originalDags.size(); i++) {
            const BlockDAG& dag = originalDags[i];
            dagBlocks++;
            dagInstr += dag.tacCount;
            dagNodes += (int)dag.nodes.size();
            dagReused += dag.reused;
            cout << "    [" << dag.where << "] " << dag.tacCount << " value instr -> "
                 << dag.nodes.size() << " DAG nodes, " << dag.reused << " shared\n" << dag.format();
        }
        cout << "    Total: " << dagBlocks << " block DAG(s), " << dagInstr << " value instr, "
             << dagNodes << " nodes, " << dagReused << " shared subexpression(s)\n";

        cout << "\n  Optimized TAC:\n";
        for (size_t i = 0; i < report.optimizedTac.size(); i++) cout << report.optimizedTac[i].format() << "\n";
    }

    TargetCodeGenerator codegen;
    TargetResult target = codegen.generate(report.optimizedTac);
    if (showPhases) {
        cout << "\n=== PHASE 7: TARGET CODE GENERATION (VisionASM) ===\n";
        cout << "  Total Target Instructions: " << target.code.size() << " | Total Cost: " << target.totalCost << " cycles\n";
        for (size_t i = 0; i < target.code.size(); i++) cout << target.code[i].format() << "\n";

        // DAG-based code generation, block by block. This listing shows how the
        // DAG of each block is turned into target code (each node computed once,
        // temporaries kept in registers). VisionVM runs the linear code above.
        cout << "\n  DAG-based Code Generation (per basic block):\n";
        int dagCount = 0, dagCost = 0;
        BlockDAGList optimizedDags = buildDAGs(report.optimizedTac);
        for (size_t i = 0; i < optimizedDags.size(); i++) {
            TargetResult part = codegen.generateFromDAG(optimizedDags[i]);
            cout << "    [" << optimizedDags[i].where << "] (" << part.code.size() << " instr, cost " << part.totalCost << "):\n";
            for (size_t k = 0; k < part.code.size(); k++) cout << "    " << part.code[k].format() << "\n";
            dagCount += (int)part.code.size();
            dagCost += part.totalCost;
        }
        cout << "    Total DAG-generated: " << dagCount << " instr, cost " << dagCost << " cycles\n";
    }

    if (runVm) {
        if (showPhases) cout << "\n=== EXECUTION OUTPUT (VisionVM) ===\n";
        VisionVM vm(target.code);
        vm.printLive = true;   // print each 'show' immediately
        try {
            vm.run();
        } catch (const runtime_error& e) {
            cerr << "RuntimeError: " << e.what() << "\n";
            return 1;
        }
    }
    return 0;
}
