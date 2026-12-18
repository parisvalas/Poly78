// Poly78 engine: two layers per voice
//   STRINGS layer: Eminent 310-style divide-down string section (16'/8'/4'),
//                  slow attack/sustain envelope, bus filter, triple-BBD ensemble / Orbitone, phaser
//   POLY layer:    Prophet-5-style voice: 2 VCOs (saw/pulse, saw/tri/pulse), sync, noise,
//                  24 dB/oct ladder filter, 2 ADSRs, Poly-Mod, LFO, glide, vintage slop
// All circuits are modelled from public descriptions; no samples are used.
#pragma once
#include "DspUtil.h"
#include <array>

namespace poly78
{
using namespace dsp;

struct Params
{
    // layer mix
    float stringLevel = 0.8f, polyLevel = 0.0f, polyToEnsemble = 0.0f;
    // strings
    float reg16 = 0.6f, reg8 = 1.0f, reg4 = 0.4f;
    float strAttack = 0.25f, strRelease = 1.2f;
    float strBright = 0.6f;            // 0..1
    float strCrescendo = 0.0f;         // 0..1 extra brightness sweep on attack
    int   ensMode = 1;                 // 0 off, 1 ensemble, 2 orbitone slow, 3 orbitone fast
    float ensDepth = 0.8f, ensMix = 1.0f;
    // phaser (applied to the whole output)
    float phRate = 0.25f, phDepth = 0.8f, phMix = 0.0f; bool phColor = false;
    // poly: oscillators
    float oscASemis = 0, oscBSemis = 0, oscBFine = 0.08f;
    bool  oscASaw = true, oscAPulse = false, oscBSaw = true, oscBTri = false, oscBPulse = false, sync = false;
    float pwA = 0.5f, pwB = 0.5f;
    float mixA = 0.8f, mixB = 0.7f, mixNoise = 0.0f;
    // poly: filter
    float cutoff = 0.55f /*0..1*/, reso = 0.15f, envAmt = 0.35f /*-1..1*/, keyTrack = 0.5f, velFilter = 0.2f;
    float fA = 0.01f, fD = 0.6f, fS = 0.4f, fR = 0.5f;
    float aA = 0.01f, aD = 0.4f, aS = 0.9f, aR = 0.5f;
    // poly-mod
    float pmEnvToFreqA = 0.0f, pmOscBToFreqA = 0.0f, pmOscBToFilter = 0.0f;
    // lfo
    float lfoRate = 5.0f; int lfoShape = 0; /*0 tri,1 saw,2 square*/
    float lfoToPitch = 0.0f, lfoToPW = 0.0f, lfoToFilter = 0.0f, wheelToLfo = 0.6f;
    float glide = 0.0f, slop = 0.35f;
    // global
    float bendRange = 2.0f, master = 0.7f;
};

inline float cutoffHz (float c) { return 20.0f * std::pow (1000.0f, clampf (c, 0.0f, 1.0f)); } // 20 Hz .. 20 kHz

// 4-pole ladder (linear ZDF solve, tanh on the feedback junction)
struct Ladder
{
    float s[4] {};
    void reset() { s[0] = s[1] = s[2] = s[3] = 0; }
    float tick (float x, float fc, float res, float sr)
    {
        fc = clampf (fc, 10.0f, sr * 0.45f);
        const float g = std::tan (kPi * fc / sr);
        const float G = g / (1.0f + g);
        const float k = res * 4.2f;
        const float inv = 1.0f / (1.0f + g);
        const float S = G * G * G * s[0] * inv + G * G * s[1] * inv + G * s[2] * inv + s[3] * inv;
        const float G4 = G * G * G * G;
        const float y4e = (G4 * x + S) / (1.0f + k * G4);
        float u = std::tanh ((x * (1.0f + 0.5f * res)) - k * y4e);
        for (int i = 0; i < 4; ++i)
        {
            const float v = (u - s[i]) * G;
            const float y = v + s[i];
            s[i] = y + v;
            u = y;
        }
        return u;
    }
};

class Voice
{
public:
    int note = -1;
    bool gate = false;
    uint64_t age = 0;
    float vel = 1;

