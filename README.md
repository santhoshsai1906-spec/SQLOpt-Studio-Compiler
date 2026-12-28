# SQLOpt Studio – SQL Query Compiler and Optimizer

A SQL Query Compiler and Optimizer developed in C that processes SQL queries through different compiler stages and performs logical query optimization.

## Features
- SQL lexical analysis
- Recursive-descent syntax parsing
- Semantic analysis and validation
- Logical query plan generation
- Projection pruning analysis
- Query optimization analysis
- Error detection and reporting

## Architecture

SQL Query → Lexer → Parser → Semantic Analyzer → Logical Plan → Query Optimizer

## Technologies
- C Programming Language
- GCC Compiler
- Git and GitHub

## How to Run

1. Clone the repository.
2. Compile the source files using GCC.
3. Run the generated executable.
4. Enter a supported SQL query.

## Project Goal

To demonstrate how database query compilers process SQL statements and optimize query execution plans.
## System Architecture

```mermaid
flowchart TD
    A[SQL Query Input] --> B[Lexical Analyzer]
    B --> C[Syntax Parser]
    C --> D[Semantic Analyzer]
    D --> E[Logical Plan Generator]
    E --> F[Query Optimizer]
    F --> G[Optimized Query Plan]

## Author

Sai Santosh

GitHub: https://github.com/santhoshsai1906-spec
