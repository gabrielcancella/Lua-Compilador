CC      = gcc
CFLAGS  = -std=c11 -O0 -g3 -Wall -fmessage-length=0 -Iinclude
SRC     = $(wildcard src/*.c)
OBJ     = $(patsubst src/%.c,build/%.o,$(SRC))
ARQ    ?= exemplos/variaveis.lua

ifeq ($(OS),Windows_NT)
SHELL      := cmd.exe
BIN         = build/LuaCompilador.exe
MKDIR_BUILD = if not exist build mkdir build
RM_BUILD    = if exist build rmdir /s /q build
RUN_BIN     = build\LuaCompilador.exe
else
BIN         = build/LuaCompilador
MKDIR_BUILD = mkdir -p build
RM_BUILD    = rm -rf build
RUN_BIN     = ./$(BIN)
endif

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) -o $@ $^

build/%.o: src/%.c $(wildcard include/*.h) | build
	$(CC) $(CFLAGS) -c -o $@ $<

build:
	$(MKDIR_BUILD)

run: $(BIN)
	$(RUN_BIN) $(ARQ)

clean:
	$(RM_BUILD)

.PHONY: all run clean
