# Architecture

## Layers

```
main.c
  |
ui           menus, input and output
  |
book / member / loan     business rules
  |
storage      reading and writing files
```

`utils` (input checks, dates, strings) may be used by any layer.

**Rule:** only `ui` and the input helpers in `utils` read from the keyboard. Only `ui` prints messages. Only `storage` opens data files.

## Folder structure

```
LibraCore-C/
├── include/
│   ├── common.h     constants, status codes, structures
│   ├── book.h
│   ├── member.h
│   ├── loan.h
│   ├── storage.h
│   ├── ui.h
│   └── utils.h
├── src/
│   ├── main.c
│   ├── book.c
│   ├── member.c
│   ├── loan.c
│   ├── storage.c
│   ├── ui.c
│   └── utils.c
├── tests/
│   └── test_main.c
├── data/            created by you; not committed to Git
├── docs/
├── Makefile
└── README.md
```

## Module responsibilities

| Module | Responsibility | Example functions |
|---|---|---|
| `book` | Book records | `book_add`, `book_find_by_id`, `book_remove` |
| `member` | Member records | `member_add`, `member_find_by_id` |
| `loan` | Issue, return, fines | `loan_issue`, `loan_return`, `loan_fine` |
| `storage` | Load and save | `storage_load`, `storage_save` |
| `ui` | Menus | `ui_main_menu`, `ui_book_menu` |
| `utils` | Helpers | `read_int`, `read_line`, `today` |

## Program flow
1. Load the three data files into memory. A missing file means an empty list.
2. Show the main menu.
3. Run the chosen operation.
4. After any change, save the affected file.
5. On exit, free all memory.

## Error handling
Business functions return a status code and never print:

```c
typedef enum {
    LC_OK = 0,
    LC_ERR_NOT_FOUND,
    LC_ERR_INVALID,
    LC_ERR_NO_COPIES,
    LC_ERR_LIMIT,
    LC_ERR_DUPLICATE,
    LC_ERR_OVERDUE,
    LC_ERR_IN_USE,
    LC_ERR_MEMORY,
    LC_ERR_FILE
} Status;
```
