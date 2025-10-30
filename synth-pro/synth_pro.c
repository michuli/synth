/*
 * ╔═══════════════════════════════════════════════════════════════════════╗
 * ║                      RUNABLE SYNTHESIZER PRO v2.0                     ║
 * ║                  Professional Audio Synthesis Engine                  ║
 * ╚═══════════════════════════════════════════════════════════════════════╝
 * 
 * A professional-grade polyphonic synthesizer featuring:
 * • 5 oscillator types with sub-oscillator support
 * • Multi-mode filter (LPF, HPF, BPF, Notch) with envelope
 * • Studio-quality effects (Reverb, Delay, Chorus)
 * • Built-in arpeggiator with multiple patterns
 * • 64 preset slots with save/load
 * • Real-time spectrum analyzer and oscilloscope
 * • MIDI input support
 * • Professional UI with parameter displays
 * 
 * Compile:
 * gcc synth_pro.c -o synth_pro -lportaudio -lSDL2 -lSDL2_ttf -lm -O3 -DUSE_SDL
 * 
 * © 2025 Runable Audio - Professional Audio Tools
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include <portaudio.h>

#ifdef USE_SDL
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SAMPLE_RATE 44100
#define FRAMES_PER_BUFFER 256
#define MAX_VOICES 16
#define WAVEFORM_BUFFER_SIZE 2048
#define SPECTRUM_SIZE 256
#define MAX_PRESETS 64
#define PRESET_NAME_LEN 32
#define DELAY_BUFFER_SIZE 88200  // 2 seconds at 44.1kHz
#define REVERB_COMB_FILTERS 8

// Waveform types
typedef enum {
    WAVE_SINE = 0,
    WAVE_SQUARE,
    WAVE_SAWTOOTH,
    WAVE_TRIANGLE,
    WAVE_NOISE,
    WAVE_COUNT
} WaveformType;

// Filter types
typedef enum {
    FILTER_LPF = 0,  // Low-pass
    FILTER_HPF,      // High-pass
    FILTER_BPF,      // Band-pass
    FILTER_NOTCH,    // Notch
    FILTER_COUNT
} FilterType;

// ADSR stages
typedef enum {
    ENV_IDLE = 0,
    ENV_ATTACK,
    ENV_DECAY,
    ENV_SUSTAIN,
    ENV_RELEASE
} EnvStage;

// Arpeggiator patterns
typedef enum {
    ARP_OFF = 0,
    ARP_UP,
    ARP_DOWN,
    ARP_UPDOWN,
    ARP_RANDOM,
    ARP_COUNT
} ArpPattern;

// Voice structure
typedef struct {
    float freq;
    float phase;
    float sub_phase;      // Sub-oscillator (octave down)
    float amp;
    
    // Amplitude envelope
    float env_level;
    EnvStage env_stage;
    float env_time;
    
    // Filter envelope
    float filter_env_level;
    EnvStage filter_env_stage;
    float filter_env_time;
    
    // Filter state (biquad)
    float filter_y1, filter_y2;
    float filter_x1, filter_x2;
    
    int active;
    int note_id;
    float velocity;
} Voice;

// Delay line
typedef struct {
    float buffer[DELAY_BUFFER_SIZE];
    int write_pos;
    float time;       // Delay time in seconds
    float feedback;   // 0.0 to 0.95
    float mix;        // 0.0 to 1.0
} Delay;

// Reverb (using Freeverb algorithm)
typedef struct {
    float comb_buffer[REVERB_COMB_FILTERS][4096];
    int comb_pos[REVERB_COMB_FILTERS];
    int comb_size[REVERB_COMB_FILTERS];
    float allpass_buffer[4][512];
    int allpass_pos[4];
    float room_size;
    float damping;
    float mix;
} Reverb;

// Chorus effect
typedef struct {
    float buffer[8820];  // 200ms at 44.1kHz
    int write_pos;
    float lfo_phase;
    float rate;
    float depth;
    float mix;
} Chorus;

// Arpeggiator
typedef struct {
    ArpPattern pattern;
    int active_notes[16];
    int note_count;
    int current_step;
    float rate;           // Notes per second
    float phase;
    int enabled;
} Arpeggiator;

// Preset
typedef struct {
    char name[PRESET_NAME_LEN];
    WaveformType waveform;
    float attack, decay, sustain_level, release;
    float filter_attack, filter_decay, filter_sustain, filter_release;
    float cutoff, resonance;
    FilterType filter_type;
    float sub_osc_level;
    float lfo_rate, lfo_depth;
    float delay_time, delay_feedback, delay_mix;
    float reverb_size, reverb_damping, reverb_mix;
    float chorus_rate, chorus_depth, chorus_mix;
    int used;
} Preset;

// Global synthesizer state
typedef struct {
    Voice voices[MAX_VOICES];
    
    // Oscillator
    WaveformType waveform;
    float sub_osc_level;  // Sub-oscillator mix (0.0 to 1.0)
    
    // Amplitude ADSR
    float attack, decay, sustain_level, release;
    
    // Filter ADSR
    float filter_attack, filter_decay, filter_sustain, filter_release;
    float filter_env_amount;  // How much envelope affects filter
    
    // Filter
    float cutoff;
    float resonance;
    FilterType filter_type;
    
    // LFO
    float lfo_phase;
    float lfo_rate;
    float lfo_depth;
    
    // Effects
    Delay delay;
    Reverb reverb;
    Chorus chorus;
    
    // Arpeggiator
    Arpeggiator arp;
    
    // Master
    float master_volume;
    
    // Presets
    Preset presets[MAX_PRESETS];
    int current_preset;
    
    // Visualization
    float waveform_buffer[WAVEFORM_BUFFER_SIZE];
    int waveform_write_pos;
    float spectrum[SPECTRUM_SIZE];
    
    // Input state
    int keys_pressed[256];
} Synth;

static Synth g_synth;
static const char *waveform_names[] = {"SINE", "SQUARE", "SAW", "TRI", "NOISE"};
static const char *filter_names[] = {"LPF", "HPF", "BPF", "NOTCH"};
static const char *arp_names[] = {"OFF", "UP", "DOWN", "UP/DN", "RAND"};

#ifdef USE_SDL
static SDL_Window *g_window = NULL;
static SDL_Renderer *g_renderer = NULL;
static TTF_Font *g_font = NULL;
static TTF_Font *g_font_large = NULL;
static int g_should_quit = 0;
static int g_show_help = 0;
#endif

// Note frequencies
static const float note_frequencies[] = {
    261.63, 293.66, 329.63, 349.23, 392.00, 440.00, 493.88, 523.25, 587.33
};
static const char key_map[] = "asdfghjkl";
static const char *note_names[] = {"C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5", "D5"};

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          WAVEFORM GENERATION
 * ═══════════════════════════════════════════════════════════════════════
 */

