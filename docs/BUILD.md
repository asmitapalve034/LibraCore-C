# Build guide

> The commands below work once the source files and `Makefile` exist.

## Requirements
- GCC or Clang with C11 support
- `make`
- Windows: install MinGW-w64 (MSYS2)

## Makefile
Save this as `Makefile` in the project root. Recipe lines must start with a **Tab**, not spaces.

```make
CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -g -Iinclude
SRC    = $(wildcard src/*.c)
LIB    = $(filter-out src/main.c,$(SRC))
HDR    = $(wildcard include/*.h)

libracore: $(SRC) $(HDR)
	$(CC) $(CFLAGS) $(SRC) -o $@

test_runner: tests/test_main.c $(LIB) $(HDR)
	$(CC) $(CFLAGS) tests/test_main.c $(LIB) -o $@

test: test_runner
	./test_runner

clean:
	rm -f libracore test_runner

.PHONY: test clean
```

## Build and run

```bash
mkdir -p data
make
./libracore
```

Run from the project root so the program can find `data/`.

Without `make`:

```bash
gcc -std=c11 -Wall -Wextra -Iinclude src/*.c -o libracore
```

## Memory check (Linux)

```bash
valgrind --leak-check=full ./libracore
```

## .gitignore

```
libracore
test_runner
*.exe
*.o
data/
```
