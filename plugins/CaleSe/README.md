# Melon Cale-se — VST3 / LV2 DI de-noiser for guitar and bass

*"Cale-se!"* is Portuguese for "shut up!". Cale-se goes **first in the chain, on the clean DI signal**, before your drive, amp sim, NAM model or reamp. That is where the gap between playing and noise is still large: once the amp adds gain, the hiss, hum and pickup buzz get amplified together with the notes, and they are much harder to separate.

It does three jobs, all with **zero latency** (no lookahead, no FFT) and very little CPU:

1. **Gate / expander:** turns the noise down between notes, with **Strength** setting how far (full silence or just a quieter floor).
2. **Dehum:** removes mains hum and single-coil buzz with narrow notches on 60 Hz (or 50 Hz) and its harmonics, leaving the notes alone.
3. **Denoise:** turns down the hiss on top as notes fade, so chords keep their sustain without the fizz.

Built with [JUCE](https://juce.com). The same code produces **VST3** (Windows, Linux and Mac), **LV2** (Linux, Raspberry Pi) and a **Standalone** app.

![Melon Cale-se](docs/screenshot.png)

```
Guitar ─► Melon Cale-se ─► drive / amp sim / NAM ─► cab ─► effects
```

## Quick start

1. Put Cale-se on the DI track, before the amp sim.
2. Set **Mains** to your country's power frequency (60 Hz in Brazil and the Americas, 50 Hz in most of Europe, Asia and Africa).
3. Mute the strings and click **Learn**. Cale-se listens for 2 seconds and sets the **Threshold** just above the noise.
4. Play with the amp sim on and adjust: **Strength** for how quiet the pauses are, **Release** for how fast notes fade, **Dehum** and **Denoise** for hum and hiss.

## Controls

| Control | Range | Default | What it does |
|---|---|---|---|
| **Threshold** | −90 – −10 dB | −55 dB | Level that counts as playing. Below it, the signal is treated as noise. Closes 4 dB lower (hysteresis), so decaying notes don't stutter. |
| **Strength** | 0 – 100 % | 80 % | How far the noise is turned down between notes: 100 % = silence (−90 dB), 50 % = −45 dB, 0 % = gate off. Less than 100 % keeps a natural, quieter floor. |
| **Release** | 10 – 1000 ms | 100 ms | How long the fade to quiet takes once you stop playing. Short = tight, percussive stops; long = natural ring-out. |
| **Dehum** | 0 – 100 % | 0 % | Depth of the hum notches: 50 % = −20 dB at the hum, 100 % = full notch. The notches are about 4 Hz wide, on the Mains frequency and its first 12 harmonics (up to 720 Hz). |
| **Denoise** | 0 – 100 % | 0 % | How far the high band goes down (up to −36 dB) as your playing falls towards the threshold. Loud playing keeps its top end. |
| **Mains** | 60 Hz / 50 Hz | 60 Hz | Your power grid frequency, for Dehum. Presets never change it. |
| **Denoise mode** | Narrow / Wide | Narrow | **Narrow:** works above 5 kHz (fizz and hiss only). **Wide:** above 2 kHz (also upper buzz, a darker fade). |
| **Learn** | button | – | Mute the strings and click: listens to 2 seconds of noise and sets Threshold 6 dB above its loudest peak. |

Fixed and tuned for instruments: 0.3 ms attack (keeps the pick attack), 25 ms hold, a peak-holding detector that follows notes down to a 7-string low B (and a 5-string bass), detector band 50 Hz – 5 kHz. Dehum works before the detector (with its own faster-settling notches), so hum alone can't keep the gate open. Both channels share one detector (stereo-linked). The header has the series' standard **Bypass** and **Output** gain, and the preset row has 10 factory presets.

The display shows an **LED** (green = playing, red = quiet, blue = learning), the **input level** against the **threshold** (orange marker; the shaded band is the hysteresis), and how much the **gate** and the **hiss** band are turning down right now.

## How it works

```
in ─► Dehum ─┬─► Denoise (LR4 split, dynamic high band) ─► × gate gain ─► Output ─► out
             │               ▲                                 ▲
             └─► detector ───┴── level vs Threshold ───────────┴── hysteresis / hold / release
```

- **Gate:** a downward expander with a range. A peak-holding detector with 4 dB of hysteresis decides "playing / not playing"; the gain moves in dB with a 0.3 ms attack and the Release time. Strength sets the range.
- **Dehum:** a cascade of 12 band-pass-subtract notches (`x − depth · bandpass(x)`), exact at each harmonic and about 4 Hz wide, so notes between the harmonics lose less than 0.4 dB. Like any narrow notch, they ring briefly after an abrupt stop. Use only as much Dehum as you need.
- **Denoise:** a zero-latency 4th-order Linkwitz-Riley split (flat magnitude when nothing is cut). The high band is turned down in proportion to how close the playing level is to the threshold, over the last 30 dB above it.

## Factory presets

| Preset | Threshold | Strength | Release | Dehum | Denoise |
|---|---|---|---|---|---|
| High-Gain Rhythm | −55 dB | 90 % | 80 ms | 60 % | 40 % Narrow |
| Djent Tight | −50 dB | 100 % | 30 ms | 50 % | 30 % Narrow |
| Lead Sustain | −66 dB | 65 % | 300 ms | 60 % | 60 % Wide |
| Single Coil Buzz | −60 dB | 80 % | 150 ms | 100 % | 50 % Narrow |
| Humbucker Chug | −54 dB | 95 % | 60 ms | 40 % | 30 % Narrow |
| Clean Hum Fix | −75 dB | 40 % | 400 ms | 80 % | 30 % Wide |
| Hum Only | – | 0 % | – | 100 % | off |
| Hiss Only | −60 dB | 0 % | – | off | 70 % Wide |
| Doom Ring-Out | −64 dB | 75 % | 600 ms | 70 % | 50 % Wide |
| Extreme Noise | −46 dB | 100 % | 100 ms | 100 % | 80 % Wide |

Thresholds in presets are starting points: every guitar and interface has a different noise floor, so click **Learn** after loading one.

## Test

```bash
g++ -std=c++17 -O2 -ISource -I../../shared tests/test_dsp.cpp -o test_dsp && ./test_dsp
```

The test checks, at 44.1, 48 and 96 kHz: silence between notes, notes passing untouched, the pick attack, Strength as a range, no stutter on decaying low notes (7-string and 5-string bass low B), hum removed by more than 30 dB with notes within 1 dB, Dehum letting the gate close on hum, Denoise cutting hiss on quiet notes but not on loud playing, and Learn.
