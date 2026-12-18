#include "PluginProcessor.h"
#include "PanelEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout Poly78Processor::makeLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto addF = [&l] (const char* id, const char* name, float mn, float mx, float def, float centre)
    {
        const String sid (id);
        const bool stepped = sid == "voices" || sid == "asemi" || sid == "bsemi" || sid == "bend";
        NormalisableRange<float> r (mn, mx, stepped ? 1.0f : 0.0f);
        if (! stepped && centre > mn && centre < mx && std::abs (centre - (mn + mx) * 0.5f) > 1e-4f) r.setSkewForCentre (centre);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { sid, 1 }, name, r, def));
    };
    auto addB = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto addC = [&l] (const char* id, const char* name, StringArray ch, int def)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, ch, def)); };

#define P78_F(id, name, mn, mx, def, c) addF (#id, name, (float) (mn), (float) (mx), (float) (def), (float) (c));
#define P78_B(id, name, def)            addB (#id, name, def);
#define P78_C(id, name, ch, def)        addC (#id, name, ch, def);
    POLY78_PARAMS (P78_F, P78_B, P78_C)
#undef P78_F
#undef P78_B
#undef P78_C
    return l;
}

Poly78Processor::Poly78Processor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "POLY78", makeLayout())
{
#define P78_GET(id, ...) p_##id = state.getRawParameterValue (#id);
    POLY78_PARAMS (P78_GET, P78_GET, P78_GET)
#undef P78_GET
}

void Poly78Processor::prepareToPlay (double sampleRate, int) { engine.prepare (sampleRate); }

void Poly78Processor::pullParams()
{
    auto& p = engine.p;
    auto f = [] (std::atomic<float>* a) { return a->load(); };
    auto b = [] (std::atomic<float>* a) { return a->load() > 0.5f; };
    p.stringLevel = f (p_strlvl); p.polyLevel = f (p_polylvl); p.polyToEnsemble = f (p_polyens);
    engine.setPolyphony ((int) f (p_voices));
    p.bendRange = f (p_bend); p.master = f (p_master);
    p.reg16 = f (p_r16); p.reg8 = f (p_r8); p.reg4 = f (p_r4);
    p.strAttack = f (p_satk); p.strRelease = f (p_srel); p.strBright = f (p_sbright); p.strCrescendo = f (p_scresc);
    p.ensMode = (int) f (p_ensmode); p.ensDepth = f (p_ensdepth); p.ensMix = f (p_ensmix);
    p.phRate = f (p_phrate); p.phDepth = f (p_phdepth); p.phMix = f (p_phmix); p.phColor = b (p_phcolor);
    p.oscASemis = f (p_asemi); p.oscASaw = b (p_asaw); p.oscAPulse = b (p_apulse); p.pwA = f (p_apw);
    p.oscBSemis = f (p_bsemi); p.oscBFine = f (p_bfine); p.oscBSaw = b (p_bsaw); p.oscBTri = b (p_btri); p.oscBPulse = b (p_bpulse); p.pwB = f (p_bpw);
    p.sync = b (p_sync); p.mixA = f (p_mixa); p.mixB = f (p_mixb); p.mixNoise = f (p_mixn);
    p.cutoff = f (p_cutoff); p.reso = f (p_reso); p.envAmt = f (p_fenv); p.keyTrack = f (p_fkey); p.velFilter = f (p_fvel);
    p.fA = f (p_fa); p.fD = f (p_fd); p.fS = f (p_fs); p.fR = f (p_fr);
    p.aA = f (p_aa); p.aD = f (p_ad); p.aS = f (p_as); p.aR = f (p_ar);
    p.pmEnvToFreqA = f (p_pmenv); p.pmOscBToFreqA = f (p_pmoscb); p.pmOscBToFilter = f (p_pmfilt);
    p.lfoRate = f (p_lforate); p.lfoShape = (int) f (p_lfoshape);
    p.lfoToPitch = f (p_lfopitch); p.lfoToPW = f (p_lfopw); p.lfoToFilter = f (p_lfofilt); p.wheelToLfo = f (p_lfowheel);
    p.glide = f (p_glide); p.slop = f (p_slop);
}

