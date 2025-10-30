/*
 * Real-Time Modular Audio Synthesizer
 * 
 * A polyphonic synthesizer with:
 * - Multiple waveform types (sine, square, sawtooth, noise)
 * - ADSR envelope generation
 * - Low-pass filtering with resonance
 * - LFO modulation
 * - Real-time waveform visualization (SDL2)
 * - Interactive keyboard control
 * 
 * Compile:
 * gcc synth.c -o synth -lportaudio -lSDL2 -lm -O2
 * 
 * Run:
 * ./synth
 * 
 * Controls:
 * ASDFGHJKL - Play notes (C4 to C5)
 * SPACE     - Cycle waveforms
 * UP/DOWN   - Adjust filter cutoff
 * LEFT/RIGHT- Adjust resonance
 * Q/W       - Adjust attack time
 * E/R       - Adjust release time
 * Z/X       - LFO depth
 * ESC       - Quit
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <portaudio.h>

#ifdef USE_SDL
#include <SDL2/SDL.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SAMPLE_RATE 44100
#define FRAMES_PER_BUFFER 256
#define MAX_VOICES 16
#define WAVEFORM_BUFFER_SIZE 2048

// Waveform types
typedef enum {
    WAVE_SINE = 0,
    WAVE_SQUARE,
    WAVE_SAWTOOTH,
    WAVE_NOISE,
    WAVE_COUNT
} WaveformType;

// ADSR envelope stages
typedef enum {
    ENV_IDLE = 0,
    ENV_ATTACK,
    ENV_DECAY,
    ENV_SUSTAIN,
    ENV_RELEASE
} EnvStage;

// Voice structure - represents one note being played
typedef struct {
    float freq;           // Frequency in Hz
    float phase;          // Current phase (0.0 to 1.0)
    float amp;            // Amplitude (0.0 to 1.0)
    
    // ADSR envelope
    float env_level;      // Current envelope level
    EnvStage env_stage;   // Current stage
    float env_time;       // Time in current stage
    
    // Filter state (one-pole LPF with resonance)
    float filter_y1;      // Previous output
    float filter_y2;      // Output before that
    float filter_x1;      // Previous input
    
    int active;           // Is this voice playing?
    int note_id;          // Which key triggered this
} Voice;

// Global synthesizer state
typedef struct {
    Voice voices[MAX_VOICES];
    
    // ADSR parameters (in seconds)
    float attack;
    float decay;
    float sustain_level;  // 0.0 to 1.0
    float release;
    
    // Filter parameters
    float cutoff;         // 0.0 to 1.0 (normalized frequency)
    float resonance;      // 0.0 to 10.0
    
    // LFO (Low Frequency Oscillator)
    float lfo_phase;
    float lfo_rate;       // Hz
    float lfo_depth;      // Modulation depth
    
    // Waveform selection
    WaveformType waveform;
    
    // Master volume
    float master_volume;
    
    // Waveform buffer for visualization
    float waveform_buffer[WAVEFORM_BUFFER_SIZE];
    int waveform_write_pos;
    
    // Key states
    int keys_pressed[256];
} Synth;

// Global synth instance
static Synth g_synth;

#ifdef USE_SDL
static SDL_Window *g_window = NULL;
static SDL_Renderer *g_renderer = NULL;
static int g_should_quit = 0;
#endif

// Note frequencies (equal temperament, A4 = 440Hz)
static const float note_frequencies[] = {
    261.63, // C4  - A
    293.66, // D4  - S
    329.63, // E4  - D
    349.23, // F4  - F
    392.00, // G4  - G
    440.00, // A4  - H
    493.88, // B4  - J
    523.25, // C5  - K
    587.33  // D5  - L
};

// Key mappings
static const char key_map[] = "asdfghjkl";

/*
 * Generate a sample for a given waveform type
 * 
 * @param type: Waveform type
 * @param phase: Current phase (0.0 to 1.0)
 * @return: Sample value (-1.0 to 1.0)
 */
float generate_waveform(WaveformType type, float phase) {
    switch (type) {
        case WAVE_SINE:
            // Standard sine wave: sin(2π * phase)
            return sinf(2.0f * M_PI * phase);
        
        case WAVE_SQUARE:
            // Square wave: +1 for first half, -1 for second half
            return (phase < 0.5f) ? 1.0f : -1.0f;
        
        case WAVE_SAWTOOTH:
            // Sawtooth: linear ramp from -1 to 1
            return 2.0f * phase - 1.0f;
        
        case WAVE_NOISE:
            // White noise: random values
            return 2.0f * ((float)rand() / RAND_MAX) - 1.0f;
        
        default:
            return 0.0f;
    }
}

