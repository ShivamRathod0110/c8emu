CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -O2
SDLCFLAGS := $(shell sdl2-config --cflags)
SDLLIBS   := $(shell sdl2-config --libs)

SRC    := src/main.c src/chip8.c
TARGET := chip8

all: $(TARGET)

$(TARGET): $(SRC) src/chip8.h
	$(CC) $(CFLAGS) $(SDLCFLAGS) -o $@ $(SRC) $(SDLLIBS) -Wl,--subsystem,console

clean:
	rm -f $(TARGET)

.PHONY: all clean