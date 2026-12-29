.PHONY: all test clean

CC=gcc
CFLAGS=-std=c99 -Wall -Wextra -Werror -pedantic -O2
TEST_BIN=build/tests

all: test

test: build/tests
	./build/tests
	python3 -m unittest discover -s tests -p 'test_*.py'

build/tests: tests/test_core.c src/profiles/profile.c src/platform/paths.c src/minecraft/metadata.c src/download/hash.c src/minecraft/rules.c
	mkdir -p build
	$(CC) $(CFLAGS) tests/test_core.c src/profiles/profile.c src/platform/paths.c src/minecraft/metadata.c src/download/hash.c src/minecraft/rules.c -I. -Iinclude -Isrc -o build/tests

clean:
	rm -rf build