/*
 * Process ADSR envelope for a voice
 * 
 * ADSR (Attack-Decay-Sustain-Release):
 * - Attack: Ramp from 0 to 1 over attack time
 * - Decay: Ramp from 1 to sustain level over decay time
 * - Sustain: Hold at sustain level while key is held
 * - Release: Ramp from current level to 0 over release time
 * 
 * @param voice: Voice to process
 * @param dt: Time delta for this sample
 */
void process_envelope(Voice *voice, float dt) {
    voice->env_time += dt;
    
    switch (voice->env_stage) {
        case ENV_ATTACK:
            if (g_synth.attack > 0.0f) {
                voice->env_level = voice->env_time / g_synth.attack;
                if (voice->env_level >= 1.0f) {
                    voice->env_level = 1.0f;
                    voice->env_stage = ENV_DECAY;
                    voice->env_time = 0.0f;
                }
            } else {
                voice->env_level = 1.0f;
                voice->env_stage = ENV_DECAY;
            }
            break;
        
        case ENV_DECAY:
            if (g_synth.decay > 0.0f) {
                float t = voice->env_time / g_synth.decay;
                voice->env_level = 1.0f - t * (1.0f - g_synth.sustain_level);
                if (voice->env_level <= g_synth.sustain_level) {
                    voice->env_level = g_synth.sustain_level;
                    voice->env_stage = ENV_SUSTAIN;
                    voice->env_time = 0.0f;
                }
            } else {
                voice->env_level = g_synth.sustain_level;
                voice->env_stage = ENV_SUSTAIN;
            }
            break;
        
        case ENV_SUSTAIN:
            voice->env_level = g_synth.sustain_level;
            break;
        
        case ENV_RELEASE:
            if (g_synth.release > 0.0f) {
                float release_start = voice->env_level;
                voice->env_level = release_start * (1.0f - voice->env_time / g_synth.release);
                if (voice->env_level <= 0.0f || voice->env_time >= g_synth.release) {
                    voice->env_level = 0.0f;
                    voice->active = 0;
                }
            } else {
                voice->env_level = 0.0f;
                voice->active = 0;
            }
            break;
        
        default:
            break;
    }
}

/*
 * Apply low-pass filter to a sample
 * 
 * Uses a simple 2-pole resonant low-pass filter (state variable filter)
 * Math: y[n] = a0*x[n] + a1*x[n-1] + b1*y[n-1] + b2*y[n-2]
 * 
 * @param voice: Voice with filter state
 * @param input: Input sample
 * @return: Filtered sample
 */
float apply_filter(Voice *voice, float input) {
    // Calculate filter coefficients based on cutoff and resonance
    float cutoff_clamped = fmaxf(0.001f, fminf(0.99f, g_synth.cutoff));
    float omega = 2.0f * M_PI * cutoff_clamped;
    float cos_omega = cosf(omega);
    float sin_omega = sinf(omega);
    
    // Q factor (quality/resonance)
    float q = fmaxf(0.5f, g_synth.resonance);
    float alpha = sin_omega / (2.0f * q);
    
    // Biquad coefficients for LPF
    float b0 = (1.0f - cos_omega) / 2.0f;
    float b1 = 1.0f - cos_omega;
    float b2 = (1.0f - cos_omega) / 2.0f;
    float a0 = 1.0f + alpha;
    float a1 = -2.0f * cos_omega;
    float a2 = 1.0f - alpha;
    
    // Normalize
    b0 /= a0;
    b1 /= a0;
    b2 /= a0;
    a1 /= a0;
    a2 /= a0;
    
    // Apply filter
    float output = b0 * input + b1 * voice->filter_x1 + b2 * voice->filter_y2
                   - a1 * voice->filter_y1 - a2 * voice->filter_y2;
    
    // Update state
    voice->filter_y2 = voice->filter_y1;
    voice->filter_y1 = output;
    voice->filter_x1 = input;
    
    return output;
}

/*
 * PortAudio callback - called when audio buffer needs filling
 * 
 * This is the core synthesis loop, called in real-time by the audio thread.
 * Must be fast and avoid blocking operations.
 */