void Poly78Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buffer.clear();
    pullParams();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    const int n = buffer.getNumSamples();
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        while (pos < end) { const int c = juce::jmin (64, end - pos); engine.render (L + pos, R + pos, c); pos += c; }
    };
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        renderTo (juce::jlimit (0, n, m.samplePosition));
        if (msg.isNoteOn())                 engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff())           engine.noteOff (msg.getNoteNumber());
        else if (msg.isPitchWheel())        engine.setPitchBend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f);
        else if (msg.isSustainPedalOn())    engine.setSustain (true);
        else if (msg.isSustainPedalOff())   engine.setSustain (false);
        else if (msg.isController() && msg.getControllerNumber() == 1) engine.setModWheel ((float) msg.getControllerValue() / 127.0f);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
    }
    renderTo (n);
}

// ---------------- presets ----------------
namespace
{
struct Preset { const char* name; std::vector<std::pair<juce::String, float>> values; };
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "310 Strings", {} },
        { "Oxygene Swirl", { { "r16", 0.7f }, { "r8", 1 }, { "r4", 0.5f }, { "satk", 0.7f }, { "srel", 2.5f }, { "sbright", 0.55f },
                              { "phmix", 1 }, { "phcolor", 1 }, { "phrate", 0.12f }, { "phdepth", 0.9f } } },
        { "310 Cello Ensemble", { { "r16", 1 }, { "r8", 0.6f }, { "r4", 0 }, { "sbright", 0.4f }, { "satk", 0.35f }, { "srel", 1.5f } } },
        { "310 Violins Swell", { { "r16", 0 }, { "r8", 1 }, { "r4", 0.6f }, { "sbright", 0.7f }, { "scresc", 0.8f }, { "satk", 1.2f }, { "srel", 2.0f } } },
        { "Orbitone Organ Fast", { { "r16", 1 }, { "r8", 0.8f }, { "r4", 0.6f }, { "satk", 0.005f }, { "srel", 0.12f }, { "sbright", 0.75f }, { "ensmode", 3 } } },
        { "Orbitone Organ Slow", { { "r16", 1 }, { "r8", 0.8f }, { "r4", 0.6f }, { "satk", 0.005f }, { "srel", 0.12f }, { "sbright", 0.75f }, { "ensmode", 2 } } },
        { "Equinoxe Layer", { { "strlvl", 0.7f }, { "polylvl", 0.55f }, { "polyens", 0.6f }, { "satk", 0.5f }, { "srel", 2.0f },
                               { "cutoff", 0.5f }, { "fenv", 0.2f }, { "aa", 0.4f }, { "ar", 1.8f }, { "phmix", 0.6f }, { "phrate", 0.1f } } },
        { "P5 Brass", { { "strlvl", 0 }, { "polylvl", 0.9f }, { "ensmode", 0 }, { "voices", 5 }, { "bfine", 0.1f },
                         { "cutoff", 0.36f }, { "reso", 0.1f }, { "fenv", 0.55f }, { "fa", 0.06f }, { "fd", 0.5f }, { "fs", 0.45f }, { "fr", 0.3f },
                         { "aa", 0.03f }, { "ad", 0.5f }, { "as", 0.85f }, { "ar", 0.3f } } },
        { "P5 Strings", { { "strlvl", 0 }, { "polylvl", 0.9f }, { "polyens", 0.7f }, { "asaw", 1 }, { "bsaw", 0 }, { "bpulse", 1 }, { "bpw", 0.4f }, { "bfine", 0.12f },
                           { "lfopw", 0.35f }, { "lforate", 0.6f }, { "lfowheel", 0 }, { "cutoff", 0.62f }, { "fenv", 0.12f }, { "fa", 0.5f },
                           { "aa", 0.45f }, { "ad", 1.0f }, { "as", 1.0f }, { "ar", 1.2f } } },
        { "P5 Sync Lead", { { "strlvl", 0 }, { "polylvl", 0.9f }, { "ensmode", 0 }, { "voices", 1 }, { "glide", 0.06f }, { "sync", 1 }, { "asemi", 12 },
                             { "pmenv", 0.35f }, { "fd", 0.8f }, { "fs", 0.2f }, { "cutoff", 0.6f }, { "reso", 0.2f }, { "fenv", 0.3f }, { "lfopitch", 0.15f }, { "lfowheel", 1 } } },
        { "P5 Bass", { { "strlvl", 0 }, { "polylvl", 1 }, { "ensmode", 0 }, { "voices", 1 }, { "bsemi", -12 }, { "bfine", 0.03f }, { "cutoff", 0.25f }, { "reso", 0.3f },
                        { "fenv", 0.6f }, { "fd", 0.3f }, { "fs", 0.0f }, { "fr", 0.15f }, { "ad", 0.5f }, { "as", 0.8f }, { "ar", 0.1f } } },
        { "P5 Poly-Mod Bell", { { "strlvl", 0 }, { "polylvl", 0.9f }, { "polyens", 0.3f }, { "asaw", 0 }, { "apulse", 1 }, { "apw", 0.3f }, { "bsaw", 0 }, { "btri", 1 },
                                 { "bsemi", 19 }, { "bfine", 0 }, { "mixb", 0 }, { "pmoscb", 0.45f }, { "cutoff", 0.7f }, { "fenv", 0.1f },
                                 { "aa", 0.002f }, { "ad", 1.8f }, { "as", 0.0f }, { "ar", 1.5f } } },
        { "P5 Init", { { "strlvl", 0 }, { "polylvl", 0.9f }, { "ensmode", 0 } } },
    };
    return p;
}
}