    void prepare (float sampleRate, uint32_t seed)
    {
        sr = sampleRate; rng.seed (seed);
        slopPitch = rng.next() * 0.5f;  slopCut = rng.next() * 0.5f;
        drift = 0; driftTarget = 0;
        ladder.reset();
        for (auto& p : phS) p = rng.next() * 0.5f + 0.5f;
    }
    bool isActive() const { return strEnv.active() || ampEnv.active(); }

    void noteOn (int n, float v, const Params& p, bool legato, float lastFreqForGlide)
    {
        note = n; vel = v; gate = true;
        targetFreq = midiToHz ((float) n);
        if (p.glide > 0.001f && lastFreqForGlide > 0) curFreq = lastFreqForGlide;
        else curFreq = targetFreq;
        if (! legato) { strEnv.gateOn(); filtEnv.gateOn(); ampEnv.gateOn(); crescendo = 1.0f; }
    }
    void noteOff() { gate = false; strEnv.gateOff(); filtEnv.gateOff(); ampEnv.gateOff(); }
    void kill() { strEnv.kill(); filtEnv.kill(); ampEnv.kill(); note = -1; ladder.reset(); }
    float freq() const { return curFreq; }

    // per-block parameter update
    void update (const Params& p)
    {
        strEnv.set (p.strAttack, 0.05f, 1.0f, p.strRelease, sr);
        filtEnv.set (p.fA, p.fD, p.fS, p.fR, sr);
        ampEnv.set (p.aA, p.aD, p.aS, p.aR, sr);
        glideC = p.glide > 0.001f ? decayCoef (p.glide * 0.5f, sr) : 0.0f;
        crescC = decayCoef (0.15f + p.strAttack, sr);
    }