static int audio_callback(const void *input_buffer, void *output_buffer,
                         unsigned long frames_per_buffer,
                         const PaStreamCallbackTimeInfo *time_info,
                         PaStreamCallbackFlags status_flags,
                         void *user_data) {
    float *out = (float *)output_buffer;
    float dt = 1.0f / SAMPLE_RATE;
    
    (void)input_buffer; // Unused
    (void)time_info;
    (void)status_flags;
    (void)user_data;
    
    for (unsigned long i = 0; i < frames_per_buffer; i++) {
        float mix_left = 0.0f;
        float mix_right = 0.0f;
        
        // Update LFO
        g_synth.lfo_phase += g_synth.lfo_rate / SAMPLE_RATE;
        if (g_synth.lfo_phase >= 1.0f) g_synth.lfo_phase -= 1.0f;
        float lfo_value = sinf(2.0f * M_PI * g_synth.lfo_phase) * g_synth.lfo_depth;
        
        // Process all active voices
        int active_voices = 0;
        for (int v = 0; v < MAX_VOICES; v++) {
            Voice *voice = &g_synth.voices[v];
            if (!voice->active) continue;
            
            active_voices++;
            
            // Apply LFO to frequency (vibrato)
            float modulated_freq = voice->freq * (1.0f + lfo_value);
            
            // Generate waveform sample
            float sample = generate_waveform(g_synth.waveform, voice->phase);
            
            // Apply envelope
            process_envelope(voice, dt);
            sample *= voice->env_level * voice->amp;
            
            // Apply filter
            sample = apply_filter(voice, sample);
            
            // Mix to output (simple stereo spread based on voice index)
            float pan = (float)v / MAX_VOICES;
            mix_left += sample * (1.0f - pan);
            mix_right += sample * pan;
            
            // Update phase
            voice->phase += modulated_freq / SAMPLE_RATE;
            if (voice->phase >= 1.0f) voice->phase -= 1.0f;
        }
        
        // Normalize if too many voices
        if (active_voices > 0) {
            float normalization = 1.0f / sqrtf(active_voices);
            mix_left *= normalization;
            mix_right *= normalization;
        }
        
        // Apply master volume and clamp
        mix_left *= g_synth.master_volume;
        mix_right *= g_synth.master_volume;
        mix_left = fmaxf(-1.0f, fminf(1.0f, mix_left));
        mix_right = fmaxf(-1.0f, fminf(1.0f, mix_right));
        
        // Write to output buffer (interleaved stereo)
        *out++ = mix_left;
        *out++ = mix_right;
        
        // Store for visualization
        g_synth.waveform_buffer[g_synth.waveform_write_pos] = (mix_left + mix_right) * 0.5f;
        g_synth.waveform_write_pos = (g_synth.waveform_write_pos + 1) % WAVEFORM_BUFFER_SIZE;
    }
    
    return paContinue;
}

/*
 * Initialize synthesizer with default parameters
 */
void init_synth(void) {
    memset(&g_synth, 0, sizeof(Synth));
    
    // ADSR defaults
    g_synth.attack = 0.05f;      // 50ms attack
    g_synth.decay = 0.1f;        // 100ms decay
    g_synth.sustain_level = 0.7f;
    g_synth.release = 0.3f;      // 300ms release
    
    // Filter defaults
    g_synth.cutoff = 0.5f;       // Mid-range cutoff
    g_synth.resonance = 1.0f;    // Slight resonance
    
    // LFO defaults
    g_synth.lfo_rate = 5.0f;     // 5 Hz
    g_synth.lfo_depth = 0.02f;   // 2% depth
    
    // Other defaults
    g_synth.waveform = WAVE_SINE;
    g_synth.master_volume = 0.3f;
}

/*
 * Find an inactive voice slot or steal the oldest one
 */
Voice* get_free_voice(void) {
    // First, try to find an inactive voice
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!g_synth.voices[i].active) {
            return &g_synth.voices[i];
        }
    }
    
    // All voices active - steal the one in release stage or oldest
    Voice *oldest = &g_synth.voices[0];
    for (int i = 1; i < MAX_VOICES; i++) {
        if (g_synth.voices[i].env_stage == ENV_RELEASE) {
            return &g_synth.voices[i];
        }
        if (g_synth.voices[i].env_time > oldest->env_time) {
            oldest = &g_synth.voices[i];
        }
    }
    
    return oldest;
}

/*
 * Trigger a note
 */
void note_on(int note_id, float frequency) {
    Voice *voice = get_free_voice();
    
    voice->freq = frequency;
    voice->phase = 0.0f;
    voice->amp = 1.0f;
    voice->env_level = 0.0f;
    voice->env_stage = ENV_ATTACK;
    voice->env_time = 0.0f;
    voice->filter_y1 = 0.0f;
    voice->filter_y2 = 0.0f;
    voice->filter_x1 = 0.0f;
    voice->active = 1;
    voice->note_id = note_id;
    
    printf("Note ON:  %.2f Hz (key %d)\n", frequency, note_id);
}

