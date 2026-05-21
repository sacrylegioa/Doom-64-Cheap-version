RAYLIB_PATH = ./raylib
COMPILATION_FAILED = 0

# OS detection
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
    OS = LINUX
endif
ifeq ($(UNAME_S),Darwin)
    OS = OSX
endif
ifeq ($(OS),)
    OS = WINDOWS
endif

# Compiler
CC = gcc
CFLAGS = -Wall -std=c99 -I/opt/homebrew/Cellar/raylib/5.5/include
LIBS = -L/opt/homebrew/Cellar/raylib/5.5/lib -lraylib -lm

ifeq ($(OS),OSX)
    LIBS += -framework CoreVideo -framework IOKit -framework Cocoa -framework OpenGL
endif

ifeq ($(OS),LINUX)
    LIBS += -lGL -lpthread -ldl -lrt -lX11
endif

# Build
BINARY_NAME = doom64
SOURCE = main.c

all: build

build:
	@echo "Building for $(OS)..."
	$(CC) $(CFLAGS) -o $(BINARY_NAME) $(SOURCE) $(LIBS) || { echo "Build failed"; exit 1; }
	@echo "Build complete! Run with: ./$(BINARY_NAME)"

run: build
	./$(BINARY_NAME)

clean:
	rm -f $(BINARY_NAME)
	@echo "Cleaned"

.PHONY: all build run clean