    // renders one sample of each layer
    void tick (const Params& p, float pitchMod /*semis*/, float lfo, float lfoAmt, float& outStr, float& outPoly)
    {
        // glide
        curFreq = glideC > 0 ? targetFreq + (curFreq - targetFreq) * glideC : targetFreq;
        // slow analog drift
        if (++driftCount >= 2048) { driftCount = 0; driftTarget = rng.next(); }
        drift += (driftTarget - drift) * 0.0005f;
        const float slopSemis = p.slop * (0.06f * slopPitch + 0.08f * drift);

        const float baseF = curFreq * semisToRatio (pitchMod + slopSemis);

        // ---------- STRINGS (divide-down: 16', 8', 4' sawtooth registers) ----------
        float strOut = 0;
        if (p.stringLevel > 0.0001f && strEnv.active())
        {
            const float e = strEnv.tick();
            crescendo *= crescC;
            const float regs[3] = { p.reg16, p.reg8, p.reg4 };
            const float mult[3] = { 0.5f, 1.0f, 2.0f };
            float s = 0;
            for (int r = 0; r < 3; ++r)
            {
                if (regs[r] <= 0.0001f) continue;
                const float f = baseF * mult[r];
                const float dt = f / sr;
                if (dt >= 0.5f) continue;
                phS[r] += dt; if (phS[r] >= 1.0f) phS[r] -= 1.0f;
                s += regs[r] * ((2.0f * phS[r] - 1.0f) - polyBlep (phS[r], dt));
            }
            strOut = s * e * 0.16f;
        }
        else if (strEnv.active()) strEnv.tick();

        // ---------- POLY (Prophet-style) ----------
        float polyOut = 0;
        if (p.polyLevel > 0.0001f && ampEnv.active())
        {
            const float fe = filtEnv.tick();
            const float ae = ampEnv.tick();
            const float lfoP = lfo * lfoAmt;

            // Osc B first (it is the Poly-Mod source)
            const float fB = baseF * semisToRatio (p.oscBSemis + p.oscBFine + lfoP * p.lfoToPitch * 2.0f);
            const float dtB = clampf (fB / sr, 0.0f, 0.45f);
            bool wrappedB = false;
            phB += dtB; if (phB >= 1.0f) { phB -= 1.0f; wrappedB = true; }
            const float pwB = clampf (p.pwB + lfoP * p.lfoToPW * 0.4f, 0.05f, 0.95f);
            float oB = 0;
            if (p.oscBSaw)   oB += (2.0f * phB - 1.0f) - polyBlep (phB, dtB);
            if (p.oscBTri)   oB += 1.0f - 4.0f * std::fabs (phB - 0.5f) ;
            if (p.oscBPulse) oB += pulse (phB, dtB, pwB);

            const float pmSemis = p.pmEnvToFreqA * fe * 48.0f + p.pmOscBToFreqA * oB * 24.0f;
            const float fA = baseF * semisToRatio (p.oscASemis + pmSemis + lfoP * p.lfoToPitch * 2.0f);
            const float dtA = clampf (fA / sr, 0.0f, 0.45f);
            phA += dtA; if (phA >= 1.0f) phA -= 1.0f;
            if (p.sync && wrappedB) phA = phB * (dtA / std::max (dtB, 1e-6f)); // hard sync A to B
            const float pwA = clampf (p.pwA + lfoP * p.lfoToPW * 0.4f, 0.05f, 0.95f);
            float oA = 0;
            if (p.oscASaw)   oA += (2.0f * phA - 1.0f) - (p.sync ? 0.0f : polyBlep (phA, dtA));
            if (p.oscAPulse) oA += pulse (phA, dtA, pwA);

            const float mix = p.mixA * oA + p.mixB * oB + p.mixNoise * rng.next();

            // filter: cutoff in octaves
            const float keyOct = p.keyTrack * ((float) note - 60.0f) / 12.0f;
            const float envOct = p.envAmt * fe * 9.0f * (1.0f - p.velFilter + p.velFilter * vel);
            const float pmOct  = p.pmOscBToFilter * oB * 3.0f;
            const float lfoOct = lfoP * p.lfoToFilter * 3.0f;
            const float fc = cutoffHz (p.cutoff + p.slop * 0.01f * slopCut)
                           * std::exp2 (keyOct + envOct + pmOct + lfoOct);
            const float y = ladder.tick (mix * 0.45f, fc, p.reso, sr);
            polyOut = y * ae * (0.5f + 0.5f * vel) * 0.7f;
        }
        else if (ampEnv.active()) { ampEnv.tick(); filtEnv.tick(); }

        outStr = strOut * (0.6f + 0.4f * vel);
        outPoly = polyOut;
        crescOut = crescendo;
    }
    float crescOut = 0;

private:
    float sr = 48000;
    Noise rng;
    ADSR strEnv, filtEnv, ampEnv;
    Ladder ladder;
    float phS[3] {}, phA = 0, phB = 0;
    float targetFreq = 440, curFreq = 440, glideC = 0;
    float slopPitch = 0, slopCut = 0, drift = 0, driftTarget = 0;
    int driftCount = 0;
    float crescendo = 0, crescC = 0;

