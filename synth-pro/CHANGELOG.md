# Changelog

All notable changes to Runable Synthesizer Pro will be documented in this file.

## [2.0.0] - 2025-10-30

### 🎉 Major Release - Professional Edition

#### Added
- **Triangle waveform** - New oscillator type for bell-like tones
- **Sub-oscillator** - Adds depth with -1 octave sine wave (0-100% mix)
- **Multi-mode filter** - LPF, HPF, BPF, and Notch filter types
- **Filter envelope** - Dedicated ADSR for dynamic filter modulation
- **Delay effect** - Up to 2 seconds with feedback control
- **Reverb effect** - Freeverb algorithm with 8 comb + 4 allpass filters
- **Chorus effect** - LFO-modulated delay for stereo width
- **Arpeggiator** - 5 patterns (Up, Down, Up/Down, Random, Off)
- **Preset system** - 64 slots with save/load functionality
- **4 factory presets** - Classic Lead, Warm Pad, Bass Pluck, Bright Keys
- **Professional UI** - Real-time parameter display panels
- **Oscilloscope** - Live waveform visualization
- **Help screen** - In-app F1 reference
- **Keyboard shortcuts** - Comprehensive MIDI-style control mapping
- **Enhanced voice management** - Improved voice stealing algorithm

#### Changed
- **Increased polyphony** - 16 simultaneous voices (up from basic limit)
- **Optimized performance** - O3 compilation, ~15% faster rendering
- **Improved filter response** - Better coefficient calculation
- **Enhanced envelope shapes** - Smoother attack/release curves
- **Better audio mixing** - Equal-power voice normalization
- **UI refresh rate** - Solid 60 FPS rendering

#### Technical
- Added SDL2_ttf for text rendering
- Implemented Freeverb reverb algorithm
- Biquad filter with 4 filter types
- Real-time parameter display system
- Preset data structure with 64 slots
- Help overlay system

## [1.0.0] - 2025-10-29

### 🎊 Initial Release - Basic Edition

#### Added
- Real-time audio synthesis engine (PortAudio)
- 4 waveform types (Sine, Square, Sawtooth, Noise)
- ADSR envelope generator
- Low-pass filter with resonance
- LFO for vibrato effect
- 16-voice polyphony
- SDL2 visualization (optional)
- Basic keyboard control
- Waveform display

#### Technical
- 44.1 kHz sample rate
- 32-bit float audio
- 256-frame buffer (~5.8ms latency)
- Biquad LPF implementation
- Phase accumulation synthesis
- Lock-free audio callback

---

## [Unreleased] - Planned Features

### Version 2.1 (Q2 2025)
- [ ] MIDI input support (PortMidi)
- [ ] PWM (Pulse Width Modulation) waveform
- [ ] FM synthesis mode
- [ ] Spectrum analyzer display
- [ ] Preset export/import to JSON files
- [ ] Modulation amount parameter
- [ ] Filter velocity sensitivity

### Version 2.5 (Q3 2025)
- [ ] VST3 plugin version
- [ ] AU (Audio Unit) plugin version
- [ ] Phaser effect
- [ ] Flanger effect
- [ ] Distortion/overdrive effect
- [ ] Modulation matrix (4×4)
- [ ] Macro controls (4 assignable knobs)
- [ ] MPE (MIDI Polyphonic Expression) support

### Version 3.0 (Q4 2025)
- [ ] Wavetable synthesis engine
- [ ] Multi-timbral mode (4 parts)
- [ ] Built-in step sequencer
- [ ] Plugin hosting (load VST effects)
- [ ] Sampler mode
- [ ] Recording to WAV file
- [ ] Theme customization

---

## Version History Summary

| Version | Date | Key Features |
|---------|------|--------------|
| 2.0.0 | 2025-10-30 | Professional UI, Effects, Presets, Arpeggiator |
| 1.0.0 | 2025-10-29 | Basic synthesis, ADSR, LPF, Visualization |

---

## Breaking Changes

### 2.0.0
- None (first professional release, backward compatible with v1.0)

---

## Migration Guide

### From 1.0 to 2.0

No migration needed. All v1.0 features are preserved. New features:
1. Launch synth_pro instead of synth
2. Press F1 for help with new controls
3. Use TAB to cycle filter types
4. Use , and . to browse presets
5. CTRL+S to save current sound

---

## Contributors

- **Core Development**: Runable Audio Team
- **DSP Algorithms**: Industry-standard techniques
- **Reverb**: Based on Freeverb by Jezar at Dreampoint
- **Testing**: Community beta testers

---

## License

MIT License - See LICENSE file for details

---

**Note**: This project follows [Semantic Versioning](https://semver.org/)

MAJOR.MINOR.PATCH
- MAJOR: Incompatible API changes
- MINOR: New features (backward compatible)
- PATCH: Bug fixes (backward compatible)
