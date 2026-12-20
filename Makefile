VERSION = 0.1.0
CC = clang
CPPFLAGS += -DAPP_VERSION='"$(VERSION)"'
CFLAGS ?= -Os
FLAGS = -Wall -Wextra -Werror -std=gnu11 -fblocks -mmacosx-version-min=13.0 -Isrc
LIBS = -framework CoreGraphics -framework CoreFoundation
SKY = -F"$(shell xcrun --show-sdk-path)/System/Library/PrivateFrameworks" -framework SkyLight
COMMON = src/config.c src/corner.c
HEADERS = src/config.h src/corner.h

.PHONY: all clean test test-windows measure version publish
all: build/coroner

build:
	mkdir -p $@

build/coroner: src/main.c src/overlay.c $(COMMON) $(HEADERS) src/overlay.h src/skylight.h Makefile | build
	$(CC) $(CPPFLAGS) $(FLAGS) $(CFLAGS) -Wl,-dead_strip src/main.c src/overlay.c $(COMMON) $(LIBS) $(SKY) -o $@

build/tests: tests/tests.c $(COMMON) $(HEADERS) Makefile | build
	$(CC) $(FLAGS) -O0 -g tests/tests.c $(COMMON) $(LIBS) -o $@

test: build/tests build/coroner
	./build/tests
	test "$$(./build/coroner --version)" = "$(VERSION)"
	./build/coroner --check --config config.example.json
	sh tests/cli.sh
	python3 tests/formula.py

build/measure: tests/measure.c Makefile | build
	$(CC) -Wall -Wextra -O2 $< -o $@

measure: build/coroner build/measure
	./build/measure ./build/coroner

build/windows: tests/windows.c src/overlay.c src/corner.c $(HEADERS) src/overlay.h src/skylight.h Makefile | build
	$(CC) $(FLAGS) -O0 -g tests/windows.c src/overlay.c src/corner.c $(LIBS) $(SKY) -o $@

test-windows: build/windows
	./build/windows

version:
	@printf '%s\n' '$(VERSION)'

publish: test
	@printf '%s\n' '$(VERSION)' | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$$'
	@test -z "$$(git status --porcelain)" || { echo "Commit changes before publishing"; exit 1; }
	git tag "v$(VERSION)"
	git push --atomic origin HEAD "refs/tags/v$(VERSION)"

clean:
	rm -rf build dist