    static float pulse (float ph, float dt, float pw)
    {
        float y = ph < pw ? 1.0f : -1.0f;
        y += polyBlep (ph, dt);
        float t2 = ph - pw; if (t2 < 0) t2 += 1.0f;
        y -= polyBlep (t2, dt);
        return y;
    }
};

// Eminent/Solina-style triple BBD ensemble + 2-speed "Orbitone"
class Ensemble
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        line.clear();
        for (int i = 0; i < 3; ++i) { bbdLP[i].set (8500.0f, 0.6f, sr); bbdLP[i].reset(); }
        phSlow = 0; phFast = 0; orbRate = 0.8f;
    }
    void process (float in, int mode, float depth, float mix, float& L, float& R)
    {
        line.push (in);
        if (mode == 0) { L = R = in; return; }
        float taps[3];
        if (mode == 1)
        {
            // Solina-style: 0.6 Hz + 6 Hz sines, three taps 120 degrees apart
            phSlow += 0.63f / sr; phSlow -= std::floor (phSlow);
            phFast += 6.1f / sr;  phFast -= std::floor (phFast);
            for (int i = 0; i < 3; ++i)
            {
                const float off = (float) i / 3.0f;
                const float m = 0.8f * std::sin (kTwoPi * (phSlow + off)) + 0.2f * std::sin (kTwoPi * (phFast + off));
                const float dMs = 5.5f + depth * 4.0f * m * 0.5f + 0.15f * depth * std::sin (kTwoPi * (phFast + off));
                taps[i] = bbd (i, line.read (dMs * 0.001f * sr));
            }
            L = taps[0] + 0.5f * taps[1];
            R = taps[2] + 0.5f * taps[1];
            L *= 0.7f; R *= 0.7f;
        }
        else
        {
            // Orbitone: rotating-speaker-like pitch/amplitude modulation, slow or fast with ramping
            const float target = mode == 2 ? 0.75f : 6.4f;
            orbRate += (target - orbRate) * (mode == 3 ? 0.00003f : 0.00002f) * (48000.0f / sr);
            phSlow += orbRate / sr; phSlow -= std::floor (phSlow);
            const float sL = std::sin (kTwoPi * phSlow), sR = std::sin (kTwoPi * (phSlow + 0.25f));
            const float dL = 4.0f + depth * 2.2f * sL, dR = 4.0f + depth * 2.2f * sR;
            taps[0] = bbd (0, line.read (dL * 0.001f * sr));
            taps[1] = bbd (1, line.read (dR * 0.001f * sr));
            L = taps[0] * (1.0f + 0.25f * depth * sL);
            R = taps[1] * (1.0f + 0.25f * depth * sR);
        }
        L = in * (1.0f - mix) + L * mix;
        R = in * (1.0f - mix) + R * mix;
    }
private:
    float sr = 48000;
    DelayLine line;
    SVF bbdLP[3];
    float phSlow = 0, phFast = 0, orbRate = 0.8f;
    float bbd (int i, float x) { bbdLP[i].tick (x); return bbdLP[i].lp; }
};

// Small-Stone-style 4-stage phaser with "Color" feedback
class Phaser
{
public:
    void prepare (float sampleRate) { sr = sampleRate; for (auto& c : ch) c = Chan(); ph = 0; }
    void process (float& L, float& R, float rateHz, float depth, float mix, bool color)
    {
        ph += rateHz / sr; ph -= std::floor (ph);
        const float lfo = 0.5f + 0.5f * std::sin (kTwoPi * ph); // 0..1
        const float fc = 180.0f * std::pow (16.0f, clampf (lfo * depth + (1.0f - depth) * 0.3f, 0.0f, 1.0f));
        const float g = std::tan (kPi * clampf (fc, 20.0f, sr * 0.45f) / sr);
        const float a = (g - 1.0f) / (g + 1.0f);
        const float fb = color ? 0.62f : 0.0f;
        L = ch[0].run (L, a, fb, mix);
        R = ch[1].run (R, a, fb, mix);
    }
private:
    struct Chan
    {
        float z[4] {}, last = 0;
        float run (float x, float a, float fb, float mix)
        {
            float y = x + fb * last;
            for (int i = 0; i < 4; ++i) { const float o = a * y + z[i]; z[i] = y - a * o; y = o; }
            last = y;
            return x * (1.0f - 0.5f * mix) + y * 0.5f * mix;
        }
    } ch[2];
    float sr = 48000, ph = 0;
};

