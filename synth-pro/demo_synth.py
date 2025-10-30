#!/usr/bin/env python3
"""
Runable Synthesizer Pro - Visual Demo
Shows what the UI looks like and demonstrates features
"""

import time
import random

def clear_screen():
    print("\033[2J\033[H", end="")

def color(code):
    return f"\033[{code}m"

def reset():
    return "\033[0m"

# Color codes
BLUE = color("34")
GREEN = color("32")
YELLOW = color("33")
CYAN = color("36")
MAGENTA = color("35")
RED = color("31")
RESET = reset()

def draw_header():
    print(f"{BLUE}╔═══════════════════════════════════════════════════════════════════════╗{RESET}")
    print(f"{BLUE}║{RESET}         {GREEN}RUNABLE SYNTHESIZER PRO v2.0{RESET}                              {BLUE}║{RESET}")
    print(f"{BLUE}║{RESET}         Professional Audio Synthesis Engine                  {BLUE}║{RESET}")
    print(f"{BLUE}╚═══════════════════════════════════════════════════════════════════════╝{RESET}")
    print()

def draw_oscilloscope(frame):
    """Simulated oscilloscope display"""
    print(f"{CYAN}┌────────────────── OSCILLOSCOPE ──────────────────────────┐{RESET}")
    
    # Generate waveform based on frame
    width = 58
    height = 8
    
    for y in range(height):
        line = "│ "
        for x in range(width):
            # Create animated sine wave
            val = 4 + 3 * ((x + frame) % 20 - 10) / 10
            if abs(y - val) < 0.8:
                line += f"{GREEN}█{RESET}"
            else:
                line += " "
        line += " │"
        print(line)
    
    print(f"{CYAN}└──────────────────────────────────────────────────────────┘{RESET}")
    print()

def draw_parameters(preset_num, waveform, notes_playing):
    """Draw parameter panels"""
    
    waveforms = ["SINE", "SQUARE", "SAW", "TRIANGLE", "NOISE"]
    filters = ["LPF", "HPF", "BPF", "NOTCH"]
    
    print(f"{YELLOW}┌─── OSCILLATOR ───────┬──── FILTER ──────────┬──── EFFECTS ────────┐{RESET}")
    print(f"│ Wave: {GREEN}{waveforms[waveform % 5]:<13}{RESET} │ Type: {CYAN}LPF{RESET}          │ Delay:   {MAGENTA}20%{RESET}      │")
    print(f"│ Sub Osc: {GREEN}30%{RESET}          │ Cutoff: {CYAN}0.650{RESET}      │ Reverb:  {MAGENTA}25%{RESET}      │")
    print(f"│ ADSR: 0.05/0.1/0.7/0.3│ Resonance: {CYAN}2.5{RESET}    │ Chorus:  {MAGENTA}15%{RESET}      │")
    print(f"│ LFO: 5.0Hz @ 2%      │ Env: 0.05/0.2/0.5/0.3│ Arp: {MAGENTA}UP @ 8n/s{RESET}  │")
    print(f"{YELLOW}└──────────────────────┴──────────────────────┴─────────────────────┘{RESET}")
    print()

def draw_preset(preset_num):
    """Draw preset info"""
    presets = [
        "Classic Lead",
        "Warm Pad", 
        "Bass Pluck",
        "Bright Keys"
    ]
    
    print(f"{YELLOW}┌────────────── PRESET ────────────────────────────────────┐{RESET}")
    print(f"│ [{preset_num:02d}] {GREEN}{presets[preset_num % 4]:<47}{RESET}│")
    print(f"│ Voices: {CYAN}4{RESET}/16                                            │")
    print(f"{YELLOW}└──────────────────────────────────────────────────────────┘{RESET}")
    print()

def draw_keyboard(active_keys):
    """Draw keyboard with active notes"""
    print(f"{YELLOW}┌────────────── KEYBOARD ──────────────────────────────────┐{RESET}")
    keys = ['A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L']
    notes = ['C4', 'D4', 'E4', 'F4', 'G4', 'A4', 'B4', 'C5', 'D5']
    
    # Draw keys
    key_line = "│  "
    for i, key in enumerate(keys):
        if key in active_keys:
            key_line += f"{GREEN}[{key}]{RESET} "
        else:
            key_line += f"[{key}] "
    key_line += " │"
    print(key_line)
    
    # Draw note names
    note_line = "│  "
    for i, note in enumerate(notes):
        if keys[i] in active_keys:
            note_line += f"{GREEN}{note}{RESET}  "
        else:
            note_line += f"{note}  "
    note_line += "│"
    print(note_line)
    
    print(f"{YELLOW}└──────────────────────────────────────────────────────────┘{RESET}")
    print()