/*
 * Release a note
 */
void note_off(int note_id) {
    for (int i = 0; i < MAX_VOICES; i++) {
        Voice *voice = &g_synth.voices[i];
        if (voice->active && voice->note_id == note_id && 
            voice->env_stage != ENV_RELEASE) {
            voice->env_stage = ENV_RELEASE;
            voice->env_time = 0.0f;
            printf("Note OFF: %.2f Hz (key %d)\n", voice->freq, note_id);
        }
    }
}

/*
 * Print current synthesizer status
 */
void print_status(void) {
    const char *waveform_names[] = {"SINE", "SQUARE", "SAW", "NOISE"};
    
    printf("\n=== SYNTHESIZER STATUS ===\n");
    printf("Waveform: %s\n", waveform_names[g_synth.waveform]);
    printf("ADSR: A=%.3fs D=%.3fs S=%.2f R=%.3fs\n",
           g_synth.attack, g_synth.decay, g_synth.sustain_level, g_synth.release);
    printf("Filter: Cutoff=%.3f Resonance=%.2f\n",
           g_synth.cutoff, g_synth.resonance);
    printf("LFO: Rate=%.2fHz Depth=%.3f\n",
           g_synth.lfo_rate, g_synth.lfo_depth);
    printf("========================\n\n");
}

#ifdef USE_SDL
/*
 * Initialize SDL for visualization
 */
int init_sdl(void) {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 0;
    }
    
    g_window = SDL_CreateWindow("Synthesizer Waveform",
                                SDL_WINDOWPOS_CENTERED,
                                SDL_WINDOWPOS_CENTERED,
                                800, 400,
                                SDL_WINDOW_SHOWN);
    if (!g_window) {
        fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }
    
    g_renderer = SDL_CreateRenderer(g_window, -1,
                                    SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_renderer) {
        fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(g_window);
        SDL_Quit();
        return 0;
    }
    
    return 1;
}

/*
 * Draw waveform visualization
 */
void draw_waveform(void) {
    // Clear screen
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    
    // Draw center line
    SDL_SetRenderDrawColor(g_renderer, 40, 40, 40, 255);
    SDL_RenderDrawLine(g_renderer, 0, 200, 800, 200);
    
    // Draw waveform
    SDL_SetRenderDrawColor(g_renderer, 0, 255, 100, 255);
    
    int read_pos = g_synth.waveform_write_pos;
    for (int x = 0; x < 799; x++) {
        int idx1 = (read_pos + x * WAVEFORM_BUFFER_SIZE / 800) % WAVEFORM_BUFFER_SIZE;
        int idx2 = (read_pos + (x + 1) * WAVEFORM_BUFFER_SIZE / 800) % WAVEFORM_BUFFER_SIZE;
        
        float y1 = g_synth.waveform_buffer[idx1];
        float y2 = g_synth.waveform_buffer[idx2];
        
        int screen_y1 = 200 - (int)(y1 * 180.0f);
        int screen_y2 = 200 - (int)(y2 * 180.0f);
        
        SDL_RenderDrawLine(g_renderer, x, screen_y1, x + 1, screen_y2);
    }
    
    SDL_RenderPresent(g_renderer);
}

/*
 * Handle SDL events (keyboard input)
 */
