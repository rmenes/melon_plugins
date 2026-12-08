# Melon Plugins 1.2.7

## What's new

### New plugin: Melon Cale-se
A DI de-noiser for guitar and bass ("cale-se!" is Portuguese for "shut up!"). It goes **first in the chain, on the clean DI**, before your drive, amp sim, NAM model or reamp. There the gap between your playing and the noise is still wide, so hiss, hum and pickup buzz can be removed before the amp's gain makes them as loud as the notes.

- **Gate with Strength:** **Threshold**, **Strength** and **Release**. Strength sets how far the noise goes down between notes: 100 % is silence, lower values keep a quieter, natural floor (50 % = −45 dB).
- **No stutter:** hysteresis, a short hold and a detector that follows notes down to a 7-string low B (and a 5-string bass), so decaying notes and chords fade out smoothly instead of chattering.
- **Dehum:** removes mains hum and single-coil buzz with very narrow notches on 60 Hz (or 50 Hz) and its first 12 harmonics. In the tests the hum drops by more than 60 dB, while notes between the harmonics change by less than half a dB. Hum alone can no longer hold the gate open.
- **Denoise:** turns down the hiss on top as notes fade, so chords keep their sustain without the fizz. Loud playing keeps all its top end. **Narrow** works above 5 kHz, **Wide** above 2 kHz.
- **Learn:** mute the strings and click. Cale-se listens to 2 seconds of noise and sets the Threshold just above it.
- **Mains:** choose 60 Hz (Brazil and the Americas) or 50 Hz (most of Europe, Asia and Africa). Presets never change it.
- **Zero latency** (no lookahead, no FFT) and very light on CPU (about 1 % of one core in stereo with everything on), so it also runs on the Melon Pedal.
- **Display:** an LED (green = playing, red = quiet, blue = learning), the input level against the threshold, and how much the gate and the hiss band are turning down.
- **Presets:** 10 factory presets (High-Gain Rhythm, Djent Tight, Single Coil Buzz, Clean Hum Fix, Hum Only, Extreme Noise…) and the same preset menu as the rest of the series. Click Learn after loading one: every guitar has a different noise floor.

For a gate to use after your drive or amp, use Melon Simple Gate; for a full mixing gate, Melon Gates of Doom.

### Other changes
- **Melon GraphicEQ:** new **7-band GE-7** layout (100 Hz – 6.4 kHz, ±15 dB, Level slider), now the default for new instances. The 10- and 31-band layouts are unchanged.
- Every plugin now shows **v1.2.7** under its title.

**Your projects:** sessions and presets saved with 1.0.x, 1.1.0 or 1.2.0 – 1.2.6 open in 1.2.7 with the same settings.

## Downloads

Pick the zip for your system under **Assets** below:

| System | File | Formats |
|---|---|---|
| **Windows** (64-bit) | `Melon-Plugins-v1.2.7-Windows.zip` | VST3, Standalone |
| **macOS** (Apple Silicon + Intel) | `Melon-Plugins-v1.2.7-macOS.zip` | VST3, AU, Standalone |
| **Linux** (x86_64) | `Melon-Plugins-v1.2.7-Linux.zip` | LV2, VST3, Standalone |
| **Linux arm64** (Raspberry Pi 4/5, 64-bit OS) | `Melon-Plugins-v1.2.7-Linux-arm64.zip` | LV2 |

Each zip has an `INSTALL.txt` with step-by-step instructions.

**Mac users:** the plugins are not signed with an Apple Developer ID. If macOS blocks them, run this once in Terminal after copying them:

```
xattr -cr ~/Library/Audio/Plug-Ins/VST3/Melon*.vst3 ~/Library/Audio/Plug-Ins/Components/Melon*.component
```

## Plugins

| Plugin | What it is |
|---|---|
| **Melon GraphicEQ** | 7 (GE-7 style), 10 or 31-band graphic equalizer |
| **Melon Chorus** | Stereo guitar chorus |
| **Melon Flanger** | MXR M117R-style flanger |
| **Melon Guitar Synth** | EHX Micro Synthesizer-style guitar synth |
| **Melon Dirt** | 11 classic overdrive voicings |
| **Melon Muffs** | Six Big Muff Pi versions |
| **Melon Gates of Doom** | Gate / expander / ducker with lookahead |
| **Melon Reverberare** | Multi-machine reverb (12 machines, Infinite) |
| **Melon Delay 2290** | Digital delay with tap, sync, modulation and dynamic delay |
| **Melon Rack** | Neural amp model loader (NAM / AIDA-X) with gate, EQ and stereo IR cabinet |
| **Melon Comp** | Keeley Compressor Plus-style compressor with Blend, Tone and Single Coil / Humbucker release |
| **Melon Pro EQ** | 24-band parametric EQ with analyzer, dynamic EQ, Mid/Side and Linear Phase |
| **Melon Shifter** | Dual-voice pitch shifter (±24 semitones) with detune, delay and climbing feedback |
| **Melon Tuner** | Guitar and bass tuner: chromatic or 14 tunings, needle or strobe, adjustable A4, mute |
| **Melon Simple Gate** | Pedal-style noise gate for guitar and bass (Threshold, Hold, Release, Guitar/Bass) |
| **Melon Multi Delay** | TimeLine-style multi-machine delay: 12 machines, sync, tap, Infinite and Trails |
| **Melon NAM** | Light Neural Amp Modeler loader with gate, Bass/Middle/Treble, Normalize and Model Size |
| **Melon Cab** | Cabinet IR loader (mono/stereo) with Low Cut, High Cut and Mix, zero latency |
| **Melon MultiMod** | Mobius-style multi-machine modulation: 12 machines, sync, tap and LFO wave |
| **Melon Trem** | TR-2-style tremolo: Rate, Wave (triangle to square), Depth, sync, tap and stereo pan |
| **Melon Monolithic Synthesis** | SY-200-style mono guitar synth: 12 modes × 6 sounds, 3 Params per mode, Mix, SEQ/ARP sync and MIDI In |
| **Melon Cale-se** 🆕 | Zero-latency DI de-noiser: gate with Strength, Dehum (60 / 50 Hz), dynamic Denoise and Learn |
