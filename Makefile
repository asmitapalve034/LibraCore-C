CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -g -Iinclude

CORE_SRC = src/book.c src/member.c src/loan.c src/storage.c src/utils.c
CLI_SRC  = src/main.c src/ui.c $(CORE_SRC)
WEB_SRC  = src/web_main.c src/web_server.c $(CORE_SRC)
HDR      = $(wildcard include/*.h)

ifeq ($(OS),Windows_NT)
	WEB_LDFLAGS = -lws2_32
else
	WEB_LDFLAGS =
endif

libracore: $(CLI_SRC) $(HDR)
	$(CC) $(CFLAGS) $(CLI_SRC) -o $@

web: libracore_web

libracore_web: $(WEB_SRC) $(HDR)
	$(CC) $(CFLAGS) $(WEB_SRC) $(WEB_LDFLAGS) -o $@

test_runner: tests/test_main.c $(CORE_SRC) $(HDR)
	$(CC) $(CFLAGS) tests/test_main.c $(CORE_SRC) -o $@

test: test_runner
	./test_runner

clean:
	rm -f libracore libracore.exe libracore_web libracore_web.exe test_runner test_runner.exe

.PHONY: web test clean
