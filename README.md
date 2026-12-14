# LibraCore-C

A menu-driven library management system written in C. It manages books, members, and the issue and return of books from the terminal.

> **Status:** Implemented (Console CLI + Pure HTML/CSS Web Frontend served by C11).

## Features (v1.0)

- Add, update, remove, search and list books
- Register, update, remove and search members
- Issue and return books, with due dates
- Fine calculation for late returns
- Reports: issued books, overdue books, member history
- Data saved in files, so it remains after the program closes
- Built-in C11 HTTP server (`libracore_web`) serving a pure HTML5 & CSS3 frontend (no JavaScript)

## C concepts used

| Concept | Where it is used |
|---|---|
| Structures and enums | Book, Member and Loan records |
| Pointers | Passing and updating records |
| Dynamic memory (`malloc`, `realloc`, `free`) | Growable record lists |
| File handling (`fread`, `fwrite`) | Saving and loading data |
| Searching and sorting (`qsort`) | Finding and listing records |
| Header files and modules | One module per responsibility |
| Error handling | Status codes returned by functions |

## Documentation

| Document | Contents |
|---|---|
| [Requirements](docs/REQUIREMENTS.md) | What the system must do |
| [Architecture](docs/ARCHITECTURE.md) | Modules, folders and program flow |
| [Data design](docs/DATA_DESIGN.md) | Structures, files and calculations |
| [Build guide](docs/BUILD.md) | How to compile and run |
| [User guide](docs/USER_GUIDE.md) | How to use the menus |
| [Testing](docs/TESTING.md) | Test cases |
| [Roadmap](ROADMAP.md) | Development order |
| [Contributing](CONTRIBUTING.md) | Coding and Git rules |
| [Changelog](CHANGELOG.md) | Version history |

## Quick start

### Console Application
```bash
mkdir -p data
make
./libracore
```

### HTML & CSS Web Frontend (served by C backend)
```bash
make web
./libracore_web
```
Then open `http://localhost:8080` in your browser. (You can also open `web/index.html` directly to preview the static HTML/CSS UI.)

### Run Tests
```bash
make test
```

## Author

[asmitapalve034](https://github.com/asmitapalve034)
