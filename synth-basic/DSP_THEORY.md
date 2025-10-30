# Digital Signal Processing Theory for the Synthesizer

This document explains the mathematical foundations and DSP algorithms used in the real-time audio synthesizer.

---

## Table of Contents
1. [Waveform Generation](#waveform-generation)
2. [ADSR Envelope](#adsr-envelope)
3. [Digital Filtering](#digital-filtering)
4. [LFO Modulation](#lfo-modulation)
5. [Voice Mixing](#voice-mixing)
6. [Real-Time Audio Processing](#real-time-audio-processing)

---

## Waveform Generation

### Phase Accumulation
All oscillators use **phase accumulation** to generate waveforms:

```
phase(n+1) = phase(n) + (frequency / sample_rate)
```

The phase wraps around when it reaches 1.0:
```
if phase ≥ 1.0:
    phase = phase - 1.0
```

This creates a **phase ramp** from 0 to 1 that repeats at the desired frequency.

### Sine Wave
The sine wave is the purest tone, containing only a fundamental frequency with no harmonics.

**Mathematical Formula:**
```
y(t) = A × sin(2π × phase)
```

Where:
- `A` = amplitude (0 to 1)
- `phase` = current phase (0 to 1)
- Output range: [-A, +A]

**C Implementation:**
```c
float sample = amplitude * sinf(2.0f * M_PI * phase);
```

**Frequency Spectrum:**
- Single frequency component at fundamental
- No harmonics (pure tone)

### Square Wave
A square wave alternates between two levels, creating a **rich harmonic spectrum**.

**Mathematical Formula:**
```
y(t) = A × sign(sin(2π × phase))
```

Simplified:
```
y(t) = +A  if phase < 0.5
       -A  if phase ≥ 0.5
```

**C Implementation:**
```c
float sample = (phase < 0.5f) ? amplitude : -amplitude;
```

**Frequency Spectrum:**
- Fundamental frequency + odd harmonics (3f, 5f, 7f, ...)
- Harmonic amplitudes decrease as 1/n
- Bright, hollow sound

**Fourier Series:**
```
square(t) = (4/π) × Σ[n=1,3,5,...] (sin(n×2π×f×t) / n)
```

### Sawtooth Wave
A sawtooth wave provides a **full harmonic spectrum** (all harmonics).

**Mathematical Formula:**
```
y(t) = 2 × phase - 1
```

This creates a linear ramp from -1 to +1.

**C Implementation:**
```c
float sample = 2.0f * phase - 1.0f;
```

**Frequency Spectrum:**
- Fundamental + all harmonics (2f, 3f, 4f, ...)
- Harmonic amplitudes decrease as 1/n
- Bright, buzzy sound

**Fourier Series:**
```
sawtooth(t) = (2/π) × Σ[n=1,∞] ((-1)^(n+1) × sin(n×2π×f×t) / n)
```

### White Noise
Random signal with **equal power across all frequencies**.

**Mathematical Formula:**
```
y(t) = random(-1, +1)
```

**C Implementation:**
```c
float sample = 2.0f * ((float)rand() / RAND_MAX) - 1.0f;
```

**Frequency Spectrum:**
- Flat spectrum (all frequencies present)
- Non-deterministic
- Used for percussion, wind sounds, etc.

---

## ADSR Envelope

The **ADSR (Attack, Decay, Sustain, Release)** envelope shapes the amplitude of a sound over time.

### Envelope Stages

```
Level
  1.0 |     /\___
      |    /  \  \___
      |   /    \     \___
  0.7 |  /      \_______\___
      | /                   \___
  0.0 |/________________________\___
      A    D    S              R
      
      A = Attack
      D = Decay
      S = Sustain
      R = Release
```

### Attack Phase (A)
Linear ramp from 0 to 1 over attack time.

**Formula:**
```
level(t) = t / attack_time
```

**Condition:**
```
if level ≥ 1.0:
    stage = DECAY
```

**Purpose:** Controls how quickly the sound reaches peak volume when a key is pressed.

### Decay Phase (D)
Linear ramp from 1 to sustain level over decay time.

**Formula:**
```
level(t) = 1 - (t / decay_time) × (1 - sustain_level)
```

**Condition:**
```
if level ≤ sustain_level:
    stage = SUSTAIN
```

**Purpose:** Natural fade after the initial attack, like a piano string settling.

### Sustain Phase (S)
Constant level while key is held.

**Formula:**
```
level(t) = sustain_level
```

**Purpose:** Held portion of the note (e.g., organ, sustained string).

### Release Phase (R)
Linear ramp from current level to 0 over release time (triggered on key release).

**Formula:**
```
level(t) = initial_level × (1 - t / release_time)
```

**Condition:**
```
if level ≤ 0.0:
    voice.active = false
```

**Purpose:** Natural decay when key is released (like letting go of a piano key).

### Envelope Application
The envelope multiplies the oscillator output sample-by-sample:

```c
float sample = generate_waveform(phase);  // Raw waveform
sample *= envelope_level;                 // Apply envelope
```

---

## Digital Filtering

### Low-Pass Filter Theory

A **low-pass filter** allows frequencies below a cutoff to pass through while attenuating higher frequencies.

**Frequency Response:**
```
Gain (dB)
   0 |────────╲
     |         ╲
 -20 |          ╲___
     |              ╲___
 -40 |                  ╲___
     └────────┬──────────────> Frequency
           cutoff
```

### Biquad Filter Implementation

We use a **2nd-order IIR (Infinite Impulse Response)** biquad filter.

**Transfer Function:**
```
        b₀ + b₁×z⁻¹ + b₂×z⁻²
H(z) = ───────────────────────
        1 + a₁×z⁻¹ + a₂×z⁻²
```

**Difference Equation:**
```
y[n] = b₀×x[n] + b₁×x[n-1] + b₂×x[n-2]
       - a₁×y[n-1] - a₂×y[n-2]
```

Where:
- `x[n]` = input sample
- `y[n]` = output sample
- `b₀, b₁, b₂` = feedforward coefficients
- `a₁, a₂` = feedback coefficients

### Coefficient Calculation

Given:
- `cutoff` = normalized frequency (0 to 1, where 1 = Nyquist = sample_rate/2)
- `Q` = resonance/quality factor

**Normalized angular frequency:**
```
ω = 2π × cutoff
```

**Alpha term:**
```
α = sin(ω) / (2Q)
```

**Low-pass filter coefficients:**
```
b₀ = (1 - cos(ω)) / 2
b₁ = 1 - cos(ω)
b₂ = (1 - cos(ω)) / 2
a₀ = 1 + α
a₁ = -2 × cos(ω)
a₂ = 1 - α
```

**Normalization (divide by a₀):**
```
b₀ /= a₀
b₁ /= a₀
b₂ /= a₀
a₁ /= a₀
a₂ /= a₀
```

### Resonance (Q Factor)

The Q factor controls the **sharpness of the cutoff**:

- **Q = 0.707** (√2/2): Butterworth response (maximally flat)
- **Q = 1.0**: Slight resonance
- **Q > 2.0**: Pronounced peak at cutoff frequency
- **Q > 5.0**: Self-oscillation possible

**Frequency response with varying Q:**
```
Gain (dB)
  +6 |           Q=5
   0 |─────────/\╲
  -6 |        │  │╲___
 -12 |    Q=1 │  │    ╲___
 -18 |   /╲   │  │        ╲___
     └───┴────┴──┴──────────────> Frequency
              cutoff
```

---

## LFO Modulation

**LFO (Low Frequency Oscillator)** modulates parameters at sub-audio rates (typically 0.1-20 Hz).

### Vibrato (Pitch Modulation)

**Formula:**
```
modulated_freq = base_freq × (1 + depth × sin(2π × lfo_phase))
```

**Example:**
- Base frequency: 440 Hz (A4)
- LFO rate: 5 Hz
- LFO depth: 0.02 (2%)

Result: Frequency oscillates between 431.2 Hz and 448.8 Hz at 5 Hz rate.

**Phase Accumulation:**
```
lfo_phase += lfo_rate / sample_rate
if lfo_phase ≥ 1.0:
    lfo_phase -= 1.0
```

### Typical LFO Applications

1. **Vibrato**: Pitch modulation (depth: 0.01-0.05)
2. **Tremolo**: Amplitude modulation (depth: 0.1-0.5)
3. **Wah-wah**: Filter cutoff modulation (depth: 0.3-0.7)

---

## Voice Mixing

### Polyphonic Mixing

With multiple voices playing simultaneously, we must mix them carefully to avoid clipping.

**Basic Mixing:**
```
output = voice₁ + voice₂ + ... + voiceₙ
```

**Problem:** If all voices output ±1.0, total can reach ±16.0 (with 16 voices), causing **digital clipping**.

### Normalization Strategy

**Equal Power Normalization:**
```
normalization_factor = 1 / sqrt(active_voice_count)
output = normalization_factor × (voice₁ + voice₂ + ... + voiceₙ)
```

**Why square root?**
- Audio power is proportional to amplitude²
- To maintain constant perceived loudness, scale by 1/√n
- This is better than linear scaling (1/n), which makes many voices too quiet

**Example:**
- 1 voice: scale by 1.0 (100%)
- 4 voices: scale by 0.5 (50%)
- 16 voices: scale by 0.25 (25%)

### Stereo Panning

To create stereo width, we pan voices across the stereo field:

**Pan Law (constant power):**
```
left_gain = cos(pan × π/2)
right_gain = sin(pan × π/2)
```

Where pan ∈ [0, 1]:
- 0 = full left
- 0.5 = center
- 1 = full right

**In our implementation:**
```c
float pan = (float)voice_index / MAX_VOICES;
output_left += sample × (1.0f - pan);
output_right += sample × pan;
```

---

## Real-Time Audio Processing

### Sample Rate

**Sample Rate = 44100 Hz** means:
- 44,100 samples per second
- Nyquist frequency = 22,050 Hz (maximum representable frequency)
- Time between samples = 1/44100 ≈ 22.7 μs

**Why 44.1 kHz?**
- Human hearing range: ~20 Hz to 20 kHz
- Nyquist theorem: sample rate must be > 2× highest frequency
- 44.1 kHz safely captures 20 kHz with margin for anti-aliasing filters

### Buffer Size

**Buffer Size = 256 frames**

**Latency Calculation:**
```
latency = buffer_size / sample_rate
        = 256 / 44100
        ≈ 5.8 milliseconds
```

**Trade-offs:**
- **Smaller buffer**: Lower latency, higher CPU usage, risk of dropouts
- **Larger buffer**: Higher latency, lower CPU usage, more stable

**Typical values:**
- 64 frames: ~1.5ms (very low latency, for live performance)
- 256 frames: ~5.8ms (good balance)
- 1024 frames: ~23ms (high latency, very stable)

### PortAudio Callback

The audio callback must be **real-time safe**:

✅ **Allowed:**
- Simple arithmetic
- Reading/writing lock-free data structures
- Generating samples algorithmically

❌ **Forbidden:**
- Memory allocation (malloc, new)
- Mutex locks
- File I/O
- System calls
- Logging (in production)

**Callback execution time must be < buffer_duration:**
```
If processing 256 frames takes > 5.8ms:
    → Buffer underrun
    → Audio glitches/dropouts
```

### Interleaved Stereo Format

PortAudio delivers audio in **interleaved stereo**:

```
Buffer layout:
[L₀, R₀, L₁, R₁, L₂, R₂, ..., Lₙ, Rₙ]

Sample 0: Left=L₀, Right=R₀
Sample 1: Left=L₁, Right=R₁
...
```

**Writing to buffer:**
```c
*output++ = left_sample;   // Write left channel
*output++ = right_sample;  // Write right channel
```

---

## Aliasing and Nyquist Theorem

### Nyquist Theorem
To accurately represent a signal at frequency `f`, you must sample at rate > 2f.

**Example:**
- Generate 10 kHz tone at 44.1 kHz sample rate: ✅ OK (2× 10k = 20k < 44.1k)
- Generate 25 kHz tone at 44.1 kHz sample rate: ❌ Aliases to 19.1 kHz

### Aliasing in Square/Sawtooth Waves

Square and sawtooth waves contain **infinite harmonics** in theory:
- Square: harmonics at 3f, 5f, 7f, 9f, ...
- Sawtooth: harmonics at 2f, 3f, 4f, 5f, ...

**Problem:** High harmonics above Nyquist frequency (22.05 kHz) will alias back into the audible range.

**Example:**
- Base frequency: 5 kHz
- 5th harmonic: 25 kHz
- Aliases to: 44.1k - 25k = 19.1 kHz (audible!)

**Solutions (not implemented in basic version):**
1. **Band-limited synthesis**: BLEP (Band-Limited Step), PolyBLEP
2. **Oversampling**: Generate at 2× or 4× sample rate, then filter and downsample
3. **Wavetable synthesis**: Pre-compute band-limited waveforms

---

## Further Reading

### Books
- *The Audio Programming Book* by Richard Boulanger
- *Designing Sound* by Andy Farnell
- *The Scientist and Engineer's Guide to DSP* by Steven W. Smith

### Online Resources
- [musicdsp.org](http://musicdsp.org) - DSP algorithm archive
- [Katjaas](http://www.katjaas.nl/home/home.html) - Audio DSP tutorials
- [Julius O. Smith](https://ccrma.stanford.edu/~jos/) - Stanford DSP course materials

### Papers
- Stilson & Smith (1996): "Alias-Free Digital Synthesis of Classic Analog Waveforms"
- Chamberlin (1980): "Musical Applications of Microprocessors"

---

## Exercises

### 1. Implement a Triangle Wave
**Hint:** Use two linear ramps:
```
if phase < 0.5:
    output = 4 × phase - 1
else:
    output = 3 - 4 × phase
```

### 2. Add Tremolo (Amplitude Modulation)
**Hint:** Multiply final output by LFO:
```c
sample *= (1.0f + tremolo_depth * lfo_value);
```

### 3. Implement a High-Pass Filter
**Change one coefficient** in the biquad:
```c
b0 = (1 + cos(omega)) / 2;  // Instead of (1 - cos(omega)) / 2
```

### 4. Add Portamento (Pitch Glide)
**Smoothly transition** between frequencies:
```c
current_freq += (target_freq - current_freq) * glide_rate;
```

---

**End of DSP Theory Document**
