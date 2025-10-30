# Makefile for Real-Time Modular Audio Synthesizer
#
# Targets:
#   make          - Build with SDL2 visualization
#   make basic    - Build audio-only version
#   make clean    - Remove build artifacts
#   make run      - Build and run with visualization
#   make install  - Install dependencies (Linux/apt)

# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c99
LIBS = -lportaudio -lm

# Source and output
SRC = synth.c
TARGET = synth

# Platform detection
UNAME := $(shell uname -s)

# Platform-specific settings
ifeq ($(UNAME),Linux)
    INSTALL_CMD = sudo apt-get install -y portaudio19-dev libsdl2-dev
endif
ifeq ($(UNAME),Darwin)
    INSTALL_CMD = brew install portaudio sdl2
endif

# Default target: build with SDL2
all: $(TARGET)

$(TARGET): $(SRC)
	@echo "Building synthesizer with SDL2 visualization..."
	$(CC) $(CFLAGS) -DUSE_SDL $(SRC) -o $(TARGET) $(LIBS) -lSDL2
	@echo "Build complete! Run with: ./$(TARGET)"

# Build without SDL2 (audio only)
basic: $(SRC)
	@echo "Building audio-only synthesizer..."
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LIBS)
	@echo "Build complete! Run with: ./$(TARGET)"

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	rm -f $(TARGET)
	@echo "Clean complete."

# Build and run
run: $(TARGET)
	@echo "Starting synthesizer..."
	./$(TARGET)

# Install dependencies (Linux/macOS)
install:
	@echo "Installing dependencies for $(UNAME)..."
	$(INSTALL_CMD)
	@echo "Dependencies installed."

# Help
help:
	@echo "Real-Time Modular Audio Synthesizer - Build System"
	@echo ""
	@echo "Targets:"
	@echo "  make          - Build with SDL2 visualization (default)"
	@echo "  make basic    - Build audio-only version (no SDL2)"
	@echo "  make clean    - Remove build artifacts"
	@echo "  make run      - Build and run synthesizer"
	@echo "  make install  - Install required dependencies"
	@echo "  make help     - Show this help message"
	@echo ""
	@echo "Examples:"
	@echo "  make && ./synth              # Build and run manually"
	@echo "  make run                     # Build and run automatically"
	@echo "  make basic && ./synth        # Audio-only build"

.PHONY: all basic clean run install help
