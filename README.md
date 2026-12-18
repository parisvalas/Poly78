# Poly78

A 16-voice synth plugin (AU / VST3 / Standalone). Each voice has two layers that you can play alone or together.

**Strings layer (Eminent 310 Unique style)**
- Divide-down sawtooth string section with 16′ / 8′ / 4′ registers, slow attack and long release, Bright control, and a Swell that opens the brightness during the attack.
- Ensemble with three modes:
  - **Ensemble**: three modulated BBD-style delay lines at 120° offsets, with 0.6 Hz and 6 Hz LFOs.
  - **Orbitone Slow / Fast**: two-speed rotary chorus that ramps between speeds.
- **Phaser**: 4-stage, Small Stone style, with a Color (feedback) switch. It's the "Oxygène" swirl.

**Poly layer (Prophet-5 style)**
- Osc A: saw and pulse.
- Osc B: saw, triangle and pulse, with fine detune.
- Hard sync of A to B, plus noise.
- 24 dB/oct ladder filter with drive at the feedback node, key tracking and velocity.
- Separate filter and amp ADSRs.
- Poly-Mod: Filter Env → Osc A, Osc B → Osc A, Osc B → Filter.
- LFO (tri/saw/square) to pitch, PW and filter, with mod-wheel depth.
- Glide.
- Vintage control: per-voice detune and cutoff spread plus slow drift.
- Voices: set 5 for a Prophet-5 feel, or 1 for mono lead and bass.

**Poly>Ens** sends the poly layer through the string ensemble. This is how classic poly string pads were made.

MIDI: notes, velocity, pitch bend (range adjustable), mod wheel (CC1), sustain (CC64), all notes off.

Presets: 310 Strings, Oxygene Swirl, 310 Cello Ensemble, 310 Violins Swell, Orbitone Organ Fast/Slow, Equinoxe Layer, P5 Brass, P5 Strings, P5 Sync Lead, P5 Bass, P5 Poly-Mod Bell, P5 Init.

All sound is synthesized, with no samples. The names describe a style; this plugin isn't affiliated with Eminent or Sequential.

## Install

Same steps as Kit84, with Poly78 file names. The GitHub Actions run gives you `Poly78-mac-AU.zip`, `Poly78-mac-VST3.zip` and `Poly78-win-VST3.zip`.

**Mac:**
```
unzip Poly78-mac-AU.zip -d ~/Library/Audio/Plug-Ins/Components/
unzip Poly78-mac-VST3.zip -d ~/Library/Audio/Plug-Ins/VST3/
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/Poly78.component ~/Library/Audio/Plug-Ins/VST3/Poly78.vst3
killall -9 AudioComponentRegistrar
```
**Windows:** unzip `Poly78-win-VST3.zip` into `C:\Program Files\Common Files\VST3\`.

## Build locally

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DPOLY78_COPY_AFTER_BUILD=ON
cmake --build build --config Release
```

## Code layout

- `Source/dsp/SynthEngine.h`: voices, ensemble, phaser. It doesn't depend on JUCE.
- `Source/Params.h`: the parameter table.
- `Source/PluginProcessor.cpp`: MIDI handling, presets, state.
- `Source/PanelEditor.h`: the UI.