def draw_controls():
    """Draw control hints"""
    print(f"{CYAN}Controls:{RESET} SPACE-Wave  TAB-Filter  ↑↓-Cutoff  ←→-Resonance  []-Delay  ;'-Reverb  ./-Chorus")
    print(f"{CYAN}         {RESET} 1-8:ADSR  ,-Preset  `-Arp  9/0-Volume  F1-Help  ESC-Quit")
    print()

def draw_status_message(msg, color_code):
    """Draw a status message at the bottom"""
    print(f"{color_code}♪ {msg}{RESET}")

def demo_sequence():
    """Run a demo sequence showing various features"""
    
    sequences = [
        # (frame, preset, waveform, active_keys, message, color)
        (0, 0, 0, [], "Starting Runable Synthesizer Pro...", CYAN),
        (1, 0, 0, [], "Audio engine initialized ✓", GREEN),
        (2, 0, 2, ['A'], "Playing note: C4", GREEN),
        (3, 0, 2, ['A', 'D'], "Playing chord: C4 + E4", GREEN),
        (4, 0, 2, ['A', 'D', 'G'], "3-voice polyphony", GREEN),
        (5, 0, 3, [], "Changed waveform to TRIANGLE", YELLOW),
        (6, 1, 0, [], "Loaded preset: Warm Pad", MAGENTA),
        (7, 1, 0, ['S', 'F', 'J'], "Pad chord playing", GREEN),
        (8, 2, 1, [], "Loaded preset: Bass Pluck", MAGENTA),
        (9, 2, 1, ['A'], "Bass note", GREEN),
        (10, 3, 3, [], "Loaded preset: Bright Keys", MAGENTA),
        (11, 3, 3, ['D', 'F', 'H'], "Piano-like chord", GREEN),
        (12, 0, 2, [], "Cutoff frequency increased", YELLOW),
        (13, 0, 2, [], "Delay mix: 35%", YELLOW),
        (14, 0, 2, [], "Reverb: ON (40%)", YELLOW),
        (15, 0, 2, ['A', 'S', 'D', 'F'], "4-voice arpeggio", GREEN),
        (16, 0, 4, [], "Noise waveform selected", YELLOW),
        (17, 0, 2, [], "Ready for performance!", CYAN),
    ]
    
    for frame, preset, waveform, keys, msg, msg_color in sequences:
        clear_screen()
        draw_header()
        draw_oscilloscope(frame * 3)
        draw_parameters(preset, waveform, keys)
        draw_preset(preset)
        draw_keyboard(keys)
        draw_controls()
        draw_status_message(msg, msg_color)
        time.sleep(0.8)
    
    # Final screen
    clear_screen()
    draw_header()
    draw_oscilloscope(50)
    draw_parameters(0, 2, [])
    draw_preset(0)
    draw_keyboard([])
    draw_controls()
    print()
    print(f"{GREEN}═══════════════════════════════════════════════════════════════════════{RESET}")
    print(f"{GREEN}Demo complete! The synthesizer is ready for live performance.{RESET}")
    print(f"{GREEN}═══════════════════════════════════════════════════════════════════════{RESET}")
    print()
    print(f"{CYAN}Features demonstrated:{RESET}")
    print(f"  ✓ Real-time oscilloscope visualization")
    print(f"  ✓ Multiple waveform types")
    print(f"  ✓ Polyphonic note playing")
    print(f"  ✓ Preset switching")
    print(f"  ✓ Parameter adjustment")
    print(f"  ✓ Effects processing")
    print()
    print(f"{YELLOW}In a real environment with audio hardware, you would hear:{RESET}")
    print(f"  • Studio-quality synthesis")
    print(f"  • Smooth ADSR envelopes")
    print(f"  • Resonant filtering")
    print(f"  • Professional reverb/delay")
    print()

if __name__ == "__main__":
    print(f"{CYAN}Starting Runable Synthesizer Pro Demo...{RESET}")
    time.sleep(1)
    demo_sequence()