class SynthEngine
{
public:
    static constexpr int kVoices = 16;
    Params p;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (int i = 0; i < kVoices; ++i) { voices[i].prepare (sr, 0xA511u + 977u * (uint32_t) i); voices[i].kill(); }
        ens.prepare (sr); phaser.prepare (sr);
        strLP.reset(); strHP.reset();
        dcL = dcR = DCBlock();
        lastFreq = 0; counter = 0;
    }

    void setPolyphony (int n) { maxVoices = std::max (1, std::min (kVoices, n)); }

    void noteOn (int note, float vel)
    {
        Voice* v = nullptr;
        // re-use a voice already playing this note
        for (int i = 0; i < maxVoices; ++i) if (voices[i].note == note && voices[i].isActive()) { v = &voices[i]; break; }
        if (! v) for (int i = 0; i < maxVoices; ++i) if (! voices[i].isActive()) { v = &voices[i]; break; }
        if (! v) // steal: oldest released, else oldest
        {
            uint64_t best = UINT64_MAX;
            for (int i = 0; i < maxVoices; ++i) if (! voices[i].gate && voices[i].age < best) { best = voices[i].age; v = &voices[i]; }
            if (! v) for (int i = 0; i < maxVoices; ++i) if (voices[i].age < best) { best = voices[i].age; v = &voices[i]; }
        }
        v->age = ++counter;
        v->update (p);
        v->noteOn (note, vel, p, false, lastFreq);
        lastFreq = v->freq();
    }
    void noteOff (int note)
    {
        for (int i = 0; i < kVoices; ++i)
            if (voices[i].note == note && voices[i].gate) { if (sustain) sustained[i] = true; else voices[i].noteOff(); }
    }
    void allNotesOff() { for (auto& v : voices) v.kill(); }
    void setSustain (bool on)
    {
        sustain = on;
        if (! on) for (int i = 0; i < kVoices; ++i) if (sustained[i]) { sustained[i] = false; voices[i].noteOff(); }
    }
    void setPitchBend (float m11) { bend = m11; }        // -1..1
    void setModWheel (float m01) { wheel = m01; }

    void render (float* L, float* R, int n)
    {
        for (int i = 0; i < kVoices; ++i) voices[i].update (p);
        const float brightHz = 400.0f * std::pow (40.0f, p.strBright);
        strHP.set (60.0f, 0.7f, sr);
        const float lfoAmt = std::min (1.0f, 1.0f - p.wheelToLfo + p.wheelToLfo * wheel);
        const float pitchMod = bend * p.bendRange;
        const float phRateHz = 0.05f * std::pow (200.0f, p.phRate);

        for (int s = 0; s < n; ++s)
        {
            // LFO
            lfoPh += p.lfoRate / sr; lfoPh -= std::floor (lfoPh);
            float lfo = p.lfoShape == 0 ? (1.0f - 4.0f * std::fabs (lfoPh - 0.5f))
                      : p.lfoShape == 1 ? (2.0f * lfoPh - 1.0f)
                                        : (lfoPh < 0.5f ? 1.0f : -1.0f);

            float strBus = 0, polyBus = 0, cres = 0;
            for (int i = 0; i < kVoices; ++i)
            {
                if (! voices[i].isActive()) continue;
                float a, b;
                voices[i].tick (p, pitchMod, lfo, lfoAmt, a, b);
                strBus += a; polyBus += b;
                cres = std::max (cres, voices[i].crescOut);
            }
            // string bus tone (+ optional crescendo brightness swell)
            strLP.set (brightHz * (1.0f + p.strCrescendo * 3.0f * (1.0f - cres)) / (1.0f + p.strCrescendo), 0.6f, sr);
            strLP.tick (strBus); strHP.tick (strLP.lp);
            float sb = strHP.hp * p.stringLevel;
            float pb = polyBus * p.polyLevel;

            float eL, eR;
            ens.process (sb + pb * p.polyToEnsemble, p.ensMode, p.ensDepth, p.ensMix, eL, eR);
            float l = eL + pb * (1.0f - p.polyToEnsemble);
            float r = eR + pb * (1.0f - p.polyToEnsemble);

            if (p.phMix > 0.001f) phaser.process (l, r, phRateHz, p.phDepth, p.phMix, p.phColor);

            l = dcL.tick (l) * p.master; r = dcR.tick (r) * p.master;
            L[s] += lim (l); R[s] += lim (r);
        }
        // free voices whose note died
        for (auto& v : voices) if (! v.isActive() && v.note >= 0 && ! v.gate) v.note = -1;
    }

private:
    float sr = 48000;
    Voice voices[kVoices];
    int maxVoices = kVoices;
    bool sustained[kVoices] {};
    bool sustain = false;
    Ensemble ens;
    Phaser phaser;
    SVF strLP, strHP;
    DCBlock dcL, dcR;
    float bend = 0, wheel = 0, lfoPh = 0, lastFreq = 0;
    uint64_t counter = 0;
    static float lim (float x)
    {
        const float a = std::fabs (x);
        if (a < 0.9f) return x;
        const float y = 0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f);
        return x < 0 ? -y : y;
    }
};
} // namespace poly78