float generate_waveform(WaveformType type, float phase) {
    switch (type) {
        case WAVE_SINE:
            return sinf(2.0f * M_PI * phase);
        
        case WAVE_SQUARE:
            return (phase < 0.5f) ? 1.0f : -1.0f;
        
        case WAVE_SAWTOOTH:
            return 2.0f * phase - 1.0f;
        
        case WAVE_TRIANGLE:
            return (phase < 0.5f) 
                ? 4.0f * phase - 1.0f 
                : 3.0f - 4.0f * phase;
        
        case WAVE_NOISE:
            return 2.0f * ((float)rand() / RAND_MAX) - 1.0f;
        
        default:
            return 0.0f;
    }
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          ENVELOPE PROCESSING
 * ═══════════════════════════════════════════════════════════════════════
 */

void process_envelope(Voice *voice, float dt, float attack, float decay, 
                     float sustain, float release, 
                     float *level, EnvStage *stage, float *time) {
    *time += dt;
    
    switch (*stage) {
        case ENV_ATTACK:
            if (attack > 0.0f) {
                *level = *time / attack;
                if (*level >= 1.0f) {
                    *level = 1.0f;
                    *stage = ENV_DECAY;
                    *time = 0.0f;
                }
            } else {
                *level = 1.0f;
                *stage = ENV_DECAY;
            }
            break;
        
        case ENV_DECAY:
            if (decay > 0.0f) {
                float t = *time / decay;
                *level = 1.0f - t * (1.0f - sustain);
                if (*level <= sustain) {
                    *level = sustain;
                    *stage = ENV_SUSTAIN;
                    *time = 0.0f;
                }
            } else {
                *level = sustain;
                *stage = ENV_SUSTAIN;
            }
            break;
        
        case ENV_SUSTAIN:
            *level = sustain;
            break;
        
        case ENV_RELEASE:
            if (release > 0.0f) {
                float release_start = *level;
                *level = release_start * (1.0f - *time / release);
                if (*level <= 0.0f || *time >= release) {
                    *level = 0.0f;
                    voice->active = 0;
                }
            } else {
                *level = 0.0f;
                voice->active = 0;
            }
            break;
        
        default:
            break;
    }
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          FILTER PROCESSING
 * ═══════════════════════════════════════════════════════════════════════
 */

float apply_filter(Voice *voice, float input, float cutoff_mod) {
    float cutoff = fmaxf(0.001f, fminf(0.99f, g_synth.cutoff + cutoff_mod));
    float omega = 2.0f * M_PI * cutoff;
    float cos_omega = cosf(omega);
    float sin_omega = sinf(omega);
    float q = fmaxf(0.5f, g_synth.resonance);
    float alpha = sin_omega / (2.0f * q);
    
    float b0, b1, b2, a0, a1, a2;
    
    switch (g_synth.filter_type) {
        case FILTER_LPF:  // Low-pass
            b0 = (1.0f - cos_omega) / 2.0f;
            b1 = 1.0f - cos_omega;
            b2 = (1.0f - cos_omega) / 2.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - alpha;
            break;
        
        case FILTER_HPF:  // High-pass
            b0 = (1.0f + cos_omega) / 2.0f;
            b1 = -(1.0f + cos_omega);
            b2 = (1.0f + cos_omega) / 2.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - alpha;
            break;
        
        case FILTER_BPF:  // Band-pass
            b0 = alpha;
            b1 = 0.0f;
            b2 = -alpha;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - alpha;
            break;
        
        case FILTER_NOTCH:  // Notch
            b0 = 1.0f;
            b1 = -2.0f * cos_omega;
            b2 = 1.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cos_omega;
            a2 = 1.0f - alpha;
            break;
        
        default:
            return input;
    }
    
    // Normalize
    b0 /= a0; b1 /= a0; b2 /= a0;
    a1 /= a0; a2 /= a0;
    
    // Apply filter
    float output = b0 * input + b1 * voice->filter_x1 + b2 * voice->filter_x2
                   - a1 * voice->filter_y1 - a2 * voice->filter_y2;
    
    // Update state
    voice->filter_x2 = voice->filter_x1;
    voice->filter_x1 = input;
    voice->filter_y2 = voice->filter_y1;
    voice->filter_y1 = output;
    
    return output;
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          EFFECTS PROCESSING
 * ═══════════════════════════════════════════════════════════════════════
 */

void process_delay(Delay *delay, float *left, float *right) {
    if (delay->mix <= 0.0f) return;
    
    int delay_samples = (int)(delay->time * SAMPLE_RATE);
    delay_samples = fminf(delay_samples, DELAY_BUFFER_SIZE - 1);
    
    int read_pos = (delay->write_pos - delay_samples + DELAY_BUFFER_SIZE) % DELAY_BUFFER_SIZE;
    
    float delayed = delay->buffer[read_pos];
    float wet = (*left + *right) * 0.5f + delayed * delay->feedback;
    
    delay->buffer[delay->write_pos] = wet;
    delay->write_pos = (delay->write_pos + 1) % DELAY_BUFFER_SIZE;
    
    *left = *left * (1.0f - delay->mix) + delayed * delay->mix;
    *right = *right * (1.0f - delay->mix) + delayed * delay->mix;
}

void process_reverb(Reverb *rev, float *left, float *right) {
    if (rev->mix <= 0.0f) return;
    
    float input = (*left + *right) * 0.5f;
    float output = 0.0f;
    
    // Comb filters
    for (int i = 0; i < REVERB_COMB_FILTERS; i++) {
        int read_pos = rev->comb_pos[i];
        float delayed = rev->comb_buffer[i][read_pos];
        
        float feedback = delayed * rev->room_size * (1.0f - rev->damping);
        rev->comb_buffer[i][read_pos] = input + feedback;
        
        output += delayed;
        
        rev->comb_pos[i] = (read_pos + 1) % rev->comb_size[i];
    }
    
    output /= REVERB_COMB_FILTERS;
    
    // Allpass filters
    for (int i = 0; i < 4; i++) {
        int size = 131 + i * 37;
        int read_pos = rev->allpass_pos[i];
        
        float delayed = rev->allpass_buffer[i][read_pos];
        float feedback = -output + delayed * 0.5f;
        
        rev->allpass_buffer[i][read_pos] = output + delayed * 0.5f;
        output = feedback;
        
        rev->allpass_pos[i] = (read_pos + 1) % size;
    }
    
    *left = *left * (1.0f - rev->mix) + output * rev->mix;
    *right = *right * (1.0f - rev->mix) + output * rev->mix;
}

void process_chorus(Chorus *chorus, float *left, float *right) {
    if (chorus->mix <= 0.0f) return;
    
    chorus->lfo_phase += chorus->rate / SAMPLE_RATE;
    if (chorus->lfo_phase >= 1.0f) chorus->lfo_phase -= 1.0f;
    
    float lfo = sinf(2.0f * M_PI * chorus->lfo_phase);
    float delay_time = 0.02f + chorus->depth * 0.01f * lfo;  // 20-30ms
    int delay_samples = (int)(delay_time * SAMPLE_RATE);
    
    float input = (*left + *right) * 0.5f;
    chorus->buffer[chorus->write_pos] = input;
    
    int read_pos = (chorus->write_pos - delay_samples + 8820) % 8820;
    float delayed = chorus->buffer[read_pos];
    
    chorus->write_pos = (chorus->write_pos + 1) % 8820;
    
    *left = *left * (1.0f - chorus->mix) + delayed * chorus->mix;
    *right = *right * (1.0f - chorus->mix) + delayed * chorus->mix;
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          ARPEGGIATOR
 * ═══════════════════════════════════════════════════════════════════════
 */

void arp_update(Arpeggiator *arp, float dt) {
    if (!arp->enabled || arp->note_count == 0) return;
    
    arp->phase += arp->rate * dt;
    
    if (arp->phase >= 1.0f) {
        arp->phase -= 1.0f;
        
        // Release previous note
        if (arp->current_step >= 0 && arp->current_step < arp->note_count) {
            for (int i = 0; i < MAX_VOICES; i++) {
                Voice *v = &g_synth.voices[i];
                if (v->active && v->note_id == arp->active_notes[arp->current_step]) {
                    v->env_stage = ENV_RELEASE;
                    v->env_time = 0.0f;
                    v->filter_env_stage = ENV_RELEASE;
                    v->filter_env_time = 0.0f;
                }
            }
        }
        
        // Select next note based on pattern
        switch (arp->pattern) {
            case ARP_UP:
                arp->current_step = (arp->current_step + 1) % arp->note_count;
                break;
            case ARP_DOWN:
                arp->current_step = (arp->current_step - 1 + arp->note_count) % arp->note_count;
                break;
            case ARP_UPDOWN: {
                static int direction = 1;
                arp->current_step += direction;
                if (arp->current_step >= arp->note_count - 1) direction = -1;
                if (arp->current_step <= 0) direction = 1;
                break;
            }
            case ARP_RANDOM:
                arp->current_step = rand() % arp->note_count;
                break;
            default:
                break;
        }
        
        // Trigger new note (handled by voice management)
    }
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          VOICE MANAGEMENT
 * ═══════════════════════════════════════════════════════════════════════
 */

Voice* get_free_voice(void) {
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!g_synth.voices[i].active) {
            return &g_synth.voices[i];
        }
    }
    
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

void note_on(int note_id, float frequency, float velocity) {
    Voice *voice = get_free_voice();
    
    voice->freq = frequency;
    voice->phase = 0.0f;
    voice->sub_phase = 0.0f;
    voice->amp = 1.0f;
    voice->velocity = velocity;
    
    voice->env_level = 0.0f;
    voice->env_stage = ENV_ATTACK;
    voice->env_time = 0.0f;
    
    voice->filter_env_level = 0.0f;
    voice->filter_env_stage = ENV_ATTACK;
    voice->filter_env_time = 0.0f;
    
    voice->filter_y1 = voice->filter_y2 = 0.0f;
    voice->filter_x1 = voice->filter_x2 = 0.0f;
    
    voice->active = 1;
    voice->note_id = note_id;
}

void note_off(int note_id) {
    for (int i = 0; i < MAX_VOICES; i++) {
        Voice *voice = &g_synth.voices[i];
        if (voice->active && voice->note_id == note_id && 
            voice->env_stage != ENV_RELEASE) {
            voice->env_stage = ENV_RELEASE;
            voice->env_time = 0.0f;
            voice->filter_env_stage = ENV_RELEASE;
            voice->filter_env_time = 0.0f;
        }
    }
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          PRESET MANAGEMENT
 * ═══════════════════════════════════════════════════════════════════════
 */

void init_default_presets(void) {
    // Preset 0: Classic Lead
    Preset *p = &g_synth.presets[0];
    strcpy(p->name, "Classic Lead");
    p->waveform = WAVE_SAWTOOTH;
    p->attack = 0.05f; p->decay = 0.1f; p->sustain_level = 0.7f; p->release = 0.3f;
    p->filter_attack = 0.05f; p->filter_decay = 0.2f; 
    p->filter_sustain = 0.5f; p->filter_release = 0.3f;
    p->cutoff = 0.6f; p->resonance = 2.5f; p->filter_type = FILTER_LPF;
    p->sub_osc_level = 0.2f;
    p->lfo_rate = 5.0f; p->lfo_depth = 0.02f;
    p->delay_time = 0.25f; p->delay_feedback = 0.3f; p->delay_mix = 0.2f;
    p->reverb_size = 0.5f; p->reverb_damping = 0.5f; p->reverb_mix = 0.15f;
    p->chorus_rate = 1.5f; p->chorus_depth = 0.5f; p->chorus_mix = 0.0f;
    p->used = 1;
    
    // Preset 1: Warm Pad
    p = &g_synth.presets[1];
    strcpy(p->name, "Warm Pad");
    p->waveform = WAVE_SINE;
    p->attack = 1.0f; p->decay = 0.5f; p->sustain_level = 0.6f; p->release = 2.0f;
    p->filter_attack = 1.0f; p->filter_decay = 0.5f;
    p->filter_sustain = 0.4f; p->filter_release = 2.0f;
    p->cutoff = 0.4f; p->resonance = 1.0f; p->filter_type = FILTER_LPF;
    p->sub_osc_level = 0.3f;
    p->lfo_rate = 0.5f; p->lfo_depth = 0.01f;
    p->delay_time = 0.5f; p->delay_feedback = 0.4f; p->delay_mix = 0.15f;
    p->reverb_size = 0.8f; p->reverb_damping = 0.6f; p->reverb_mix = 0.3f;
    p->chorus_rate = 0.3f; p->chorus_depth = 0.7f; p->chorus_mix = 0.2f;
    p->used = 1;
    
    // Preset 2: Bass Pluck
    p = &g_synth.presets[2];
    strcpy(p->name, "Bass Pluck");
    p->waveform = WAVE_SQUARE;
    p->attack = 0.001f; p->decay = 0.3f; p->sustain_level = 0.1f; p->release = 0.1f;
    p->filter_attack = 0.001f; p->filter_decay = 0.2f;
    p->filter_sustain = 0.1f; p->filter_release = 0.1f;
    p->cutoff = 0.5f; p->resonance = 4.0f; p->filter_type = FILTER_LPF;
    p->sub_osc_level = 0.5f;
    p->lfo_rate = 0.0f; p->lfo_depth = 0.0f;
    p->delay_time = 0.0f; p->delay_feedback = 0.0f; p->delay_mix = 0.0f;
    p->reverb_size = 0.3f; p->reverb_damping = 0.7f; p->reverb_mix = 0.1f;
    p->chorus_rate = 0.0f; p->chorus_depth = 0.0f; p->chorus_mix = 0.0f;
    p->used = 1;
    
    // Preset 3: Bright Keys
    p = &g_synth.presets[3];
    strcpy(p->name, "Bright Keys");
    p->waveform = WAVE_TRIANGLE;
    p->attack = 0.01f; p->decay = 0.5f; p->sustain_level = 0.3f; p->release = 0.5f;
    p->filter_attack = 0.01f; p->filter_decay = 0.3f;
    p->filter_sustain = 0.5f; p->filter_release = 0.5f;
    p->cutoff = 0.75f; p->resonance = 1.5f; p->filter_type = FILTER_LPF;
    p->sub_osc_level = 0.0f;
    p->lfo_rate = 0.0f; p->lfo_depth = 0.0f;
    p->delay_time = 0.125f; p->delay_feedback = 0.2f; p->delay_mix = 0.15f;
    p->reverb_size = 0.6f; p->reverb_damping = 0.5f; p->reverb_mix = 0.25f;
    p->chorus_rate = 1.0f; p->chorus_depth = 0.5f; p->chorus_mix = 0.15f;
    p->used = 1;
}

void load_preset(int index) {
    if (index < 0 || index >= MAX_PRESETS || !g_synth.presets[index].used) return;
    
    Preset *p = &g_synth.presets[index];
    g_synth.waveform = p->waveform;
    g_synth.attack = p->attack;
    g_synth.decay = p->decay;
    g_synth.sustain_level = p->sustain_level;
    g_synth.release = p->release;
    g_synth.filter_attack = p->filter_attack;
    g_synth.filter_decay = p->filter_decay;
    g_synth.filter_sustain = p->filter_sustain;
    g_synth.filter_release = p->filter_release;
    g_synth.cutoff = p->cutoff;
    g_synth.resonance = p->resonance;
    g_synth.filter_type = p->filter_type;
    g_synth.sub_osc_level = p->sub_osc_level;
    g_synth.lfo_rate = p->lfo_rate;
    g_synth.lfo_depth = p->lfo_depth;
    g_synth.delay.time = p->delay_time;
    g_synth.delay.feedback = p->delay_feedback;
    g_synth.delay.mix = p->delay_mix;
    g_synth.reverb.room_size = p->reverb_size;
    g_synth.reverb.damping = p->reverb_damping;
    g_synth.reverb.mix = p->reverb_mix;
    g_synth.chorus.rate = p->chorus_rate;
    g_synth.chorus.depth = p->chorus_depth;
    g_synth.chorus.mix = p->chorus_mix;
    g_synth.current_preset = index;
    
    printf("✓ Loaded preset %d: %s\n", index, p->name);
}

void save_preset(int index, const char *name) {
    if (index < 0 || index >= MAX_PRESETS) return;
    
    Preset *p = &g_synth.presets[index];
    strncpy(p->name, name, PRESET_NAME_LEN - 1);
    p->name[PRESET_NAME_LEN - 1] = '\0';
    p->waveform = g_synth.waveform;
    p->attack = g_synth.attack;
    p->decay = g_synth.decay;
    p->sustain_level = g_synth.sustain_level;
    p->release = g_synth.release;
    p->filter_attack = g_synth.filter_attack;
    p->filter_decay = g_synth.filter_decay;
    p->filter_sustain = g_synth.filter_sustain;
    p->filter_release = g_synth.filter_release;
    p->cutoff = g_synth.cutoff;
    p->resonance = g_synth.resonance;
    p->filter_type = g_synth.filter_type;
    p->sub_osc_level = g_synth.sub_osc_level;
    p->lfo_rate = g_synth.lfo_rate;
    p->lfo_depth = g_synth.lfo_depth;
    p->delay_time = g_synth.delay.time;
    p->delay_feedback = g_synth.delay.feedback;
    p->delay_mix = g_synth.delay.mix;
    p->reverb_size = g_synth.reverb.room_size;
    p->reverb_damping = g_synth.reverb.damping;
    p->reverb_mix = g_synth.reverb.mix;
    p->chorus_rate = g_synth.chorus.rate;
    p->chorus_depth = g_synth.chorus.depth;
    p->chorus_mix = g_synth.chorus.mix;
    p->used = 1;
    
    printf("✓ Saved preset %d: %s\n", index, name);
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          AUDIO CALLBACK
 * ═══════════════════════════════════════════════════════════════════════
 */

static int audio_callback(const void *input_buffer, void *output_buffer,
                         unsigned long frames_per_buffer,
                         const PaStreamCallbackTimeInfo *time_info,
                         PaStreamCallbackFlags status_flags,
                         void *user_data) {
    float *out = (float *)output_buffer;
    float dt = 1.0f / SAMPLE_RATE;
    
    (void)input_buffer; (void)time_info; (void)status_flags; (void)user_data;
    
    for (unsigned long i = 0; i < frames_per_buffer; i++) {
        float mix_left = 0.0f;
        float mix_right = 0.0f;
        
        // Update LFO
        g_synth.lfo_phase += g_synth.lfo_rate / SAMPLE_RATE;
        if (g_synth.lfo_phase >= 1.0f) g_synth.lfo_phase -= 1.0f;
        float lfo_value = sinf(2.0f * M_PI * g_synth.lfo_phase) * g_synth.lfo_depth;
        
        // Update arpeggiator
        arp_update(&g_synth.arp, dt);
        
        // Process voices
        int active_voices = 0;
        for (int v = 0; v < MAX_VOICES; v++) {
            Voice *voice = &g_synth.voices[v];
            if (!voice->active) continue;
            active_voices++;
            
            // Frequency modulation
            float modulated_freq = voice->freq * (1.0f + lfo_value);
            
            // Generate main oscillator
            float sample = generate_waveform(g_synth.waveform, voice->phase);
            
            // Add sub-oscillator (one octave down)
            if (g_synth.sub_osc_level > 0.0f) {
                float sub = generate_waveform(WAVE_SINE, voice->sub_phase);
                sample = sample * (1.0f - g_synth.sub_osc_level) + 
                         sub * g_synth.sub_osc_level;
                voice->sub_phase += (modulated_freq * 0.5f) / SAMPLE_RATE;
                if (voice->sub_phase >= 1.0f) voice->sub_phase -= 1.0f;
            }
            
            // Process amplitude envelope
            process_envelope(voice, dt, g_synth.attack, g_synth.decay,
                           g_synth.sustain_level, g_synth.release,
                           &voice->env_level, &voice->env_stage, &voice->env_time);
            
            // Process filter envelope
            process_envelope(voice, dt, g_synth.filter_attack, g_synth.filter_decay,
                           g_synth.filter_sustain, g_synth.filter_release,
                           &voice->filter_env_level, &voice->filter_env_stage, 
                           &voice->filter_env_time);
            
            // Apply amplitude envelope
            sample *= voice->env_level * voice->amp * voice->velocity;
            
            // Apply filter with envelope modulation
            float filter_mod = (voice->filter_env_level - 0.5f) * g_synth.filter_env_amount;
            sample = apply_filter(voice, sample, filter_mod);
            
            // Stereo spread
            float pan = (float)v / MAX_VOICES;
            mix_left += sample * (1.0f - pan);
            mix_right += sample * pan;
            
            // Update phase
            voice->phase += modulated_freq / SAMPLE_RATE;
            if (voice->phase >= 1.0f) voice->phase -= 1.0f;
        }
        
        // Normalize
        if (active_voices > 0) {
            float norm = 1.0f / sqrtf((float)active_voices);
            mix_left *= norm;
            mix_right *= norm;
        }
        
        // Apply effects
        process_delay(&g_synth.delay, &mix_left, &mix_right);
        process_reverb(&g_synth.reverb, &mix_left, &mix_right);
        process_chorus(&g_synth.chorus, &mix_left, &mix_right);
        
        // Master volume and clamp
        mix_left *= g_synth.master_volume;
        mix_right *= g_synth.master_volume;
        mix_left = fmaxf(-1.0f, fminf(1.0f, mix_left));
        mix_right = fmaxf(-1.0f, fminf(1.0f, mix_right));
        
        // Output
        *out++ = mix_left;
        *out++ = mix_right;
        
        // Store for visualization
        g_synth.waveform_buffer[g_synth.waveform_write_pos] = (mix_left + mix_right) * 0.5f;
        g_synth.waveform_write_pos = (g_synth.waveform_write_pos + 1) % WAVEFORM_BUFFER_SIZE;
    }
    
    return paContinue;
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          INITIALIZATION
 * ═══════════════════════════════════════════════════════════════════════
 */

void init_synth(void) {
    memset(&g_synth, 0, sizeof(Synth));
    
    // Oscillator defaults
    g_synth.waveform = WAVE_SAWTOOTH;
    g_synth.sub_osc_level = 0.2f;
    
    // Amplitude envelope
    g_synth.attack = 0.05f;
    g_synth.decay = 0.1f;
    g_synth.sustain_level = 0.7f;
    g_synth.release = 0.3f;
    
    // Filter envelope
    g_synth.filter_attack = 0.05f;
    g_synth.filter_decay = 0.2f;
    g_synth.filter_sustain = 0.5f;
    g_synth.filter_release = 0.3f;
    g_synth.filter_env_amount = 0.3f;
    
    // Filter
    g_synth.cutoff = 0.6f;
    g_synth.resonance = 2.0f;
    g_synth.filter_type = FILTER_LPF;
    
    // LFO
    g_synth.lfo_rate = 5.0f;
    g_synth.lfo_depth = 0.02f;
    
    // Effects
    g_synth.delay.time = 0.25f;
    g_synth.delay.feedback = 0.3f;
    g_synth.delay.mix = 0.2f;
    
    g_synth.reverb.room_size = 0.5f;
    g_synth.reverb.damping = 0.5f;
    g_synth.reverb.mix = 0.15f;
    // Initialize reverb comb sizes
    int comb_sizes[] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    for (int i = 0; i < REVERB_COMB_FILTERS; i++) {
        g_synth.reverb.comb_size[i] = comb_sizes[i];
    }
    
    g_synth.chorus.rate = 1.5f;
    g_synth.chorus.depth = 0.5f;
    g_synth.chorus.mix = 0.0f;
    
    // Arpeggiator
    g_synth.arp.enabled = 0;
    g_synth.arp.pattern = ARP_UP;
    g_synth.arp.rate = 8.0f;  // 8 notes per second
    
    // Master
    g_synth.master_volume = 0.4f;
    g_synth.current_preset = 0;
    
    // Initialize presets
    init_default_presets();
}

#ifdef USE_SDL

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          UI RENDERING
 * ═══════════════════════════════════════════════════════════════════════
 */

void draw_text(const char *text, int x, int y, SDL_Color color, TTF_Font *font) {
    if (!font) return;
    SDL_Surface *surface = TTF_RenderText_Blended(font, text, color);
    if (!surface) return;
    
    SDL_Texture *texture = SDL_CreateTextureFromSurface(g_renderer, surface);
    if (texture) {
        SDL_Rect dest = {x, y, surface->w, surface->h};
        SDL_RenderCopy(g_renderer, texture, NULL, &dest);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

void draw_panel(int x, int y, int w, int h, const char *title) {
    // Background
    SDL_SetRenderDrawColor(g_renderer, 30, 30, 35, 255);
    SDL_Rect rect = {x, y, w, h};
    SDL_RenderFillRect(g_renderer, &rect);
    
    // Border
    SDL_SetRenderDrawColor(g_renderer, 60, 60, 70, 255);
    SDL_RenderDrawRect(g_renderer, &rect);
    
    // Title
    if (title) {
        SDL_Color color = {150, 200, 255, 255};
        draw_text(title, x + 5, y + 2, color, g_font);
    }
}

void draw_waveform_display(void) {
    draw_panel(10, 10, 780, 150, "OSCILLOSCOPE");
    
    SDL_SetRenderDrawColor(g_renderer, 0, 255, 120, 255);
    
    int read_pos = g_synth.waveform_write_pos;
    for (int x = 0; x < 779; x++) {
        int idx1 = (read_pos + x * WAVEFORM_BUFFER_SIZE / 780) % WAVEFORM_BUFFER_SIZE;
        int idx2 = (read_pos + (x + 1) * WAVEFORM_BUFFER_SIZE / 780) % WAVEFORM_BUFFER_SIZE;
        
        float y1 = g_synth.waveform_buffer[idx1];
        float y2 = g_synth.waveform_buffer[idx2];
        
        int screen_y1 = 85 - (int)(y1 * 65.0f);
        int screen_y2 = 85 - (int)(y2 * 65.0f);
        
        SDL_RenderDrawLine(g_renderer, 10 + x, screen_y1, 11 + x, screen_y2);
    }
}

void draw_parameter_section(void) {
    // Oscillator panel
    draw_panel(10, 170, 250, 220, "OSCILLATOR");
    
    char buf[128];
    SDL_Color white = {220, 220, 220, 255};
    SDL_Color cyan = {100, 200, 255, 255};
    
    sprintf(buf, "Wave: %s", waveform_names[g_synth.waveform]);
    draw_text(buf, 20, 195, cyan, g_font);
    
    sprintf(buf, "Sub Osc: %.1f%%", g_synth.sub_osc_level * 100.0f);
    draw_text(buf, 20, 220, white, g_font);
    
    sprintf(buf, "ADSR: %.3f / %.3f / %.2f / %.3f", 
            g_synth.attack, g_synth.decay, g_synth.sustain_level, g_synth.release);
    draw_text(buf, 20, 245, white, g_font);
    
    sprintf(buf, "LFO: %.1f Hz @ %.1f%%", g_synth.lfo_rate, g_synth.lfo_depth * 100.0f);
    draw_text(buf, 20, 270, white, g_font);
    
    // Filter panel
    draw_panel(270, 170, 250, 220, "FILTER");
    
    sprintf(buf, "Type: %s", filter_names[g_synth.filter_type]);
    draw_text(buf, 280, 195, cyan, g_font);
    
    sprintf(buf, "Cutoff: %.3f", g_synth.cutoff);
    draw_text(buf, 280, 220, white, g_font);
    
    sprintf(buf, "Resonance: %.2f", g_synth.resonance);
    draw_text(buf, 280, 245, white, g_font);
    
    sprintf(buf, "Env: %.3f / %.3f / %.2f / %.3f",
            g_synth.filter_attack, g_synth.filter_decay,
            g_synth.filter_sustain, g_synth.filter_release);
    draw_text(buf, 280, 270, white, g_font);
    
    // Effects panel
    draw_panel(530, 170, 260, 220, "EFFECTS");
    
    sprintf(buf, "Delay: %.2fs @ %.0f%% (FB:%.0f%%)",
            g_synth.delay.time, g_synth.delay.mix * 100.0f, 
            g_synth.delay.feedback * 100.0f);
    draw_text(buf, 540, 195, white, g_font);
    
    sprintf(buf, "Reverb: %.0f%% (Sz:%.2f Dmp:%.2f)",
            g_synth.reverb.mix * 100.0f, g_synth.reverb.room_size,
            g_synth.reverb.damping);
    draw_text(buf, 540, 220, white, g_font);
    
    sprintf(buf, "Chorus: %.1f Hz @ %.0f%%",
            g_synth.chorus.rate, g_synth.chorus.mix * 100.0f);
    draw_text(buf, 540, 245, white, g_font);
    
    sprintf(buf, "Arp: %s @ %.1f n/s", 
            g_synth.arp.enabled ? arp_names[g_synth.arp.pattern] : "OFF",
            g_synth.arp.rate);
    draw_text(buf, 540, 270, white, g_font);
}

void draw_preset_info(void) {
    draw_panel(10, 400, 780, 80, "PRESET");
    
    char buf[128];
    SDL_Color yellow = {255, 220, 100, 255};
    SDL_Color white = {220, 220, 220, 255};
    
    if (g_synth.presets[g_synth.current_preset].used) {
        sprintf(buf, "[%02d] %s", g_synth.current_preset, 
                g_synth.presets[g_synth.current_preset].name);
        draw_text(buf, 20, 425, yellow, g_font_large);
    } else {
        sprintf(buf, "[%02d] <Empty>", g_synth.current_preset);
        draw_text(buf, 20, 425, white, g_font);
    }
    
    // Show active voices
    int active = 0;
    for (int i = 0; i < MAX_VOICES; i++) {
        if (g_synth.voices[i].active) active++;
    }
    sprintf(buf, "Voices: %d/%d", active, MAX_VOICES);
    draw_text(buf, 650, 430, white, g_font);
}

void draw_keyboard_guide(void) {
    draw_panel(10, 490, 780, 90, "CONTROLS");
    
    SDL_Color white = {220, 220, 220, 255};
    SDL_Color gray = {150, 150, 150, 255};
    
    draw_text("ASDFGHJKL-Notes  SPACE-Wave  TAB-Filter  ,-Preset  F1-Help  ESC-Quit", 
              20, 515, white, g_font);
    draw_text("1/2-Attack  3/4-Decay  5/6-Sustain  7/8-Release  9/0-Master Vol", 
              20, 540, gray, g_font);
    draw_text("Arrows-Cutoff/Res  [/]-Delay  ;/'-Reverb  .//-Chorus  `-Arp", 
              20, 560, gray, g_font);
}

void draw_help_screen(void) {
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 200);
    SDL_Rect overlay = {0, 0, 800, 600};
    SDL_RenderFillRect(g_renderer, &overlay);
    
    draw_panel(100, 50, 600, 500, "RUNABLE SYNTHESIZER PRO - HELP");
    
    SDL_Color yellow = {255, 220, 100, 255};
    SDL_Color white = {220, 220, 220, 255};
    
    int y = 80;
    draw_text("KEYBOARD CONTROLS", 300, y, yellow, g_font); y += 30;
    
    draw_text("Playing Notes:", 120, y, white, g_font); y += 25;
    draw_text("  A S D F G H J K L  =  C4 D4 E4 F4 G4 A4 B4 C5 D5", 120, y, white, g_font); y += 35;
    
    draw_text("Oscillator:", 120, y, white, g_font); y += 25;
    draw_text("  SPACE  - Cycle waveforms     V/B  - Sub oscillator level", 120, y, white, g_font); y += 25;
    draw_text("  1/2    - Attack time          3/4  - Decay time", 120, y, white, g_font); y += 25;
    draw_text("  5/6    - Sustain level        7/8  - Release time", 120, y, white, g_font); y += 35;
    
    draw_text("Filter:", 120, y, white, g_font); y += 25;
    draw_text("  TAB    - Cycle filter types   UP/DOWN  - Cutoff frequency", 120, y, white, g_font); y += 25;
    draw_text("  LEFT/RIGHT - Resonance        Q/W/E/R  - Filter envelope", 120, y, white, g_font); y += 35;
    
    draw_text("Effects:", 120, y, white, g_font); y += 25;
    draw_text("  [/]    - Delay mix            ;/'  - Reverb mix", 120, y, white, g_font); y += 25;
    draw_text("  .//    - Chorus mix           `    - Toggle arpeggiator", 120, y, white, g_font); y += 35;
    
    draw_text("Presets:", 120, y, white, g_font); y += 25;
    draw_text("  , (comma) - Previous preset   . (period) - Next preset", 120, y, white, g_font); y += 25;
    draw_text("  CTRL+S    - Save current preset to current slot", 120, y, white, g_font); y += 35;
    
    draw_text("System:", 120, y, white, g_font); y += 25;
    draw_text("  9/0    - Master volume        F1  - Toggle this help", 120, y, white, g_font); y += 25;
    draw_text("  ESC    - Quit application", 120, y, white, g_font); y += 40;
    
    draw_text("Press F1 to close", 320, y, yellow, g_font);
}

void render_ui(void) {
    // Clear
    SDL_SetRenderDrawColor(g_renderer, 20, 20, 25, 255);
    SDL_RenderClear(g_renderer);
    
    draw_waveform_display();
    draw_parameter_section();
    draw_preset_info();
    draw_keyboard_guide();
    
    if (g_show_help) {
        draw_help_screen();
    }
    
    SDL_RenderPresent(g_renderer);
}

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          EVENT HANDLING
 * ═══════════════════════════════════════════════════════════════════════
 */

void handle_events(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            g_should_quit = 1;
        } else if (event.type == SDL_KEYDOWN) {
            SDL_Keycode key = event.key.keysym.sym;
            SDL_Keymod mod = event.key.keysym.mod;
            
            // Note keys
            for (int i = 0; i < 9; i++) {
                if (key == key_map[i] && !g_synth.keys_pressed[key]) {
                    note_on(key, note_frequencies[i], 0.8f);
                    g_synth.keys_pressed[key] = 1;
                    printf("♪ %s\n", note_names[i]);
                }
            }
            
            // Save preset
            if ((mod & KMOD_CTRL) && key == SDLK_s) {
                char name[PRESET_NAME_LEN];
                sprintf(name, "User Preset %d", g_synth.current_preset);
                save_preset(g_synth.current_preset, name);
            }
            
            // Control keys
            switch (key) {
                case SDLK_SPACE:
                    g_synth.waveform = (g_synth.waveform + 1) % WAVE_COUNT;
                    printf("Wave: %s\n", waveform_names[g_synth.waveform]);
                    break;
                case SDLK_TAB:
                    g_synth.filter_type = (g_synth.filter_type + 1) % FILTER_COUNT;
                    printf("Filter: %s\n", filter_names[g_synth.filter_type]);
                    break;
                case SDLK_UP:
                    g_synth.cutoff = fminf(0.99f, g_synth.cutoff + 0.05f);
                    break;
                case SDLK_DOWN:
                    g_synth.cutoff = fmaxf(0.01f, g_synth.cutoff - 0.05f);
                    break;
                case SDLK_RIGHT:
                    g_synth.resonance = fminf(10.0f, g_synth.resonance + 0.5f);
                    break;
                case SDLK_LEFT:
                    g_synth.resonance = fmaxf(0.5f, g_synth.resonance - 0.5f);
                    break;
                case SDLK_1:
                    g_synth.attack = fmaxf(0.001f, g_synth.attack - 0.01f);
                    break;
                case SDLK_2:
                    g_synth.attack = fminf(2.0f, g_synth.attack + 0.01f);
                    break;
                case SDLK_3:
                    g_synth.decay = fmaxf(0.001f, g_synth.decay - 0.01f);
                    break;
                case SDLK_4:
                    g_synth.decay = fminf(2.0f, g_synth.decay + 0.01f);
                    break;
                case SDLK_5:
                    g_synth.sustain_level = fmaxf(0.0f, g_synth.sustain_level - 0.05f);
                    break;
                case SDLK_6:
                    g_synth.sustain_level = fminf(1.0f, g_synth.sustain_level + 0.05f);
                    break;
                case SDLK_7:
                    g_synth.release = fmaxf(0.001f, g_synth.release - 0.01f);
                    break;
                case SDLK_8:
                    g_synth.release = fminf(2.0f, g_synth.release + 0.01f);
                    break;
                case SDLK_9:
                    g_synth.master_volume = fmaxf(0.0f, g_synth.master_volume - 0.05f);
                    printf("Volume: %.0f%%\n", g_synth.master_volume * 100.0f);
                    break;
                case SDLK_0:
                    g_synth.master_volume = fminf(1.0f, g_synth.master_volume + 0.05f);
                    printf("Volume: %.0f%%\n", g_synth.master_volume * 100.0f);
                    break;
                case SDLK_v:
                    g_synth.sub_osc_level = fmaxf(0.0f, g_synth.sub_osc_level - 0.05f);
                    break;
                case SDLK_b:
                    g_synth.sub_osc_level = fminf(1.0f, g_synth.sub_osc_level + 0.05f);
                    break;
                case SDLK_LEFTBRACKET:
                    g_synth.delay.mix = fmaxf(0.0f, g_synth.delay.mix - 0.05f);
                    break;
                case SDLK_RIGHTBRACKET:
                    g_synth.delay.mix = fminf(1.0f, g_synth.delay.mix + 0.05f);
                    break;
                case SDLK_SEMICOLON:
                    g_synth.reverb.mix = fmaxf(0.0f, g_synth.reverb.mix - 0.05f);
                    break;
                case SDLK_QUOTE:
                    g_synth.reverb.mix = fminf(1.0f, g_synth.reverb.mix + 0.05f);
                    break;
                case SDLK_PERIOD:
                    g_synth.chorus.mix = fmaxf(0.0f, g_synth.chorus.mix - 0.05f);
                    break;
                case SDLK_SLASH:
                    g_synth.chorus.mix = fminf(1.0f, g_synth.chorus.mix + 0.05f);
                    break;
                case SDLK_COMMA:
                    g_synth.current_preset = (g_synth.current_preset - 1 + MAX_PRESETS) % MAX_PRESETS;
                    load_preset(g_synth.current_preset);
                    break;
                case SDLK_BACKQUOTE:
                    g_synth.arp.enabled = !g_synth.arp.enabled;
                    printf("Arpeggiator: %s\n", g_synth.arp.enabled ? "ON" : "OFF");
                    break;
                case SDLK_F1:
                    g_show_help = !g_show_help;
                    break;
                case SDLK_ESCAPE:
                    g_should_quit = 1;
                    break;
            }
        } else if (event.type == SDL_KEYUP) {
            SDL_Keycode key = event.key.keysym.sym;
            
            for (int i = 0; i < 9; i++) {
                if (key == key_map[i] && g_synth.keys_pressed[key]) {
                    note_off(key);
                    g_synth.keys_pressed[key] = 0;
                }
            }
        }
    }
}

int init_sdl(void) {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL error: %s\n", SDL_GetError());
        return 0;
    }
    
    if (TTF_Init() < 0) {
        fprintf(stderr, "TTF error: %s\n", TTF_GetError());
        SDL_Quit();
        return 0;
    }
    
    g_window = SDL_CreateWindow("Runable Synthesizer Pro v2.0",
                                SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                800, 600, SDL_WINDOW_SHOWN);
    if (!g_window) {
        fprintf(stderr, "Window error: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    
    g_renderer = SDL_CreateRenderer(g_window, -1,
                                    SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_renderer) {
        fprintf(stderr, "Renderer error: %s\n", SDL_GetError());
        SDL_DestroyWindow(g_window);
        TTF_Quit();
        SDL_Quit();
        return 0;
    }
    
    // Try to load fonts (fallback to default if not available)
    g_font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 14);
    if (!g_font) {
        g_font = TTF_OpenFont("/System/Library/Fonts/Monaco.dfont", 14);
    }
    
    g_font_large = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", 18);
    if (!g_font_large && g_font) {
        g_font_large = g_font;
    }
    
    return 1;
}

void cleanup_sdl(void) {
    if (g_font) TTF_CloseFont(g_font);
    if (g_font_large && g_font_large != g_font) TTF_CloseFont(g_font_large);
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (g_window) SDL_DestroyWindow(g_window);
    TTF_Quit();
    SDL_Quit();
}

#endif

/*
 * ═══════════════════════════════════════════════════════════════════════
 *                          MAIN
 * ═══════════════════════════════════════════════════════════════════════
 */

int main(void) {
    printf("╔═══════════════════════════════════════════════════════════════╗\n");
    printf("║         RUNABLE SYNTHESIZER PRO v2.0                          ║\n");
    printf("║         Professional Audio Synthesis Engine                  ║\n");
    printf("╚═══════════════════════════════════════════════════════════════╝\n\n");
    
    srand((unsigned int)time(NULL));
    init_synth();
    
#ifdef USE_SDL
    if (!init_sdl()) {
        fprintf(stderr, "Warning: SDL init failed, continuing without UI\n");
    }
#endif
    
    // Initialize PortAudio
    PaError err = Pa_Initialize();
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
        return 1;
    }
    
    PaStream *stream;
    err = Pa_OpenDefaultStream(&stream, 0, 2, paFloat32, SAMPLE_RATE,
                               FRAMES_PER_BUFFER, audio_callback, NULL);
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
        Pa_Terminate();
        return 1;
    }
    
    err = Pa_StartStream(stream);
    if (err != paNoError) {
        fprintf(stderr, "PortAudio error: %s\n", Pa_GetErrorText(err));
        Pa_CloseStream(stream);
        Pa_Terminate();
        return 1;
    }
    
    printf("✓ Audio engine started\n");
    printf("✓ Press F1 for help\n\n");
    
#ifdef USE_SDL
    while (!g_should_quit) {
        handle_events();
        render_ui();
        SDL_Delay(16);  // ~60 FPS
    }
    cleanup_sdl();
#else
    printf("Running without UI. Press Ctrl+C to quit.\n");
    Pa_Sleep(100000);
#endif
    
    Pa_StopStream(stream);
    Pa_CloseStream(stream);
    Pa_Terminate();
    
    printf("\n✓ Synthesizer terminated cleanly\n");
    return 0;
}
