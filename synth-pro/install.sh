#!/bin/bash
# Runable Synthesizer Pro - Installation Script
# Supports Linux, macOS, and Windows (MSYS2/MinGW)

set -e

BLUE='\033[0;34m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m' # No Color

print_header() {
    echo -e "${BLUE}"
    echo "╔═══════════════════════════════════════════════════════════════╗"
    echo "║         RUNABLE SYNTHESIZER PRO v2.0                          ║"
    echo "║         Installation Script                                   ║"
    echo "╚═══════════════════════════════════════════════════════════════╝"
    echo -e "${NC}"
}

print_success() {
    echo -e "${GREEN}✓${NC} $1"
}

print_error() {
    echo -e "${RED}✗${NC} $1"
}

print_info() {
    echo -e "${YELLOW}→${NC} $1"
}

# Detect OS
detect_os() {
    if [[ "$OSTYPE" == "linux-gnu"* ]]; then
        OS="linux"
    elif [[ "$OSTYPE" == "darwin"* ]]; then
        OS="macos"
    elif [[ "$OSTYPE" == "msys" ]] || [[ "$OSTYPE" == "cygwin" ]]; then
        OS="windows"
    else
        OS="unknown"
    fi
}

# Install dependencies
install_dependencies() {
    print_info "Installing dependencies for $OS..."
    
    case $OS in
        linux)
            if command -v apt-get &> /dev/null; then
                print_info "Using apt-get package manager"
                sudo apt-get update
                sudo apt-get install -y build-essential \
                    portaudio19-dev \
                    libsdl2-dev \
                    libsdl2-ttf-dev \
                    fonts-dejavu
                print_success "Dependencies installed"
            elif command -v dnf &> /dev/null; then
                print_info "Using dnf package manager"
                sudo dnf install -y gcc portaudio-devel \
                    SDL2-devel SDL2_ttf-devel \
                    dejavu-sans-mono-fonts
                print_success "Dependencies installed"
            else
                print_error "Unsupported Linux distribution"
                exit 1
            fi
            ;;
        
        macos)
            if ! command -v brew &> /dev/null; then
                print_error "Homebrew not found. Install from https://brew.sh"
                exit 1
            fi
            print_info "Using Homebrew"
            brew install portaudio sdl2 sdl2_ttf
            print_success "Dependencies installed"
            ;;
        
        windows)
            print_info "Using MSYS2/MinGW"
            pacman -S --noconfirm \
                mingw-w64-x86_64-gcc \
                mingw-w64-x86_64-portaudio \
                mingw-w64-x86_64-SDL2 \
                mingw-w64-x86_64-SDL2_ttf
            print_success "Dependencies installed"
            ;;
        
        *)
            print_error "Unsupported operating system: $OSTYPE"
            exit 1
            ;;
    esac
}

# Compile basic version
compile_basic() {
    print_info "Compiling basic version (audio only)..."
    gcc synth.c -o synth -lportaudio -lm -O2
    if [ $? -eq 0 ]; then
        print_success "Basic version compiled: ./synth"
    else
        print_error "Basic compilation failed"
        return 1
    fi
}

# Compile professional version
compile_pro() {
    print_info "Compiling professional version (with UI)..."
    gcc synth_pro.c -o synth_pro -lportaudio -lSDL2 -lSDL2_ttf -lm -O3 -DUSE_SDL
    if [ $? -eq 0 ]; then
        print_success "Professional version compiled: ./synth_pro"
    else
        print_error "Professional compilation failed"
        return 1
    fi
}

# Install to system
install_system() {
    if [ "$OS" == "macos" ] || [ "$OS" == "linux" ]; then
        print_info "Would you like to install system-wide? (requires sudo)"
        read -p "Install to /usr/local/bin? [y/N] " -n 1 -r
        echo
        if [[ $REPLY =~ ^[Yy]$ ]]; then
            sudo cp synth_pro /usr/local/bin/
            sudo chmod +x /usr/local/bin/synth_pro
            print_success "Installed to /usr/local/bin/synth_pro"
            print_info "You can now run 'synth_pro' from anywhere"
        fi
    fi
}

