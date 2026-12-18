// X-macro parameter table for Poly78.
// F(id, name, min, max, default, skewCentre)   B(id, name, default)   C(id, name, {choices}, default)
#pragma once

#define POLY78_PARAMS(F, B, C) \
    F(strlvl,   "Strings Level",  0, 1, 0.8f, 0.5f) \
    F(polylvl,  "Poly Level",     0, 1, 0.0f, 0.5f) \
    F(polyens,  "Poly>Ens", 0, 1, 0.0f, 0.5f) \
    F(voices,   "Voices",         1, 16, 16, 8.5f) \
    F(bend,     "Bend Range",     0, 12, 2, 6) \
    F(master,   "Master",         0, 1, 0.7f, 0.5f) \
    F(r16,      "Strings 16'",    0, 1, 0.6f, 0.5f) \
    F(r8,       "Strings 8'",     0, 1, 1.0f, 0.5f) \
    F(r4,       "Strings 4'",     0, 1, 0.4f, 0.5f) \
    F(satk,     "Strings Attack", 0.003f, 4, 0.25f, 0.4f) \
    F(srel,     "Strings Release",0.02f, 8, 1.2f, 1.0f) \
    F(sbright,  "Strings Bright", 0, 1, 0.6f, 0.5f) \
    F(scresc,   "Strings Swell",  0, 1, 0.0f, 0.5f) \
    C(ensmode,  "Ensemble Mode", (juce::StringArray { "Off", "Ensemble", "Orbitone Slow", "Orbitone Fast" }), 1) \
    F(ensdepth, "Ensemble Depth", 0, 1, 0.8f, 0.5f) \
    F(ensmix,   "Ensemble Mix",   0, 1, 1.0f, 0.5f) \
    F(phrate,   "Phaser Rate",    0, 1, 0.25f, 0.5f) \
    F(phdepth,  "Phaser Depth",   0, 1, 0.8f, 0.5f) \
    F(phmix,    "Phaser Mix",     0, 1, 0.0f, 0.5f) \
    B(phcolor,  "Phaser Color",   false) \
    F(asemi,    "Osc A Semi",    -24, 24, 0, 0) \
    B(asaw,     "Osc A Saw",      true) \
    B(apulse,   "Osc A Pulse",    false) \
    F(apw,      "Osc A PW",       0.05f, 0.95f, 0.5f, 0.5f) \
    F(bsemi,    "Osc B Semi",    -24, 24, 0, 0) \
    F(bfine,    "Osc B Fine",    -1, 1, 0.08f, 0) \
    B(bsaw,     "Osc B Saw",      true) \
    B(btri,     "Osc B Tri",      false) \
    B(bpulse,   "Osc B Pulse",    false) \
    F(bpw,      "Osc B PW",       0.05f, 0.95f, 0.5f, 0.5f) \
    B(sync,     "Mixer Sync A>B", false) \
    F(mixa,     "Mixer Osc A",    0, 1, 0.8f, 0.5f) \
    F(mixb,     "Mixer Osc B",    0, 1, 0.7f, 0.5f) \
    F(mixn,     "Mixer Noise",    0, 1, 0.0f, 0.5f) \
    F(cutoff,   "Filter Cutoff",  0, 1, 0.55f, 0.5f) \
    F(reso,     "Filter Reso",    0, 1, 0.15f, 0.5f) \
    F(fenv,     "Filter Env Amt",-1, 1, 0.35f, 0) \
    F(fkey,     "Filter Key",     0, 1, 0.5f, 0.5f) \
    F(fvel,     "Filter Velocity",0, 1, 0.2f, 0.5f) \
    F(fa,       "Filter Env A",   0.001f, 10, 0.01f, 0.5f) \
    F(fd,       "Filter Env D",   0.002f, 10, 0.6f, 0.8f) \
    F(fs,       "Filter Env S",   0, 1, 0.4f, 0.5f) \
    F(fr,       "Filter Env R",   0.002f, 10, 0.5f, 0.8f) \
    F(aa,       "Amp Env A",      0.001f, 10, 0.01f, 0.5f) \
    F(ad,       "Amp Env D",      0.002f, 10, 0.4f, 0.8f) \
    F(as,       "Amp Env S",      0, 1, 0.9f, 0.5f) \
    F(ar,       "Amp Env R",      0.002f, 10, 0.5f, 0.8f) \
    F(pmenv,    "Poly-Mod Env>A", 0, 1, 0.0f, 0.3f) \
    F(pmoscb,   "Poly-Mod B>A",   0, 1, 0.0f, 0.3f) \
    F(pmfilt,   "Poly-Mod B>Filter", 0, 1, 0.0f, 0.3f) \
    F(lforate,  "LFO Rate",       0.05f, 25, 5, 3) \
    C(lfoshape, "LFO Shape", (juce::StringArray { "Triangle", "Saw", "Square" }), 0) \
    F(lfopitch, "LFO > Pitch",    0, 1, 0.0f, 0.3f) \
    F(lfopw,    "LFO > PW",       0, 1, 0.0f, 0.5f) \
    F(lfofilt,  "LFO > Filter",   0, 1, 0.0f, 0.5f) \
    F(lfowheel, "LFO Mod Wheel",  0, 1, 0.6f, 0.5f) \
    F(glide,    "Voice Glide",    0, 2, 0.0f, 0.3f) \
    F(slop,     "Voice Vintage",  0, 1, 0.35f, 0.5f)