int Poly78Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String Poly78Processor::getProgramName (int i) { return juce::isPositiveAndBelow (i, getNumPrograms()) ? presets()[(size_t) i].name : ""; }

void Poly78Processor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    currentProgram = i;
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) r->setValueNotifyingHost (r->getDefaultValue());
    for (auto& [id, v] : presets()[(size_t) i].values)
        if (auto* r = state.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v));
}

void Poly78Processor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, dest);
}
void Poly78Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType())) state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* Poly78Processor::createEditor()
{
    std::vector<ui::Group> g {
        { "Layers",     { "strlvl", "polylvl", "polyens", "voices", "bend", "master" } },
        { "Strings",    { "r16", "r8", "r4", "satk", "srel", "sbright", "scresc" } },
        { "Ensemble",   { "ensmode", "ensdepth", "ensmix" } },
        { "Phaser",     { "phrate", "phdepth", "phmix", "phcolor" } },
        { "Osc A",      { "asemi", "asaw", "apulse", "apw" } },
        { "Osc B",      { "bsemi", "bfine", "bsaw", "btri", "bpulse", "bpw" } },
        { "Mixer",      { "mixa", "mixb", "mixn", "sync" } },
        { "Filter",     { "cutoff", "reso", "fenv", "fkey", "fvel" } },
        { "Filter Env", { "fa", "fd", "fs", "fr" } },
        { "Amp Env",    { "aa", "ad", "as", "ar" } },
        { "Poly-Mod",   { "pmenv", "pmoscb", "pmfilt" } },
        { "LFO",        { "lforate", "lfoshape", "lfopitch", "lfopw", "lfofilt", "lfowheel" } },
        { "Voice",      { "glide", "slop" } },
    };
    return new ui::PanelEditor (*this, state, "POLY78", "310-style string ensemble + 5-style poly synth",
                                juce::Colour (0xff4fc3f7), std::move (g), 1120);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Poly78Processor(); }
