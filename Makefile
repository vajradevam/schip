CC ?= cc
PKG_CONFIG ?= pkg-config

TARGET := chip8
SRC := src/main.c src/chip8.c src/platform_sdl.c src/config.c
OBJ := $(SRC:.c=.o)

CFLAGS ?= -std=c11 -O2 -Wall -Wextra -pedantic
CPPFLAGS += -Isrc
LDLIBS += $(shell $(PKG_CONFIG) --libs sdl2 2>/dev/null || echo -lSDL2) -lm
CFLAGS += $(shell $(PKG_CONFIG) --cflags sdl2 2>/dev/null)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDLIBS)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJ) $(TARGET)
