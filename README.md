# SQLOpt Studio

**A student-built SQL query compiler and optimizer in C.**

SQLOpt currently implements a focused SQL subset and provides a command-line analysis pipeline:

1. Lexical analysis
2. Recursive-descent syntax parsing
3. Catalog-based semantic validation
4. Logical query-plan generation
5. Rule and cost-analysis output from the optimizer

> Scope note: this is not a full SQL database engine. It generates and analyses plans; it does not execute SQL against a real database.

## Current SQL subset

- `SELECT` and `FROM`
- `WHERE` conditions joined with `AND`
- `INNER JOIN ... ON`
- `GROUP BY`
- `ORDER BY`
- Basic aggregate-call recognition

See [`tests/queries.sql`](tests/queries.sql) for sample inputs.

## Requirements

- GCC or another C11-compatible compiler
- Windows: MinGW-w64 GCC is suitable
- macOS/Linux: GCC or Clang

## Build

From the repository root:

```bash
gcc -std=c11 -Wall -Wextra -Icompiler compiler/main.c compiler/lexer.c compiler/parser.c compiler/catalog.c compiler/semantic.c compiler/logical_plan.c compiler/optimizer.c -o sqlopt
```

On Windows PowerShell with MinGW:

```powershell
gcc -std=c11 -Wall -Wextra -Icompiler compiler/main.c compiler/lexer.c compiler/parser.c compiler/catalog.c compiler/semantic.c compiler/logical_plan.c compiler/optimizer.c -o sqlopt.exe
```

## Run

Linux/macOS:

```bash
./sqlopt
```

Windows PowerShell:

```powershell
.\sqlopt.exe
```

Paste one supported SQL query when prompted.

## Project layout

```text
SQLOpt-Studio/
├── compiler/       # C compiler, catalog and optimizer modules
├── tests/          # SQL sample inputs and future automated tests
├── docs/           # Design and architecture documentation
├── screenshots/    # UI screenshots (to be added)
├── README.md
├── Makefile
└── .gitignore
```

## Roadmap

- [x] Lexer, parser, semantic checks and logical plan output
- [x] Initial optimizer analysis
- [ ] Warning-free build and regression tests
- [ ] Stable non-interactive compiler interface
- [ ] Flask API wrapper
- [ ] React-based SQL editor and plan visualizer
- [ ] Before/after plan comparison and explainable cost estimates
- [ ] Deployment

## Limitations

- This is a limited educational SQL subset, not full SQL.
- Boolean `OR` and parenthesized conditions are not currently supported by the parser.
- JOIN conditions are limited.
- Aggregate/group consistency validation is incomplete.
- Query plans are displayed, not executed.
- Cost estimates use simplified assumptions and should not be interpreted as measured database performance.

## License

MIT. See [`LICENSE`](LICENSE).
