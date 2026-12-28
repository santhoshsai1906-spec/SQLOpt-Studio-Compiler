# SQLOpt Studio – SQL Query Compiler and Optimizer

A C-based SQL Query Compiler and Optimizer that processes SQL queries through multiple compiler stages and performs logical query optimization.

## Features

- SQL lexical analysis
- Recursive-descent syntax parsing
- Semantic analysis and validation
- Logical query plan generation
- Projection pruning analysis
- Query optimization analysis
- Error detection and reporting

## System Architecture

```mermaid
flowchart TD
    A["SQL Query Input"] --> B["Lexical Analyzer"]
    B --> C["Syntax Parser"]
    C --> D["Semantic Analyzer"]
    D --> E["Logical Plan Generator"]
    E --> F["Query Optimizer"]
    F --> G["Optimized Query Plan"]
```

## Technologies Used

- C Programming Language
- GCC Compiler
- Git
- GitHub

## Project Structure

```text
SQLOpt-Studio/
├── main.c
├── lexer.c
├── lexer.h
├── parser.c
├── parser.h
├── semantic.c
├── semantic.h
├── catalog.c
├── catalog.h
├── logical_plan.c
├── logical_plan.h
├── optimizer.c
├── optimizer.h
├── tests/
└── README.md
```

## How to Run

1. Clone this repository.
2. Open the project directory.
3. Compile the C source files using GCC.
4. Run the generated executable.
5. Enter a supported SQL query.

## Project Objective

The objective is to understand how SQL queries are processed internally by a database compiler, from lexical analysis and syntax parsing to semantic validation, logical planning, and query optimization.

## Future Enhancements

- Interactive web-based SQL editor
- Query execution plan visualization
- Cost-based query optimization
- Query performance comparison
- PostgreSQL integration
## Project Screenshots

### Lexer Output
![Lexer Output](screenshots/sqlopt1.png)

### Parser Output
![Parser Output](screenshots/sqlopt2.png)

### Optimizer Output
![Optimizer Output](screenshots/sqlopt3.png)
## Author

**Sai Santhosh**

GitHub: [santhoshsai1906-spec](https://github.com/santhoshsai1906-spec)
