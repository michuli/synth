#!/bin/bash
# Test script for the synthesizer

echo "======================================"
echo "Synthesizer Build & Test Script"
echo "======================================"
echo ""

# Check for required tools
echo "Checking for required tools..."
command -v gcc >/dev/null 2>&1 || { echo "Error: gcc not found"; exit 1; }
echo "✓ gcc found"

# Check for libraries
echo ""
echo "Checking for required libraries..."

pkg-config --exists portaudio-2.0 2>/dev/null
if [ $? -eq 0 ]; then
    echo "✓ PortAudio found ($(pkg-config --modversion portaudio-2.0))"
else
    echo "✗ PortAudio not found"
    echo "  Install with: sudo apt-get install portaudio19-dev"
    exit 1
fi

pkg-config --exists sdl2 2>/dev/null
if [ $? -eq 0 ]; then
    echo "✓ SDL2 found ($(pkg-config --modversion sdl2))"
    HAS_SDL=1
else
    echo "✗ SDL2 not found (optional)"
    echo "  Install with: sudo apt-get install libsdl2-dev"
    HAS_SDL=0
fi

# Build audio-only version
echo ""
echo "Building audio-only version..."
gcc synth.c -o synth -lportaudio -lm -O2
if [ $? -eq 0 ]; then
    echo "✓ Audio-only build successful: ./synth"
    ls -lh synth
else
    echo "✗ Build failed"
    exit 1
fi

# Build SDL version if available
if [ $HAS_SDL -eq 1 ]; then
    echo ""
    echo "Building version with SDL2 visualization..."
    gcc synth.c -o synth_sdl -lportaudio -lSDL2 -lm -O2 -DUSE_SDL
    if [ $? -eq 0 ]; then
        echo "✓ SDL build successful: ./synth_sdl"
        ls -lh synth_sdl
    else
        echo "✗ SDL build failed"
    fi
fi

# Show file info
echo ""
echo "======================================"
echo "Build Summary"
echo "======================================"
echo ""
echo "Executables created:"
ls -1 synth* 2>/dev/null | grep -v "\.c$" | while read f; do
    echo "  • $f ($(ls -lh "$f" | awk '{print $5}'))"
done

echo ""
echo "======================================"
echo "Usage Instructions"
echo "======================================"
echo ""
echo "To run the synthesizer:"
if [ $HAS_SDL -eq 1 ]; then
    echo "  ./synth_sdl    # With visualization (recommended)"
fi
echo "  ./synth        # Audio only"
echo ""
echo "Keyboard controls:"
echo "  ASDFGHJKL - Play notes (C4 to D5)"
echo "  SPACE     - Cycle waveforms"
echo "  ↑/↓       - Adjust filter cutoff"
echo "  ←/→       - Adjust resonance"
echo "  Q/W       - Attack time"
echo "  E/R       - Release time"
echo "  Z/X       - LFO depth"
echo "  ESC       - Quit"
echo ""
echo "Note: This is a real-time audio application."
echo "      Make sure your audio output is unmuted!"
echo ""