# Create desktop entry (Linux)
create_desktop_entry() {
    if [ "$OS" == "linux" ]; then
        print_info "Create desktop shortcut?"
        read -p "Create application menu entry? [y/N] " -n 1 -r
        echo
        if [[ $REPLY =~ ^[Yy]$ ]]; then
            DESKTOP_FILE="$HOME/.local/share/applications/synth-pro.desktop"
            mkdir -p "$HOME/.local/share/applications"
            
            cat > "$DESKTOP_FILE" << EOF
[Desktop Entry]
Version=1.0
Type=Application
Name=Runable Synthesizer Pro
Comment=Professional Audio Synthesis Engine
Exec=/usr/local/bin/synth_pro
Icon=audio-x-generic
Terminal=false
Categories=AudioVideo;Audio;Music;
Keywords=synthesizer;music;audio;sound;
EOF
            print_success "Desktop entry created"
        fi
    fi
}

# Run tests
run_tests() {
    print_info "Running quick tests..."
    
    # Check if binary exists and is executable
    if [ -x "./synth_pro" ]; then
        print_success "synth_pro is executable"
    else
        print_error "synth_pro not found or not executable"
        return 1
    fi
    
    # Check file size (should be reasonable)
    SIZE=$(stat -f%z "./synth_pro" 2>/dev/null || stat -c%s "./synth_pro" 2>/dev/null)
    if [ $SIZE -gt 10000 ]; then
        print_success "Binary size: $SIZE bytes"
    else
        print_error "Binary size too small, compilation may have failed"
        return 1
    fi
    
    # List dependencies (Linux)
    if [ "$OS" == "linux" ]; then
        print_info "Checking dependencies..."
        if ldd ./synth_pro | grep -q "portaudio"; then
            print_success "PortAudio linked"
        fi
        if ldd ./synth_pro | grep -q "SDL2"; then
            print_success "SDL2 linked"
        fi
    fi
}

# Print usage instructions
print_usage() {
    echo ""
    echo -e "${GREEN}═══════════════════════════════════════════════════════════════${NC}"
    echo -e "${GREEN}Installation Complete!${NC}"
    echo -e "${GREEN}═══════════════════════════════════════════════════════════════${NC}"
    echo ""
    echo "To run the synthesizer:"
    echo -e "  ${BLUE}./synth_pro${NC}      # Professional version with UI"
    echo -e "  ${BLUE}./synth${NC}          # Basic version (audio only)"
    echo ""
    echo "Quick start:"
    echo "  1. Run: ./synth_pro"
    echo "  2. Press F1 for help"
    echo "  3. Use ASDFGHJKL keys to play notes"
    echo "  4. Press , and . to browse presets"
    echo ""
    echo "Documentation:"
    echo "  README_PRO.md - Full user manual"
    echo "  DSP_THEORY.md - Technical documentation"
    echo ""
    echo -e "${YELLOW}Enjoy making music!${NC} 🎹✨"
    echo ""
}

# Main installation flow
main() {
    print_header
    
    # Check if source files exist
    if [ ! -f "synth_pro.c" ]; then
        print_error "synth_pro.c not found in current directory"
        exit 1
    fi
    
    detect_os
    print_info "Detected OS: $OS"
    
    # Check for existing installation
    if [ -f "./synth_pro" ]; then
        print_info "Found existing installation"
        read -p "Reinstall? [y/N] " -n 1 -r
        echo
        if [[ ! $REPLY =~ ^[Yy]$ ]]; then
            print_info "Installation cancelled"
            exit 0
        fi
    fi
    
    # Install dependencies
    print_info "Checking dependencies..."
    if ! command -v gcc &> /dev/null; then
        print_error "GCC not found, installing dependencies..."
        install_dependencies
    else
        print_success "GCC found"
        read -p "Install/update dependencies? [y/N] " -n 1 -r
        echo
        if [[ $REPLY =~ ^[Yy]$ ]]; then
            install_dependencies
        fi
    fi
    
    # Compile
    echo ""
    compile_pro || exit 1
    
    if [ -f "synth.c" ]; then
        compile_basic
    fi
    
    # Run tests
    echo ""
    run_tests || print_error "Some tests failed, but installation may still work"
    
    # System installation
    echo ""
    install_system
    
    # Desktop entry
    create_desktop_entry
    
    # Print usage
    print_usage
}

# Run main function
main
