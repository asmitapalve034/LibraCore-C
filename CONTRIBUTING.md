# Contributing

## Workflow
1. Create a branch: `git checkout -b feature/book-search`
2. Make small commits with clear messages, such as `Add book search by title`
3. Run `make` and `make test`
4. Open a pull request

## Coding rules
- C11, 4 spaces for indentation
- `snake_case` for functions and variables, `PascalCase` for types, `UPPER_CASE` for constants
- Prefix functions with their module name (`book_add`, `loan_issue`)
- Every header has an include guard
- Read input with `fgets`, never `gets` or unbounded `scanf("%s")`
- Check the result of `malloc`, `realloc` and file operations
- Free all memory you allocate
- Keep functions short and give each one job