void handle_sdl_events(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            g_should_quit = 1;
        } else if (event.type == SDL_KEYDOWN) {
            SDL_Keycode key = event.key.keysym.sym;
            
            // Check if it's a note key
            for (int i = 0; i < 9; i++) {
                if (key == key_map[i] && !g_synth.keys_pressed[key]) {
                    note_on(key, note_frequencies[i]);
                    g_synth.keys_pressed[key] = 1;
                }
            }
            
            // Other controls
            switch (key) {
                case SDLK_SPACE:
                    g_synth.waveform = (g_synth.waveform + 1) % WAVE_COUNT;
                    print_status();
                    break;
                case SDLK_UP:
                    g_synth.cutoff = fminf(0.99f, g_synth.cutoff + 0.05f);
                    printf("Cutoff: %.3f\n", g_synth.cutoff);
                    break;
                case SDLK_DOWN:
                    g_synth.cutoff = fmaxf(0.01f, g_synth.cutoff - 0.05f);
                    printf("Cutoff: %.3f\n", g_synth.cutoff);
                    break;
                case SDLK_RIGHT:
                    g_synth.resonance = fminf(10.0f, g_synth.resonance + 0.5f);
                    printf("Resonance: %.2f\n", g_synth.resonance);
                    break;
                case SDLK_LEFT:
                    g_synth.resonance = fmaxf(0.5f, g_synth.resonance - 0.5f);
                    printf("Resonance: %.2f\n", g_synth.resonance);
                    break;
                case SDLK_q:
                    g_synth.attack = fmaxf(0.001f, g_synth.attack - 0.01f);
                    printf("Attack: %.3fs\n", g_synth.attack);
                    break;
                case SDLK_w:
                    g_synth.attack = fminf(2.0f, g_synth.attack + 0.01f);
                    printf("Attack: %.3fs\n", g_synth.attack);
                    break;
                case SDLK_e:
                    g_synth.release = fmaxf(0.001f, g_synth.release - 0.01f);
                    printf("Release: %.3fs\n", g_synth.release);
                    break;
                case SDLK_r:
                    g_synth.release = fminf(2.0f, g_synth.release + 0.01f);
                    printf("Release: %.3fs\n", g_synth.release);
                    break;
                case SDLK_z:
                    g_synth.lfo_depth = fmaxf(0.0f, g_synth.lfo_depth - 0.005f);
                    printf("LFO Depth: %.3f\n", g_synth.lfo_depth);
                    break;
                case SDLK_x:
                    g_synth.lfo_depth = fminf(0.1f, g_synth.lfo_depth + 0.005f);
                    printf("LFO Depth: %.3f\n", g_synth.lfo_depth);
                    break;
                case SDLK_ESCAPE:
                    g_should_quit = 1;
                    break;
            }
        } else if (event.type == SDL_KEYUP) {
            SDL_Keycode key = event.key.keysym.sym;
            
            // Check if it's a note key
            for (int i = 0; i < 9; i++) {
                if (key == key_map[i] && g_synth.keys_pressed[key]) {
                    note_off(key);
                    g_synth.keys_pressed[key] = 0;
                }
            }
        }
    }
}

/*
 * Cleanup SDL
 */
void cleanup_sdl(void) {
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (g_window) SDL_DestroyWindow(g_window);
    SDL_Quit();
}
#endif

/*
 * Main entry point
 */
int main(void) {
    PaStream *stream;
    PaError err;
    
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║        Real-Time Modular Audio Synthesizer v1.0           ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n\n");
    
    printf("Controls:\n");
    printf("  ASDFGHJKL - Play notes (C4-D5)\n");
    printf("  SPACE     - Cycle waveforms (sine/square/saw/noise)\n");
    printf("  ↑/↓       - Adjust filter cutoff\n");
    printf("  ←/→       - Adjust filter resonance\n");
    printf("  Q/W       - Decrease/increase attack time\n");
    printf("  E/R       - Decrease/increase release time\n");
    printf("  Z/X       - Decrease/increase LFO depth\n");
    printf("  ESC       - Quit\n\n");
    
    // Initialize synthesizer
    init_synth();
    print_status();
    
#ifdef USE_SDL
    // Initialize SDL
    if (!init_sdl()) {
        fprintf(stderr, "Warning: SDL initialization failed, continuing without visualization\n");
    }
#endif
    
    // Initialize PortAudio
    err = Pa_Initialize();
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
        return 1;
    }
    
    // Open audio stream
    err = Pa_OpenDefaultStream(&stream,
                               0,          // No input
                               2,          // Stereo output
                               paFloat32,  // 32-bit float
                               SAMPLE_RATE,
                               FRAMES_PER_BUFFER,
                               audio_callback,
                               NULL);
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
        Pa_Terminate();
        return 1;
    }
    
    // Start audio stream
    err = Pa_StartStream(stream);
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
        Pa_CloseStream(stream);
        Pa_Terminate();
        return 1;
    }
    
    printf("Audio engine started. Press ESC to quit.\n\n");
    
#ifdef USE_SDL
    // Main loop with SDL
    while (!g_should_quit) {
        handle_sdl_events();
        draw_waveform();
        SDL_Delay(16); // ~60 FPS
    }
    
    cleanup_sdl();
#else
    // Simple loop without SDL
    printf("Running without visualization. Press Ctrl+C to quit.\n");
    printf("(Compile with -DUSE_SDL and -lSDL2 for visualization)\n");
    Pa_Sleep(100000); // Sleep for a long time
#endif
    
    // Cleanup
    err = Pa_StopStream(stream);
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
    }
    
    err = Pa_CloseStream(stream);
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
    }
    
    Pa_Terminate();
    
    printf("\nSynthesizer terminated.\n");
    return 0;
}
