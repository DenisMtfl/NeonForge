#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include "ExtraParams.h"
#include <map>

namespace
{
    constexpr int numVoices = 24;
    constexpr float plateDryDb = 6.0f;       // so viel lauter gibt der Plattenhall das Direktsignal aus

    const juce::StringArray waveNames = [] { juce::StringArray a { "Saw", "Square", "Triangle", "Sine" }; a.addArray (WaveTables::names()); a.add ("Piano"); return a; }();
    const juce::StringArray filterNames { "LP 24", "LP 12", "HP 24", "HP 12", "BP 24", "BP 12" };
    const juce::StringArray arpModes    { "Up", "Down", "Up/Down", "Random", "As Played", "Down/Up", "Converge", "Diverge", "Chord" };
    const juce::StringArray arpRates    { "1/4", "1/8", "1/16", "1/32", "1/2", "1/8 T", "1/16 T", "1/8 D", "1/16 D" };
    const juce::StringArray gateRates   { "1/8", "1/16", "1/32" };
    const juce::StringArray delayTimes  { "1/4", "1/8", "1/8 D", "1/16", "1/4 D", "1/2" };
    const juce::StringArray reverbModes { "Plate", "Concert Hall" };

    constexpr double arpBeats[]   { 1.0, 0.5, 0.25, 0.125, 2.0, 1.0 / 3.0, 1.0 / 6.0, 0.75, 0.375 };
    constexpr double gateBeats[]  { 0.5, 0.25, 0.125 };
    constexpr double delayBeats[] { 1.0, 0.5, 0.75, 0.25, 1.5, 2.0 };

    juce::NormalisableRange<float> timeRange (float lo, float hi)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (lo + (hi - lo) * 0.08f);
        return r;
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NeonForgeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto addF = [&] (const String& id, const String& name, NormalisableRange<float> r, float def)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def)); };
    auto addI = [&] (const String& id, const String& name, int lo, int hi, int def)
    { l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };
    auto addC = [&] (const String& id, const String& name, const StringArray& c, int def)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def)); };
    auto addB = [&] (const String& id, const String& name, bool def)
    { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    for (int o = 1; o <= 2; ++o)
    {
        const String pre = "osc" + String (o), nm = o == 1 ? "Osc A " : "Osc B ";
        addC (pre + "Wave",   nm + "Wave", waveNames, 0);
        addI (pre + "Oct",    nm + "Octave", -3, 3, 0);
        addI (pre + "Semi",   nm + "Semi", -12, 24, 0);
        addI (pre + "Voices", nm + "Voices", 1, 9, o == 1 ? 7 : 1);
        addF (pre + "Detune", nm + "Detune", { 0.0f, 1.0f }, 0.3f);
        addF (pre + "Spread", nm + "Spread", { 0.0f, 1.0f }, 0.8f);
        addF (pre + "Level",  nm + "Level",  { 0.0f, 1.0f }, o == 1 ? 0.8f : 0.0f);
    }

    addF ("subLevel",   "Sub Level",   { 0.0f, 1.0f }, 0.0f);
    addF ("noiseLevel", "Noise Level", { 0.0f, 1.0f }, 0.0f);

    addC ("fltMode",   "Filter Mode", filterNames, 0);
    addF ("fltCutoff", "Cutoff",      NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.25f), 12000.0f);
    addF ("fltReso",   "Resonance",   { 0.0f, 1.0f }, 0.1f);
    addF ("fltDrive",  "Filter Drive",{ 0.0f, 1.0f }, 0.0f);
    addF ("fltEnv",    "Filter Env",  { -1.0f, 1.0f }, 0.0f);
    addF ("keyTrack",  "Key Track",   { 0.0f, 1.0f }, 0.3f);

    addF ("fltA", "Filter Attack",  timeRange (0.001f, 10.0f), 0.005f);
    addF ("fltD", "Filter Decay",   timeRange (0.001f, 10.0f), 0.4f);
    addF ("fltS", "Filter Sustain", { 0.0f, 1.0f }, 0.0f);
    addF ("fltR", "Filter Release", timeRange (0.001f, 10.0f), 0.3f);
    addF ("ampA", "Amp Attack",     timeRange (0.001f, 10.0f), 0.005f);
    addF ("ampD", "Amp Decay",      timeRange (0.001f, 10.0f), 0.3f);
    addF ("ampS", "Amp Sustain",    { 0.0f, 1.0f }, 0.8f);
    addF ("ampR", "Amp Release",    timeRange (0.001f, 10.0f), 0.3f);

    addF ("lfoRate",  "LFO Rate",    NormalisableRange<float> (0.05f, 20.0f, 0.0f, 0.4f), 1.0f);
    addF ("lfoCut",   "LFO > Cutoff",{ 0.0f, 1.0f }, 0.0f);
    addF ("lfoPitch", "LFO > Pitch", { 0.0f, 1.0f }, 0.0f);
    addF ("glide",    "Glide",       { 0.0f, 1.0f }, 0.0f);

    addB ("arpOn",   "Arp On", false);
    addC ("arpMode", "Arp Mode", arpModes, 0);
    addC ("arpRate", "Arp Rate", arpRates, 2);
    addI ("arpOct",  "Arp Octaves", 1, 4, 1);
    addF ("arpGate", "Arp Gate", { 0.05f, 1.0f }, 0.6f);

    addB ("gateOn",     "Gate On", false);
    addC ("gateRate",   "Gate Rate", gateRates, 1);
    addF ("gateDepth",  "Gate Depth",  { 0.0f, 1.0f }, 1.0f);
    addF ("gateLen",    "Gate Length", { 0.1f, 1.0f }, 0.7f);
    addF ("gateSmooth", "Gate Smooth", { 0.0f, 1.0f }, 0.2f);
    for (int i = 0; i < 16; ++i)
        addB ("gateStep" + String (i), "Gate Step " + String (i + 1), true);

    addF ("distDrive", "Dist Drive", { 0.0f, 1.0f }, 0.0f);
    addF ("distMix",   "Dist Mix",   { 0.0f, 1.0f }, 0.0f);
    addF ("chorusMix", "Chorus Mix", { 0.0f, 1.0f }, 0.0f);
    addC ("dlyTime",   "Delay Time", delayTimes, 2);
    addF ("dlyFb",     "Delay Feedback", { 0.0f, 0.95f }, 0.35f);
    addF ("dlyMix",    "Delay Mix",  { 0.0f, 1.0f }, 0.0f);
    addF ("revSize",   "Reverb Size",{ 0.0f, 1.0f }, 0.6f);
    addF ("revMix",    "Reverb Mix", { 0.0f, 1.0f }, 0.15f);

    addF ("master", "Master", NormalisableRange<float> (-36.0f, 6.0f, 0.1f), -6.0f);

    addC ("revMode", "Reverb Type", reverbModes, 0);

    // --- Arpeggiator extras + chord memory (appended)
    addB ("arpLatch", "Arp Latch", false);
    addF ("arpSwing", "Arp Swing", { 0.0f, 0.5f }, 0.0f);
    addC ("arpVel",   "Arp Velocity", juce::StringArray { "Vel: Played", "Vel: Fixed", "Vel: Accent" }, 0);
    addI ("arpLen",   "Arp Steps", 1, 16, 16);
    for (int i = 0; i < 16; ++i)
        addB ("arpStep" + String (i), "Arp Step " + String (i + 1), true);
    addC ("chordMode", "Chord", juce::StringArray { "Chord Off", "Major", "Minor", "Major 7", "Minor 7", "Dom 7",
                                                    "Sus2", "Sus4", "Power (1-5-8)", "Octave", "Add 9", "Minor Add 9",
                                                    "Diminished", "Augmented", "Major 6", "Minor 9" }, 0);

    extra::addParameters (l);      // extra controls (appended)
    groove::addParameters (l);     // beat, melody sequencer, pump
    groove::addPatternParameters (l);
    live::addParameters (l);
    sound::addParameters (l);
    drum::addPadParameters (l);

    return l;
}

//==============================================================================
NeonForgeProcessor::NeonForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SynthVoice (params));

    synth.addSound (new SynthSound());
    for (int i = 0; i < mod::slots; ++i)
    {
        const auto id = "m" + juce::String (i + 1);
        matrixParams[i] = { apvts.getRawParameterValue (id + "Src"), apvts.getRawParameterValue (id + "Dst"), apvts.getRawParameterValue (id + "Amt") };
    }

    buildParamTable();
    addListener (this);
    midiCollector.reset (44100.0);
    dataFolder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                    #if JUCE_MAC
                     .getChildFile ("Application Support")
                    #endif
                     .getChildFile ("NeonForge");
    loadPreviewSetting();
    legatoHeld.ensureStorageAllocated (128); seqKeys.ensureStorageAllocated (256);
    for (auto* a : { &playedOrder, &arpSounding }) a->ensureStorageAllocated (256);
    for (auto* a : { &heldNotes, &keysDown }) a->ensureStorageAllocated (128);
    midiScratch.ensureSize (8192);

    if (isStandalone())
    {
        timerCallback();          // connect what is plugged in right now
        startTimer (1500);        // ...and watch for devices plugged in later
    }
}

void NeonForgeProcessor::buildParamTable()
{
    for (auto* par : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par)) paramIds.add (rp->paramID);
    jassert (paramIds.size() * 2 < (int) paramTable.size());
    for (const auto& id : paramIds)                          // paramIds bleibt danach unveraendert, die Zeiger bleiben gueltig
    {
        size_t i = hashOf (id.toRawUTF8());
        while (paramTable[i % paramTable.size()].id != nullptr) ++i;
        paramTable[i % paramTable.size()] = { id.toRawUTF8(), apvts.getRawParameterValue (id) };
    }
    for (int o = 0; o < 2; ++o)
    {
        auto v = [&] (const char* name) { return apvts.getRawParameterValue ("osc" + juce::String (o + 1) + name); };
        oscParams[(size_t) o] = { v ("Wave"), v ("Oct"), v ("Semi"), v ("Voices"), v ("Detune"), v ("Spread"), v ("Level") };
    }
    for (int i = 0; i < 16; ++i)
    {
        gateSteps[(size_t) i]  = apvts.getRawParameterValue ("gateStep" + juce::String (i));
        arpStepsOn[(size_t) i] = apvts.getRawParameterValue ("arpStep" + juce::String (i));
    }
    for (int t = 0; t < groove::numTracks; ++t)
    {
        grooveParams.level[(size_t) t] = apvts.getRawParameterValue (groove::trackId ("beatLv", t));
        grooveParams.mute[(size_t) t]  = apvts.getRawParameterValue (groove::trackId ("beatMute", t));
    }
    for (int i = 0; i < drum::numPads; ++i)
        for (int v = 0; v < drum::numPadValues; ++v) padValues[(size_t) i][(size_t) v] = apvts.getRawParameterValue (drum::padId (v, i));
    for (int k = 0; k < groove::numPatterns; ++k)
    {
        auto& g = grooveParams.pattern[(size_t) k];
        for (int t = 0; t < groove::numTracks; ++t)
        {
            g.hit[(size_t) t] = apvts.getRawParameterValue (groove::trackId ("beatHit", t, k));
            g.acc[(size_t) t] = apvts.getRawParameterValue (groove::trackId ("beatAcc", t, k));
        }
        for (int i = 0; i < groove::numSteps; ++i) g.note[(size_t) i] = apvts.getRawParameterValue (groove::trackId ("seqNote", i, k));
        g.seqHit = apvts.getRawParameterValue (groove::patternId ("seqHit", k)); g.seqAcc = apvts.getRawParameterValue (groove::patternId ("seqAcc", k));
        g.seqSlide = apvts.getRawParameterValue (groove::patternId ("seqSlide", k));
    }
}

NeonForgeProcessor::~NeonForgeProcessor()
{
    removeListener (this);
    stopTimer();
    for (auto& in : midiInputs)
        in->stop();
}

//==============================================================================
void NeonForgeProcessor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& msg)
{
    midiCollector.addMessageToQueue (msg);
}

void NeonForgeProcessor::timerCallback()
{
    const auto available = juce::MidiInput::getAvailableDevices();

    // drop devices that were unplugged
    midiInputs.erase (std::remove_if (midiInputs.begin(), midiInputs.end(), [&] (const auto& in)
    {
        const bool stillThere = std::any_of (available.begin(), available.end(),
                                             [&] (const auto& d) { return d.identifier == in->getIdentifier(); });
        if (! stillThere) in->stop();
        return ! stillThere;
    }), midiInputs.end());

    // open new devices
    for (const auto& d : available)
    {
        const bool open = std::any_of (midiInputs.begin(), midiInputs.end(),
                                       [&] (const auto& in) { return in->getIdentifier() == d.identifier; });
        if (! open)
            if (auto in = juce::MidiInput::openDevice (d.identifier, this))
            {
                in->start();
                midiInputs.push_back (std::move (in));
            }
    }

    juce::StringArray names;
    for (const auto& in : midiInputs)
        names.add (in->getName());
    connectedMidiNames = names.joinIntoString (", ");
}

bool NeonForgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NeonForgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    midiCollector.reset (sampleRate);
    synth.allNotesOff (0, false);          // nichts aus der letzten Wiedergabe weiterklingen lassen
    const int over = sampleRate < 80000.0 ? 2 : 1;
    synth.setCurrentPlaybackSampleRate (sampleRate * over);
    drums.prepare (sampleRate * over);
    beatDrums.prepare (sampleRate * over);
    beatGain.reset (sampleRate, 0.02); beatGain.setCurrentAndTargetValue (0.0f);
    beatClock.stop(); seqClock.stop(); beatWasOn = seqWasOn = beatSounds = false;
    soundFx.prepare (sampleRate); performer.prepare (sampleRate); tape.prepare (sampleRate);
    seqKeys.clearQuick(); seqCount = 0; seqOffIn = rollIn = -1; seqFreeBeat = 0.0; pumpBeats = 100.0; pumpGain = 1.0f; kickCount = 0;
    prepareOversampling (juce::jmax (samplesPerBlock, 2048));

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<SynthVoice*> (synth.getVoice (i)))
            v->prepare (sampleRate * over, samplesPerBlock);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    fxExtra.prepare (spec);
    dlyLpL = dlyLpR = 0.0f;
    chorus.prepare (sampleRate);
    plate.prepare (sampleRate);
    limiter.prepare (sampleRate);
    setLatencySamples (limiter.latency());
    for (auto* v : { &masterSmooth, &dlyMixSmooth, &dlyFbSmooth }) v->reset (sampleRate, 0.02);
    masterSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("master")));
    dlyMixSmooth.setCurrentAndTargetValue (p ("dlyMix"));
    dlyFbSmooth.setCurrentAndTargetValue (p ("dlyFb"));
    for (auto* a : { dcX, dcY, dlyHp }) a[0] = a[1] = 0.0f;
    hall.prepare (sampleRate);

    delayBuffer.setSize (2, (int) (sampleRate * 4.0) + 8);
    delayBuffer.clear();
    delayWritePos = 0;
    delaySamplesSmoothed.reset (sampleRate, 0.15);
    delaySamplesSmoothed.setCurrentAndTargetValue ((float) (sampleRate * 0.375));

    arpReset();
    arpSounding.clearQuick();
    previewPhrase = 0; previewSounding = 0;
    tapClock = 0;
    gateGain = 1.0f;
    levelMatch.reset (sampleRate, 0.02);
    levelMatch.setCurrentAndTargetValue (p ("revMix") > 0.001f && p ("revMode") < 0.5f ? 1.0f : juce::Decibels::decibelsToGain (plateDryDb));
    chorusRan = plateRan = hallRan = false;
}

void NeonForgeProcessor::reset()
{
    const juce::ScopedLock sl (getCallbackLock());
    if (delayBuffer.getNumSamples() == 0) return;           // noch nicht vorbereitet
    synth.allNotesOff (0, false);
    drums.stopAll(); beatDrums.stopAll();
    beatClock.stop(); seqClock.stop(); seqKeys.clearQuick(); seqCount = 0; seqOffIn = rollIn = -1;
    soundFx.reset(); performer.reset(); tape.reset();
    arpReset(); arpSounding.clearQuick();
    std::fill (std::begin (chordCount), std::end (chordCount), 0); chordHeld = 0;
    legatoHeld.clearQuick(); legatoBase = legatoCurrent = -1;
    previewPhrase = 0; previewSounding = 0;
    delayBuffer.clear(); dlyLpL = dlyLpR = 0.0f;
    chorusRan = plateRan = hallRan = false;                 // leert Chorus und Hall beim naechsten Einsatz
}

double NeonForgeProcessor::getTailLengthSeconds() const
{
    // so lange klingt der Klang nach dem letzten Ton: danach richten sich Hosts beim Export
    double tail = drumsOn() ? 4.0 : (double) p ("ampR");
    if (p ("dlyMix") > 0.001f)
    {
        const double beat = delayBeats[(int) p ("dlyTime")] * 60.0 / 120.0, fb = p ("dlyFb");
        tail += fb > 0.01 ? beat * (1.0 + std::log (0.001) / std::log (fb)) : beat;
    }
    if (p ("revMix") > 0.001f) tail += p ("revMode") > 0.5f ? 1.2 + 1.8 * p ("revSize") : 0.9 * std::pow (6.0, (double) p ("revSize"));
    return juce::jlimit (4.0, 30.0, tail);
}

//==============================================================================
void NeonForgeProcessor::prepareOversampling (int maxBlock)
{
    osMax = maxBlock;
    synthOs = sr < 80000.0 ? std::make_unique<Oversampler> (2, 1, Oversampler::filterHalfBandPolyphaseIIR, true) : nullptr;
    distOs  = std::make_unique<Oversampler> (2, 2, Oversampler::filterHalfBandPolyphaseIIR, true);
    if (synthOs) synthOs->initProcessing ((size_t) maxBlock);
    distOs->initProcessing ((size_t) maxBlock);
    beatOs  = sr < 80000.0 ? std::make_unique<Oversampler> (2, 1, Oversampler::filterHalfBandPolyphaseIIR, true) : nullptr;
    if (beatOs) beatOs->initProcessing ((size_t) maxBlock);
    beatBuffer.setSize (2, maxBlock); beatBuffer.clear();
    silence.setSize (2, maxBlock); silence.clear();
    for (auto* m : { &midiUp, &beatMidi, &beatMidiUp }) m->ensureSize (4096);
}

// Alle Stimmen rechnen in doppelter Abtastrate: Filter-Saettigung, FM und Ringmodulation bleiben so frei von Aliasing.
void NeonForgeProcessor::renderSynth (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool legato)
{
    const int n = buffer.getNumSamples();
    if (n > osMax) prepareOversampling (n);
    auto run = [&] (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
    {
        drums.render (b, m, drumSettings);                      // Drums antworten nur mit eingeschaltetem Kit
        if (drumSettings.kit > 0)
        {
            drumOffs.clear();                                   // der Synth bekommt dann nur noch das Loslassen
            for (const auto meta : m) if (! meta.getMessage().isNoteOn()) drumOffs.addEvent (meta.data, meta.numBytes, meta.samplePosition);
            synth.renderNextBlock (b, drumOffs, 0, b.getNumSamples());
        }
        else if (legato) renderMono (b, m); else synth.renderNextBlock (b, m, 0, b.getNumSamples());
    };

    if (synthOs == nullptr) { run (buffer, midi); return; }

    midiUp.clear();
    for (const auto meta : midi) midiUp.addEvent (meta.data, meta.numBytes, meta.samplePosition * 2);
    juce::dsp::AudioBlock<const float> quiet (silence.getArrayOfReadPointers(), 2, (size_t) n);
    auto up = synthOs->processSamplesUp (quiet);
    up.clear();
    float* ch[2] { up.getChannelPointer (0), up.getChannelPointer (1) };
    juce::AudioBuffer<float> wide (ch, 2, n * 2);
    run (wide, midiUp);
    juce::dsp::AudioBlock<float> out (buffer.getArrayOfWritePointers(), 2, (size_t) n);
    synthOs->processSamplesDown (out);
}

//==============================================================================
void NeonForgeProcessor::updateParams (double bpm)
{
    auto rate = [&] (const char* free, const char* sync)
    { const double beats = extra::syncBeats ((int) p (sync)); return beats > 0 ? (float) (bpm / 60.0 / beats) : p (free); };
    params.wavePos[0] = p ("osc1Pos");
    params.wavePos[1] = p ("osc2Pos");
    params.lfoFade    = p ("lfoFade");
    drumSettings.kit = (int) p ("drumKit"); drumSettings.solo = (int) p ("drumSolo"); drumSettings.tune = p ("drumTune"); drumSettings.decay = p ("drumDecay");
    drumSettings.punch = p ("drumPunch"); drumSettings.tone = p ("drumTone"); drumSettings.crunch = p ("drumCrunch"); drumSettings.velAmp = p ("velAmp");
    for (int i = 0; i < 4; ++i) drumSettings.level[i] = p (std::array<const char*, 4> { "drumLv0", "drumLv1", "drumLv2", "drumLv3" }[(size_t) i]);
    params.lfo2Wave   = (int) p ("lfo2Wave");
    params.lfo2Rate   = rate ("lfo2Rate", "lfo2Sync");
    params.modEnv     = { p ("modA"), p ("modD"), p ("modS"), p ("modR") };
    params.velAmp     = p ("velAmp");
    params.velCut     = p ("velCut");
    params.drift      = p ("drift");
    params.macro[0] = p ("mac1"); params.macro[1] = p ("mac2"); params.macro[2] = p ("mac3"); params.macro[3] = p ("mac4");
    for (int i = 0; i < mod::slots; ++i)
        params.matrix[i] = { (int) matrixParams[i][0]->load(), (int) matrixParams[i][1]->load(), matrixParams[i][2]->load() };


    for (int o = 0; o < 2; ++o)
    {
        const auto& op = oscParams[(size_t) o];
        params.wave[o]   = (int) op.wave->load();
        params.octave[o] = (int) op.oct->load();
        params.semi[o]   = (int) op.semi->load();
        params.voices[o] = (int) op.voices->load();
        params.detune[o] = op.detune->load();
        params.spread[o] = op.spread->load();
        params.level[o]  = op.level->load();
    }

    params.subLevel   = p ("subLevel");
    params.noiseLevel = p ("noiseLevel");
    params.filterMode = (int) p ("fltMode");
    params.cutoff     = p ("fltCutoff");
    params.resonance  = p ("fltReso");
    params.drive      = p ("fltDrive");
    params.envAmount  = p ("fltEnv");
    params.keyTrack   = p ("keyTrack");
    params.fltEnv     = { p ("fltA"), p ("fltD"), p ("fltS"), p ("fltR") };
    params.ampEnv     = { p ("ampA"), p ("ampD"), p ("ampS"), p ("ampR") };
    params.lfoRate    = rate ("lfoRate", "lfoSync");
    params.lfoCutoff  = p ("lfoCut");
    params.lfoPitch   = p ("lfoPitch");
    params.glide      = p ("glide");

    params.fm         = p ("oscFm");
    params.ring       = p ("oscRing");
    params.pulseWidth = p ("pulseW");
    params.lfoPwm     = p ("lfoPwm");
    params.pitchEnv   = p ("pitchEnv");
    params.pitchTime  = p ("pitchTime");
    params.lfoWave    = (int) p ("lfoWave");
    params.lfoAmp     = p ("lfoAmp");
    params.wheelVib   = p ("wheelVib");

    if (p ("seqOn") > 0.5f) params.glide = juce::jmax (params.glide, 0.1f);          // sonst waere SLIDE bei GLIDE 0 nicht zu hoeren

    beatSettings.kit = 1 + (int) p ("beatKit"); beatSettings.decay = p ("beatDecay"); beatSettings.tone = p ("beatTone"); beatSettings.crunch = p ("beatDrive");
    beatPadGain.fill (1.0f);
    for (int t = 0; t < groove::numTracks; ++t)
    { const float v = grooveParams.level[(size_t) t]->load() / 0.8f; beatPadGain[(size_t) groove::tracks()[(size_t) t].pad] = v * v; }
    beatSettings.padGain = beatPadGain.data();
    beatSettings.pads = drumSettings.pads = &padValues;
    beatSettings.echoSeconds = drumSettings.echoSeconds = drum::echoBeats[juce::jlimit (0, 5, (int) p ("padEchoTime"))] * 60.0 / bpm;
    params.piano = { p ("pnoHammer"), p ("pnoRing"), p ("pnoBody"), p ("pnoMetal") };
    soundSettings = { (int) p ("flt2Type"), (int) p ("fxRate"), p ("flt2Cut"), p ("flt2Reso"), p ("flt2Env"), p ("flt2Wob"), p ("flt2Mix"), p ("fxGrit"), p ("fxFlange"), p ("fxPan"), p ("fxAir"), p ("fxMono") };

    liveSettings = { p ("liveFilter"), p ("liveReso"), p ("liveBuild"), (int) p ("liveRise"), (int) p ("liveRepeat"), p ("liveStop") > 0.5f };
    fxSettings = { p ("crush"), p ("phsMix"), p ("phsRate"), p ("eqLow"), p ("eqMid"), p ("eqHigh"), p ("comp"), p ("stWidth") };
}

//==============================================================================
void NeonForgeProcessor::arpAllOff (juce::MidiBuffer& out, int pos)
{
    for (int n : arpSounding)
        out.addEvent (juce::MidiMessage::noteOff (1, n), pos);
    arpSounding.clearQuick();
}

void NeonForgeProcessor::arpReset()
{
    heldNotes.clear(); keysDown.clear(); playedOrder.clearQuick();
    arpPos = arpStepNo = 0; arpLastSingle = -1;
    currentArpStep.store (-1);
}

void NeonForgeProcessor::tapNotes (const juce::MidiBuffer& midi, int numSamples)
{
    if (noteTap != nullptr)
        for (const auto meta : midi)
            if (meta.getMessage().isNoteOn())
                noteTap->push_back ({ tapClock + meta.samplePosition, meta.getMessage().getNoteNumber(), (int) meta.getMessage().getVelocity() });
    tapClock += numSamples;
}

// arp on/off handling; returns true in the block the arp was switched on
bool NeonForgeProcessor::arpSwitch (juce::MidiBuffer& midi, int numSamples, double bpm)
{
    const bool on = p ("arpOn") > 0.5f && p ("seqOn") < 0.5f, justOn = on && ! arpWasOn;
    if (justOn) arpReset();
    if (on)
        processArp (midi, numSamples, bpm);
    else if (arpWasOn)
    {
        arpAllOff (midi, 0);
        arpReset();
    }
    arpWasOn = on;
    return justOn;
}

// Chord memory: every key plays the chosen chord on top of itself.
void NeonForgeProcessor::processChord (juce::MidiBuffer& midi)
{
    const int mode = seqMode == 2 ? 0 : (int) p ("chordMode");      // der Sequencer spielt schon Akkorde
    if (mode == 0 && chordHeld == 0)
        return;

    static const std::vector<int> chords[] =
    {
        { 0 }, { 0, 4, 7 }, { 0, 3, 7 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 4, 7, 10 },
        { 0, 2, 7 }, { 0, 5, 7 }, { 0, 7, 12 }, { 0, 12 }, { 0, 4, 7, 14 }, { 0, 3, 7, 14 },
        { 0, 3, 6 }, { 0, 4, 8 }, { 0, 4, 7, 9 }, { 0, 3, 7, 10, 14 }
    };
    const auto& iv = chords[juce::jlimit (0, (int) std::size (chords) - 1, mode)];

    auto& out = midiScratch; out.clear();
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int pos = meta.samplePosition;
        if (! msg.isNoteOnOrOff())
        {
            if (msg.isAllNotesOff() || msg.isAllSoundOff()) { std::fill (std::begin (chordCount), std::end (chordCount), 0); chordHeld = 0; }
            out.addEvent (msg, pos);
            continue;
        }
        const int key = msg.getNoteNumber(), ch = msg.getChannel();
        if (chordCount[key] > 0)            // release what this key played before
        {
            for (int k = 0; k < chordCount[key]; ++k)
                out.addEvent (juce::MidiMessage::noteOff (ch, chordNotes[key][k]), pos);
            chordCount[key] = 0;
            --chordHeld;
        }
        if (msg.isNoteOn())
        {
            int c = 0;
            for (int i : iv)
                if (c < 6 && key + i <= 127)
                {
                    chordNotes[key][c++] = key + i;
                    out.addEvent (juce::MidiMessage::noteOn (ch, key + i, msg.getVelocity()), pos);
                }
            chordCount[key] = c;
            ++chordHeld;
        }
    }
    midi.swapWith (out);
}

//==============================================================================
// Arpeggiator: 9 play orders, octave range, straight/triplet/dotted rates, swing,
// a 16-step rhythm (steps that are off are rests), latch and velocity modes.
//
// Arp Start "Song Grid": bei laufendem Song sitzen die Schritte auf dessen Raster, egal wann die Taste kommt.
void NeonForgeProcessor::arpFollowSong (double stepSamples, float swing)
{
    // Lage in Schritten; mit Swing ist der erste Schritt eines Paares laenger
    const double beats = arpBeats[juce::jlimit (0, (int) std::size (arpBeats) - 1, (int) p ("arpRate"))];
    const double pos = songPpq / beats, tol = 1.5 / stepSamples;
    const double pair = std::floor (pos / 2.0), in = pos - 2.0 * pair, first = 1.0 + swing;
    double to = 0.0; juce::int64 step = (juce::int64) pair * 2;
    if (in <= tol)              to = juce::jmax (0.0, -in);
    else if (in <= first + tol) { to = juce::jmax (0.0, first - in); ++step; }
    else                        { to = 2.0 - in; step += 2; }
    if (to * stepSamples < 2.0 && arpSinceStep < juce::jmin (64, (int) (stepSamples * 0.25)))      // dieser Schritt ist gerade erklungen
    {
        ++step;
        to += (step % 2 != 0) ? first : 1.0 - swing;
    }
    arpSamplesToNext = std::floor (to * stepSamples + 0.5);
    arpStepNo = (int) (((step % 5040) + 5040) % 5040);      // teilbar durch fast jede Musterlaenge
}

void NeonForgeProcessor::processArp (juce::MidiBuffer& midi, int numSamples, double bpm)
{
    auto& out = midiScratch; out.clear();
    const int rate = juce::jlimit (0, (int) std::size (arpBeats) - 1, (int) p ("arpRate"));
    const double stepSamples = 60.0 / bpm * arpBeats[rate] * sr;
    const float gate   = p ("arpGate");
    const int octaves  = juce::jlimit (1, 4, (int) p ("arpOct"));
    const int mode     = (int) p ("arpMode");
    const bool latch   = p ("arpLatch") > 0.5f;
    const float swing  = p ("arpSwing");
    const int velMode  = (int) p ("arpVel");
    const int length   = juce::jlimit (1, 16, (int) p ("arpLen"));
    bool stepOn[16];
    for (int s = 0; s < 16; ++s)
        stepOn[s] = arpStepsOn[(size_t) s]->load() > 0.5f;
    const bool grid = songRuns && p ("arpStart") > 0.5f;
    if (grid) arpFollowSong (stepSamples, swing);

    if (arpLatchWas && ! latch)             // latch released: keep only the keys still held
        for (int k = heldNotes.size(); --k >= 0;)
            if (! keysDown.contains (heldNotes[k]))
            {
                playedOrder.removeFirstMatchingValue (heldNotes[k]);
                heldNotes.remove (k);
            }
    arpLatchWas = latch;

    auto it = midi.begin();
    for (int i = 0; i < numSamples; ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i)
        {
            const auto msg = (*it).getMessage();
            ++it;
            if (! msg.isNoteOnOrOff())
            {
                if (msg.isAllNotesOff() || msg.isAllSoundOff())      // Panik-Taste oder Stopp: auch Latch laesst los
                {
                    arpAllOff (out, i);
                    heldNotes.clearQuick(); keysDown.clearQuick(); playedOrder.clearQuick();
                }
                out.addEvent (msg, i);
                continue;
            }
            const int n = msg.getNoteNumber();
            if (msg.isNoteOn())
            {
                const bool wasEmpty = heldNotes.isEmpty();
                if (latch && keysDown.isEmpty())        // a new chord replaces the latched one
                {
                    heldNotes.clear();
                    playedOrder.clearQuick();
                }
                if (wasEmpty && grid)                   // etwas zu spaet gedrueckt: der laufende Schritt klingt noch sofort
                {
                    arpPos = 0; arpLastSingle = -1;
                    if (arpSinceStep < (int) juce::jmin (0.03 * sr, stepSamples * 0.3)) arpCatchUp = true;
                }
                else if (wasEmpty)                      // start in time with the key press
                {
                    arpSamplesToNext = 0.0;
                    arpPos = arpStepNo = 0;
                    arpLastSingle = -1;
                }
                keysDown.add (n);
                heldNotes.add (n);
                if (! playedOrder.contains (n)) playedOrder.add (n);
                arpVelocity = msg.getFloatVelocity();
            }
            else
            {
                keysDown.removeValue (n);
                if (! latch)
                {
                    heldNotes.removeValue (n);
                    playedOrder.removeFirstMatchingValue (n);
                }
            }
        }

        if (! arpSounding.isEmpty() && ++arpNoteSamples >= arpNoteLength)
            arpAllOff (out, i);

        const bool late = arpCatchUp; arpCatchUp = false;
        if (late || arpSamplesToNext <= 0.0)
        {
            const double toNext = arpSamplesToNext;
            if (late) --arpStepNo; else arpSinceStep = 0;
            const int stepIdx = (arpStepNo + 5040) % length;
            arpAllOff (out, i);
            double thisStep = stepSamples;
            if (swing > 0.0f)
                thisStep *= ((grid ? arpStepNo : stepIdx) % 2 == 0) ? 1.0 + swing : 1.0 - swing;

            if (heldNotes.isEmpty())
                currentArpStep.store (-1);
            else
            {
                currentArpStep.store (stepIdx);
                if (stepOn[stepIdx])
                {
                    // sequence over the octave range
                    int up[128 * 4]; int nUp = 0;
                    const bool played = mode == 4;
                    for (int o = 0; o < octaves; ++o)
                        for (int k = 0; k < heldNotes.size(); ++k)
                            if (nUp < 512)
                                up[nUp++] = (played ? playedOrder[juce::jmin (k, playedOrder.size() - 1)] : heldNotes[k]) + 12 * o;

                    float vel = arpVelocity;
                    if (velMode == 1) vel = 0.8f;
                    else if (velMode == 2) vel = juce::jlimit (0.05f, 1.0f, arpVelocity * ((stepIdx % 4 == 0) ? 1.25f : 0.75f));

                    auto playNote = [&] (int note)
                    {
                        note = juce::jlimit (0, 127, note);
                        if (arpSounding.contains (note)) return;
                        out.addEvent (juce::MidiMessage::noteOn (1, note, vel), i);
                        arpSounding.add (note);
                    };

                    if (mode == 8)                  // Chord: all notes, octave by octave
                    {
                        const int o = arpPos % octaves;
                        for (int k = 0; k < heldNotes.size(); ++k)
                            playNote (heldNotes[k] + 12 * o);
                    }
                    else
                    {
                        int seq[1024]; int nSeq = 0;
                        auto pushRev = [&] (int from, int to) { for (int k = from; k >= to; --k) seq[nSeq++] = up[k]; };
                        switch (mode)
                        {
                            case 1:  pushRev (nUp - 1, 0); break;                                         // Down
                            case 2:  for (int k = 0; k < nUp; ++k) seq[nSeq++] = up[k]; pushRev (nUp - 2, 1); break;   // Up/Down
                            case 5:  pushRev (nUp - 1, 0); for (int k = 1; k < nUp - 1; ++k) seq[nSeq++] = up[k]; break; // Down/Up
                            case 6:                                                                        // Converge
                            case 7:                                                                        // Diverge
                            {
                                int lo = 0, hi = nUp - 1, tmp[512]; int nt = 0;
                                while (lo <= hi) { tmp[nt++] = up[lo++]; if (lo <= hi) tmp[nt++] = up[hi--]; }
                                for (int k = 0; k < nt; ++k) seq[nSeq++] = mode == 6 ? tmp[k] : tmp[nt - 1 - k];
                                break;
                            }
                            default: for (int k = 0; k < nUp; ++k) seq[nSeq++] = up[k]; break;           // Up, Random, As Played
                        }
                        int note;
                        if (mode == 3)              // Random, no immediate repeat
                        {
                            int r = random.nextInt (nSeq);
                            if (nSeq > 1 && seq[r] == arpLastSingle) r = (r + 1 + random.nextInt (nSeq - 1)) % nSeq;
                            note = seq[r];
                        }
                        else
                            note = seq[arpPos % juce::jmax (1, nSeq)];
                        arpLastSingle = note;
                        playNote (note);
                    }
                    ++arpPos;
                    arpNoteSamples = 0;
                    arpNoteLength = juce::jmax (1, (int) (thisStep * gate));
                }
            }
            arpSamplesToNext = late ? toNext : toNext + thisStep;
            ++arpStepNo;
        }
        arpSamplesToNext -= 1.0;
        if (arpSinceStep < 1 << 20) ++arpSinceStep;
    }
    midi.swapWith (out);
}

//==============================================================================
// Beat: eigene Drum-Maschine neben dem Synth, sie laeuft an den Effekten vorbei direkt in den Limiter.
void NeonForgeProcessor::processBeat (int n, double beat, double beatsPerSample, bool running)
{
    if (n > osMax) prepareOversampling (n);
    beatMidi.clear(); kickCount = 0;
    const float human = p ("beatHuman");
    auto strike = [&] (int t, int at, float velocity)
    {
        if (t == 0 && kickCount < (int) kickAt.size()) kickAt[(size_t) kickCount++] = at;      // Pump folgt der Kick, auch wenn sie leise oder stumm ist
        if (grooveParams.level[(size_t) t]->load() < 0.01f || grooveParams.mute[(size_t) t]->load() > 0.5f) return;
        if (human > 0.001f) velocity *= 1.0f - 0.5f * human * random.nextFloat();
        beatMidi.addEvent (juce::MidiMessage::noteOn (1, drum::firstNote + groove::tracks()[(size_t) t].pad, velocity), at);
    };
    auto rollBefore = [&] (int end)
    {
        if (rollIn < 0 || rollIn >= end) return;
        for (int t = 0; t < groove::numTracks; ++t) if ((rollMask >> t & 1) != 0) strike (t, rollIn, 0.8f);
        rollIn = -1;
    };
    if (running)
    {
        const double swing = p ("grooveSwing");
        if (! beatClock.running || std::abs (beat - beatClock.expected) > 0.01) rollIn = -1;             // Sprung im Song
        beatClock.block (beat, beatsPerSample, n, groove::stepBeats, swing, [&] (int at, juce::int64 step)
        {
            rollBefore (at);
            const int idx = groove::wrap (step, groove::numSteps); const auto& now = patternOf ((double) step * groove::stepBeats);
            currentBeatStep.store (idx); currentPattern.store ((int) (&now - grooveParams.pattern.data()));
            rollMask = 0;
            for (int t = 0; t < groove::numTracks; ++t)
            {
                const int state = groove::stateOf ((int) now.hit[(size_t) t]->load(), (int) now.acc[(size_t) t]->load(), idx);
                if (state == groove::stepOff) continue;
                strike (t, at, state == groove::stepAccent ? 1.0f : 0.68f);
                if (state == groove::stepRoll) rollMask |= 1 << t;
            }
            rollIn = rollMask == 0 ? -1 : at + (int) (0.5 * (groove::onsetOf (step + 1, swing) - groove::onsetOf (step, swing)) * groove::stepBeats / beatsPerSample);
        });
        rollBefore (n);
        if (rollIn >= 0) rollIn -= n;
    }
    else { beatClock.stop(); rollIn = -1; currentBeatStep.store (-1); }
    if (const int a = auditionPad.exchange (-1); a >= 0) beatMidi.addEvent (juce::MidiMessage::noteOn (1, drum::firstNote + a, 0.8f), 0);

    const float level = p ("beatLevel");
    const float gain = 0.55f * level * level * groove::kitTrim[(size_t) juce::jlimit (0, 7, (int) p ("beatKit"))];
    if (! beatSounds) beatGain.setCurrentAndTargetValue (gain); else beatGain.setTargetValue (gain);
    beatSounds = ! beatMidi.isEmpty() || beatDrums.active();
    if (! beatSounds) return;

    if (beatOs == nullptr)
    {
        juce::AudioBuffer<float> part (beatBuffer.getArrayOfWritePointers(), 2, n); part.clear();
        beatDrums.render (part, beatMidi, beatSettings);
        return;
    }
    beatMidiUp.clear();
    for (const auto meta : beatMidi) beatMidiUp.addEvent (meta.data, meta.numBytes, meta.samplePosition * 2);
    juce::dsp::AudioBlock<const float> quiet (silence.getArrayOfReadPointers(), 2, (size_t) n);
    auto up = beatOs->processSamplesUp (quiet); up.clear();
    float* ch[2] { up.getChannelPointer (0), up.getChannelPointer (1) };
    juce::AudioBuffer<float> wide (ch, 2, n * 2);
    beatDrums.render (wide, beatMidiUp, beatSettings);
    juce::dsp::AudioBlock<float> out (beatBuffer.getArrayOfWritePointers(), 2, (size_t) n);
    beatOs->processSamplesDown (out);
}

void NeonForgeProcessor::seqRelease (juce::MidiBuffer& midi, int pos)
{
    for (int k = 0; k < seqCount; ++k) midi.addEvent (juce::MidiMessage::noteOff (1, seqSounding[(size_t) k]), pos);
    seqCount = 0; seqOffIn = -1;
}

// Melodie-Sequencer: spielt seine Linie zur gehaltenen Taste oder dauernd. Laeuft ein Takt, sitzt sie auf dessen Raster,
// sonst beginnt sie mit der Taste. Ein Slide haelt den Ton davor, bis der neue da ist; daraus macht renderMono das Gleiten.
void NeonForgeProcessor::processSeq (juce::MidiBuffer& midi, int n, double beat, double beatsPerSample, bool grid)
{
    const bool on = p ("seqOn") > 0.5f;
    if (! on)                                            // gehaltene Tasten trotzdem kennen, falls er gleich eingeschaltet wird
    {
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) seqKeys.addIfNotAlreadyThere (m.getNoteNumber());
            else if (m.isNoteOff()) seqKeys.removeFirstMatchingValue (m.getNoteNumber());
            else if (m.isAllNotesOff() || m.isAllSoundOff()) seqKeys.clearQuick();
        }
        return;
    }

    auto& out = midiScratch; out.clear();
    const int length = juce::jlimit (1, groove::numSteps, (int) p ("seqLen")), chord = (int) p ("seqChord");
    const double stepBeats = groove::seqBeats[juce::jlimit (0, (int) std::size (groove::seqBeats) - 1, (int) p ("seqRate"))], swing = p ("grooveSwing");
    const float gate = p ("seqGate");
    const bool always = p ("seqPlay") > 0.5f && grid;
    double pos = grid ? beat : seqFreeBeat;
    if (! seqClock.running || std::abs (pos - seqClock.expected) > 0.01) seqClock.locate (pos, stepBeats, swing);
    if (std::abs (stepBeats * groove::onsetOf (seqClock.next, swing) - pos) > 2.0 * stepBeats) seqClock.locate (pos, stepBeats, swing);      // RATE wurde gerade umgestellt
    seqClock.running = true;

    auto root = [&] { return ! seqKeys.isEmpty() ? seqKeys.getLast() : always ? (int) p ("seqRoot") : -1; };
    auto release = [&] (int i) { seqRelease (out, i); };
    auto fire = [&] (juce::int64 step, int i)
    {
        const int r = root(), idx = groove::wrap (step, length), after = groove::wrap (step + 1, length);
        const auto &now = patternOf ((double) step * stepBeats), &then = patternOf ((double) (step + 1) * stepBeats);
        const int hits = (int) now.seqHit->load(), accents = (int) now.seqAcc->load(), slides = (int) now.seqSlide->load();
        if (r < 0) { release (i); currentSeqStep.store (-1); return; }
        currentSeqStep.store (idx); currentPattern.store ((int) (&now - grooveParams.pattern.data()));
        if ((hits >> idx & 1) == 0) { if (seqOffIn < 0) release (i); return; }
        const int semi = (int) now.note[(size_t) idx]->load(); const float velocity = (accents >> idx & 1) != 0 ? 1.0f : 0.72f;
        const bool slide = (slides >> idx & 1) != 0 && seqCount > 0;
        std::array<int, 6> notes {}; int count = 1;
        if (chord > 0) count = groove::chordNotes (r, semi, chord, notes); else notes[0] = juce::jlimit (0, 127, r + semi);
        const bool same = count == seqCount && std::equal (notes.begin(), notes.begin() + count, seqSounding.begin());
        auto start = [&] { for (int k = 0; k < count; ++k) out.addEvent (juce::MidiMessage::noteOn (1, notes[(size_t) k], velocity), i); };
        if (! slide) { release (i); start(); }
        else if (! same && chord > 0) { release (i); start(); }
        else if (! same) { start(); release (i); }                                    // ueberlappend: daraus macht renderMono das Gleiten
        seqSounding = notes; seqCount = count;
        const double samples = (groove::onsetOf (step + 1, swing) - groove::onsetOf (step, swing)) * stepBeats / beatsPerSample;
        const bool tied = ((int) then.seqHit->load() >> after & 1) != 0 && ((int) then.seqSlide->load() >> after & 1) != 0;
        seqOffIn = tied ? -1 : juce::jmax (1, (int) (samples * gate));
    };

    auto it = midi.begin();
    for (int i = 0; i < n; ++i)
    {
        while (it != midi.end() && ((*it).samplePosition <= i || i == n - 1))
        {
            const auto msg = (*it).getMessage(); ++it;
            if (! msg.isNoteOnOrOff())
            {
                if (msg.isAllNotesOff() || msg.isAllSoundOff()) { seqKeys.clearQuick(); release (i); }
                out.addEvent (msg, i);
                continue;
            }
            const int key = msg.getNoteNumber();
            const bool first = seqKeys.isEmpty() && ! always;
            seqKeys.removeFirstMatchingValue (key);
            if (msg.isNoteOn())
            {
                seqKeys.add (key);
                if (! grid && first) { pos = -beatsPerSample * i; seqClock.next = 0; }                  // beginnt mit der Taste
                else
                {
                    // knapp zu spaet gespielt: der laufende Schritt klingt noch sofort in der neuen Tonart
                    const double late = pos + beatsPerSample * i - groove::onsetOf (seqClock.next - 1, swing) * stepBeats;
                    if (late >= 0.0 && late / beatsPerSample < juce::jmin (first ? 0.03 * sr : 0.004 * sr, 0.3 * stepBeats / beatsPerSample)) fire (seqClock.next - 1, i);
                }
            }
            else if (root() < 0) { release (i); currentSeqStep.store (-1); }
        }
        if (seqOffIn > 0 && --seqOffIn == 0) release (i);
        while (groove::onsetOf (seqClock.next, swing) * stepBeats <= pos + beatsPerSample * ((double) i + 0.5)) { fire (seqClock.next, i); ++seqClock.next; }
    }
    seqClock.expected = pos + beatsPerSample * n;
    seqFreeBeat = seqClock.expected;
    midi.swapWith (out);
}

// Pump: der Synth weicht im Takt oder bei jeder Kick aus und schwillt wieder an, wie mit einem Sidechain-Kompressor.
void NeonForgeProcessor::processPump (float* L, float* R, int n, double beat, double beatsPerSample)
{
    const float amount = p ("pumpAmt");
    if (amount < 0.001f && pumpGain > 0.9999f) { pumpGain = 1.0f; pumpBeats = 100.0; return; }
    static constexpr double periods[] { 1.0, 0.5, 2.0, 1.0 };
    const int mode = juce::jlimit (0, 3, (int) p ("pumpRate"));
    const double period = periods[mode], span = period * p ("pumpLen");
    const float smooth = 1.0f - std::exp (-1.0f / (0.002f * (float) sr));
    int kick = 0;
    for (int i = 0; i < n; ++i)
    {
        double t;
        if (mode == 3)
        {
            if (kick < kickCount && kickAt[(size_t) kick] <= i) { pumpBeats = 0.0; ++kick; }
            t = pumpBeats; pumpBeats += beatsPerSample;
        }
        else { const double at = beat + beatsPerSample * i; t = at - period * std::floor (at / period); }
        const float x = (float) juce::jmin (1.0, t / span);
        const float target = 1.0f - amount * (1.0f - x * x * (3.0f - 2.0f * x));
        pumpGain += (target - pumpGain) * smooth;
        L[i] *= pumpGain; R[i] *= pumpGain;
    }
}

//==============================================================================
void NeonForgeProcessor::setGroove (const std::vector<std::pair<juce::String, float>>& values)
{
    pushUndo();
    for (const auto& [id, v] : values)
        if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (v));
}

void NeonForgeProcessor::loadBeat (int index)
{
    const auto& all = groove::beats(); if (! juce::isPositiveAndBelow (index, (int) all.size())) return;
    const auto& b = all[(size_t) index]; const int at = shownPattern();
    Values v { { "beatKit", (float) (b.kit - 1) }, { "grooveSwing", b.swing } };
    for (int t = 0; t < groove::numTracks; ++t)
    {
        v.push_back ({ groove::trackId ("beatHit", t, at), (float) groove::maskOf (b.rows[(size_t) t], false) });
        v.push_back ({ groove::trackId ("beatAcc", t, at), (float) groove::maskOf (b.rows[(size_t) t], true) });
    }
    setGroove (v);
}

void NeonForgeProcessor::editPad (int pad, bool strike)
{
    if (! strike) return;
    if (drumsOn()) { keyboardState.noteOn (1, drum::firstNote + pad, 0.8f); keyboardState.noteOff (1, drum::firstNote + pad, 0.0f); }
    else auditionPad.store (pad);
}

void NeonForgeProcessor::resetPad (int pad)
{
    pushUndo();
    for (int v = 0; v < drum::numPadValues; ++v) if (auto* rp = apvts.getParameter (drum::padId (v, pad))) rp->setValueNotifyingHost (rp->getDefaultValue());
}

bool NeonForgeProcessor::padIsEdited (int pad) const
{
    for (int v = 0; v < drum::numPadValues; ++v) if (auto* rp = apvts.getParameter (drum::padId (v, pad)); std::abs (rp->getValue() - rp->getDefaultValue()) > 1.0e-4f) return true;
    return false;
}

void NeonForgeProcessor::clearBeat()
{
    Values v; const int at = shownPattern();
    for (int t = 0; t < groove::numTracks; ++t) { v.push_back ({ groove::trackId ("beatHit", t, at), 0.0f }); v.push_back ({ groove::trackId ("beatAcc", t, at), 0.0f }); }
    setGroove (v);
}

// Neuer Beat: die Kick bleibt gerade, Clap auf 2 und 4, darum herum wird gewuerfelt
void NeonForgeProcessor::randomBeat()
{
    auto& r = random2; auto chance = [&r] (float c) { return r.nextFloat() < c; };
    int hit[groove::numTracks] {}, acc[groove::numTracks] {};
    auto put = [&] (int t, int step, bool accent) { hit[t] |= 1 << step; if (accent) acc[t] |= 1 << step; };
    auto roll = [&] (int t, int step) { hit[t] &= ~(1 << step); acc[t] |= 1 << step; };
    const bool clap = chance (0.75f), sixteenths = chance (0.5f), ride = chance (0.35f), broken = chance (0.2f);
    for (int s = 0; s < 16; ++s)
    {
        if (broken ? s == 0 || s == 10 || (s % 4 == 0 && chance (0.3f)) : s % 4 == 0) put (0, s, true);
        else if (s % 2 != 0 ? chance (0.05f) : chance (0.08f)) put (0, s, false);
        if (s == 4 || s == 12) put (clap ? 1 : 2, s, true); else if (s > 12 && chance (0.15f)) put (2, s, false);
        if (sixteenths ? chance (0.85f) : s % 2 == 0) put (3, s, s % 4 == 2 && chance (0.5f));
        if (s % 4 == 2 && chance (0.85f)) put (4, s, chance (0.6f));
        if (ride && s % 2 == 0) put (5, s, s % 4 == 0);
        if (chance (s % 4 == 0 ? 0.06f : 0.24f)) put (6, s, chance (0.2f));
        if (chance (s % 4 == 0 ? 0.05f : 0.22f)) put (7, s, chance (0.3f));
    }
    if (chance (0.35f)) roll (3, chance (0.5f) ? 7 : 15);
    Values v; const int at = shownPattern();
    for (int t = 0; t < groove::numTracks; ++t) { v.push_back ({ groove::trackId ("beatHit", t, at), (float) hit[t] }); v.push_back ({ groove::trackId ("beatAcc", t, at), (float) acc[t] }); }
    setGroove (v);
}

void NeonForgeProcessor::loadLine (int index)
{
    const auto& all = groove::lines(); if (! juce::isPositiveAndBelow (index, (int) all.size())) return;
    const auto& l = all[(size_t) index]; const int at = shownPattern();
    Values v { { "seqLen", 16.0f }, { "seqChord", 0.0f }, { groove::patternId ("seqHit", at), (float) groove::maskOf (l.on, false) }, { groove::patternId ("seqAcc", at), (float) groove::maskOf (l.on, true) },
               { groove::patternId ("seqSlide", at), (float) groove::maskOf (l.slide, false) } };
    for (int i = 0; i < groove::numSteps; ++i) v.push_back ({ groove::trackId ("seqNote", i, at), (float) l.note[(size_t) i] });
    setGroove (v);
}

void NeonForgeProcessor::clearLine()
{
    const int at = shownPattern();
    Values v { { groove::patternId ("seqHit", at), 0.0f }, { groove::patternId ("seqAcc", at), 0.0f }, { groove::patternId ("seqSlide", at), 0.0f } };
    for (int i = 0; i < groove::numSteps; ++i) v.push_back ({ groove::trackId ("seqNote", i, at), 0.0f });
    setGroove (v);
}

// Neue Linie in Moll oder Phrygisch: Grundton am haeufigsten, dazu Oktaven und ein paar Farbtoene. Mit Akkorden wechselt sie seltener.
void NeonForgeProcessor::randomLine()
{
    auto& r = random2; const int at = shownPattern(), chord = (int) p ("seqChord");
    static constexpr int minor[] { 0, 3, 5, 7, 10 }, phrygian[] { 0, 1, 3, 7, 10 }, major[] { 0, 4, 5, 7, 9 }, stab[] { 0, 0, 3, 5, 10 };
    const auto* scale = chord == groove::chordStab ? stab : chord == groove::chordMajor || chord == groove::chordMajor7 ? major : chord == 0 && r.nextInt (3) == 0 ? phrygian : minor;
    const float density = chord > 0 ? 0.25f + 0.2f * r.nextFloat() : 0.55f + 0.35f * r.nextFloat(), slidiness = chord > 0 ? 0.0f : 0.35f * r.nextFloat();
    const int early = scale[r.nextInt (5)], later = scale[r.nextInt (5)], split = r.nextBool() ? 8 : 10;
    int hit = 1, acc = 1, slide = 0;
    Values v;
    for (int i = 0; i < groove::numSteps; ++i)
    {
        if (i > 0 && r.nextFloat() < density)
        {
            hit |= 1 << i;
            if (r.nextFloat() < 0.28f) acc |= 1 << i;
            if ((hit >> (i - 1) & 1) != 0 && r.nextFloat() < slidiness) slide |= 1 << i;
        }
        int note = i == 0 || r.nextFloat() < 0.5f ? 0 : scale[r.nextInt (5)];
        if (i > 0 && r.nextFloat() < 0.25f) note += 12;
        if (chord > 0) note = i < split ? early : later;
        v.push_back ({ groove::trackId ("seqNote", i, at), (float) note });
    }
    v.push_back ({ groove::patternId ("seqHit", at), (float) hit }); v.push_back ({ groove::patternId ("seqAcc", at), (float) acc }); v.push_back ({ groove::patternId ("seqSlide", at), (float) slide });
    setGroove (v);
}

//==============================================================================
void NeonForgeProcessor::selectPattern (int index)
{
    if (auto* rp = apvts.getParameter ("groovePat"))
    { rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->convertTo0to1 ((float) index)); rp->endChangeGesture(); }
}

bool NeonForgeProcessor::patternIsEmpty (int index) const
{
    const auto& g = grooveParams.pattern[(size_t) index]; int any = (int) g.seqHit->load();
    for (int t = 0; t < groove::numTracks; ++t) any |= (int) g.hit[(size_t) t]->load() | (int) g.acc[(size_t) t]->load();
    return any == 0;
}

// Der Fill setzt im letzten Viertel an: die Kick setzt aus, die Snare wird dichter und rollt in die Eins
void NeonForgeProcessor::copyInto (Values& v, int from, int to, bool withFill) const
{
    const auto& g = grooveParams.pattern[(size_t) from];
    for (int t = 0; t < groove::numTracks; ++t)
    {
        int hit = (int) g.hit[(size_t) t]->load(), acc = (int) g.acc[(size_t) t]->load();
        if (withFill)
        {
            if (t == 0) { hit &= 0x1fff; acc &= 0x1fff; }                                                // Kick bis Schritt 13
            if (t == 2) { hit = (hit & 0x0fff) | 0x7000; acc = (acc & 0x0fff) | 0xc000; }                   // Schlag, Schlag, betont, Roll
            if (t == 4) { hit &= 0x0fff; acc &= 0x0fff; }
            if (t == 7) { hit = (hit & 0x0fff) | 0xa000; acc &= 0x0fff; }
        }
        v.push_back ({ groove::trackId ("beatHit", t, to), (float) hit }); v.push_back ({ groove::trackId ("beatAcc", t, to), (float) acc });
    }
    v.push_back ({ groove::patternId ("seqHit", to), g.seqHit->load() }); v.push_back ({ groove::patternId ("seqAcc", to), g.seqAcc->load() }); v.push_back ({ groove::patternId ("seqSlide", to), g.seqSlide->load() });
    for (int i = 0; i < groove::numSteps; ++i) v.push_back ({ groove::trackId ("seqNote", i, to), g.note[(size_t) i]->load() });
}

void NeonForgeProcessor::copyPattern (int to, bool withFill)
{
    Values v; copyInto (v, shownPattern(), to, withFill);
    if (to != shownPattern()) v.push_back ({ "groovePat", (float) to });
    setGroove (v);
}

void NeonForgeProcessor::setChain (int index)
{
    Values v { { "grooveChain", (float) index } }; const juce::String order (groove::chains()[(size_t) juce::jlimit (0, (int) groove::chains().size() - 1, index)].order);
    for (int k = 0; k < groove::numPatterns; ++k)
        if (order.containsChar ((juce::juce_wchar) ('A' + k)) && k != shownPattern() && patternIsEmpty (k))
            copyInto (v, shownPattern(), k, order.getLastCharacter() == (juce::juce_wchar) ('A' + k));
    setGroove (v);
}

void NeonForgeProcessor::loadKeys (int index)
{
    const auto& all = groove::keys(); if (! juce::isPositiveAndBelow (index, (int) all.size())) return;
    const auto& k = all[(size_t) index]; const int from = shownPattern();
    Values v;
    for (int to = 0; to < groove::numPatterns; ++to)                    // der Beat laeuft durch alle vier Takte
        if (patternIsEmpty (to)) copyInto (v, from, to, false);
    for (int to = 0; to < groove::numPatterns; ++to)
    {
        v.push_back ({ groove::patternId ("seqHit", to), (float) groove::maskOf (k.on, false) }); v.push_back ({ groove::patternId ("seqAcc", to), (float) groove::maskOf (k.on, true) });
        v.push_back ({ groove::patternId ("seqSlide", to), 0.0f });
        for (int i = 0; i < groove::numSteps; ++i) v.push_back ({ groove::trackId ("seqNote", i, to), (float) k.roots[(size_t) to][i < k.split ? 0 : 1] });
    }
    for (const auto& [id, x] : Values { { "seqLen", 16.0f }, { "seqRate", 0.0f }, { "seqGate", k.gate }, { "seqChord", (float) k.mode }, { "grooveChain", 3.0f } }) v.push_back ({ id, x });
    setGroove (v);
}

void NeonForgeProcessor::drop()
{
    for (auto id : { "liveFilter", "liveBuild", "liveRise", "liveRepeat", "liveStop" })
        if (auto* rp = apvts.getParameter (id)) { rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->getDefaultValue()); rp->endChangeGesture(); }
}

//==============================================================================
// Mit einer Abfolge enthaelt die Datei alle ihre Takte, sonst das ausgewaehlte Pattern
juce::File NeonForgeProcessor::exportBeat (const juce::File& file) const
{
    std::vector<groove::NoteEvent> notes; const double swing = p ("grooveSwing");
    const int bars = juce::jmax (1, (int) std::strlen (groove::chains()[(size_t) (int) p ("grooveChain")].order));
    for (int step = 0; step < bars * groove::numSteps; ++step)
    {
        const auto& now = patternOf (step * groove::stepBeats); const double at = groove::onsetOf (step, swing) * groove::stepBeats, next = groove::onsetOf (step + 1, swing) * groove::stepBeats;
        for (int t = 0; t < groove::numTracks; ++t)
        {
            const int state = groove::stateOf ((int) now.hit[(size_t) t]->load(), (int) now.acc[(size_t) t]->load(), step % groove::numSteps), note = drum::firstNote + groove::tracks()[(size_t) t].pad;
            if (state == groove::stepOff || grooveParams.level[(size_t) t]->load() < 0.01f || grooveParams.mute[(size_t) t]->load() > 0.5f) continue;
            const bool roll = state == groove::stepRoll;
            notes.push_back ({ at, roll ? 0.06 : 0.12, note, state == groove::stepAccent ? 1.0f : 0.68f });
            if (roll) notes.push_back ({ (at + next) * 0.5, 0.06, note, 0.8f });
        }
    }
    return groove::writeMidi (file, "NeonForge Beat", notes, 4.0 * bars, currentBpm.load());
}

juce::File NeonForgeProcessor::exportLine (const juce::File& file) const
{
    const int length = juce::jlimit (1, groove::numSteps, (int) p ("seqLen")), chord = (int) p ("seqChord"), bars = (int) std::strlen (groove::chains()[(size_t) (int) p ("grooveChain")].order);
    const double beats = groove::seqBeats[juce::jlimit (0, (int) std::size (groove::seqBeats) - 1, (int) p ("seqRate"))], swing = p ("grooveSwing"), gate = p ("seqGate");
    const int steps = bars == 0 ? length : juce::roundToInt (4.0 * bars / beats);
    std::vector<groove::NoteEvent> notes; bool tied = false; std::array<int, 6> last {}; int lastCount = 0;
    for (int step = 0; step < steps; ++step)
    {
        const int s = step % length, after = (step + 1) % length;
        const auto &now = patternOf (step * beats), &then = patternOf ((step + 1) * beats);
        const int hits = (int) now.seqHit->load(), accents = (int) now.seqAcc->load(), slides = (int) now.seqSlide->load();
        if ((hits >> s & 1) == 0) { tied = false; continue; }
        const int semi = (int) now.note[(size_t) s]->load();
        std::array<int, 6> tones {}; int count = 1;
        if (chord > 0) count = groove::chordNotes ((int) p ("seqRoot"), semi, chord, tones); else tones[0] = juce::jlimit (0, 127, (int) p ("seqRoot") + semi);
        const double at = groove::onsetOf (step, swing) * beats, whole = groove::onsetOf (step + 1, swing) * beats - at;
        const bool next = step + 1 < steps && ((int) then.seqHit->load() >> after & 1) != 0 && ((int) then.seqSlide->load() >> after & 1) != 0;
        const double len = next ? whole + (chord > 0 ? 0.0 : 0.02) : whole * gate;      // Slide: der Ton ragt etwas in den naechsten
        if (tied && (slides >> s & 1) != 0 && count == lastCount && tones == last)
            for (int k = 0; k < count; ++k) { auto& e = notes[notes.size() - 1 - (size_t) k]; e.length = at + len - e.beat; }
        else for (int k = 0; k < count; ++k) notes.push_back ({ at, len, tones[(size_t) k], (accents >> s & 1) != 0 ? 1.0f : 0.72f });
        tied = next; last = tones; lastCount = count;
    }
    return groove::writeMidi (file, "NeonForge Line", notes, beats * steps, currentBpm.load());
}

//==============================================================================
void NeonForgeProcessor::processFx (juce::AudioBuffer<float>& buffer, double bpm, double ppqStart, bool playing)
{
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);

    // --- Distortion (asymmetric tanh waveshaper)
    const float drive = p ("distDrive"), dMix = p ("distMix");
    if (dMix > 0.001f)
    {
        const float g = 1.0f + drive * 25.0f;
        const float norm = 1.0f / std::tanh (g);
        juce::dsp::AudioBlock<float> base (buffer);
        auto up = distOs->processSamplesUp (base);
        for (size_t c = 0; c < 2; ++c)
        {
            auto* ch = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                const float x = ch[i];
                const float y = std::tanh (g * x + 0.1f * drive * x * x) * norm;
                ch[i] = x + dMix * (y - x);
            }
        }
        distOs->processSamplesDown (base);
        const float r = 1.0f - 60.0f / (float) sr;             // die unsymmetrische Kennlinie erzeugt Gleichanteil
        for (int c = 0; c < 2; ++c)
        {
            auto* ch = c == 0 ? L : R;
            for (int i = 0; i < n; ++i) { const float y = ch[i] - dcX[c] + r * dcY[c]; dcX[c] = ch[i]; dcY[c] = y; ch[i] = y; }
        }
    }

    // --- Chorus
    const float cMix = p ("chorusMix");
    if (cMix > 0.001f)
    {
        if (! chorusRan) chorus.reset();
        chorus.process (L, R, n, p ("choRate"), p ("choDepth"), cMix);
    }
    chorusRan = cMix > 0.001f;

    fxExtra.processInserts (buffer, fxSettings);      // crusher, phaser, EQ
    soundFx.process (L, R, n, soundSettings, songPpq, blockBeatsPerSample, songRuns);      // Seite SOUND: Filter 2, Grit, Flanger ...
    tape.process (L, R, n, p ("tapeAge"), p ("tapeWow"), p ("tapeNoise"));

    // --- Ping-pong delay (tempo synced)
    dlyFbSmooth.setTargetValue (p ("dlyFb")); dlyMixSmooth.setTargetValue (p ("dlyMix"));
    const float dlyHpK = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 140.0f / (float) sr);
    const int dlySize = delayBuffer.getNumSamples();
    delaySamplesSmoothed.setTargetValue ((float) juce::jlimit (1.0, (double) dlySize - 4,
                                         60.0 / bpm * delayBeats[(int) p ("dlyTime")] * sr));
    auto* dL = delayBuffer.getWritePointer (0);
    auto* dR = delayBuffer.getWritePointer (1);

    const float dlyTone = p ("dlyTone");
    const float dlyK = dlyTone >= 0.999f ? 1.0f
                     : 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 400.0f * std::pow (40.0f, dlyTone) / (float) sr);

    for (int i = 0; i < n; ++i)
    {
        const float d = delaySamplesSmoothed.getNextValue();
        float readPos = (float) delayWritePos - d;
        if (readPos < 0.0f) readPos += (float) dlySize;
        const int i0 = juce::jmin ((int) readPos, dlySize - 1);
        const int i1 = (i0 + 1) % dlySize;
        const float frac = readPos - (float) i0;
        const float rawL = dL[i0] + frac * (dL[i1] - dL[i0]);
        const float rawR = dR[i0] + frac * (dR[i1] - dR[i0]);
        const float outL = dlyLpL += (rawL - dlyLpL) * dlyK;
        const float outR = dlyLpR += (rawR - dlyLpR) * dlyK;

        const float in = (L[i] + R[i]) * 0.5f, fb = dlyFbSmooth.getNextValue(), dlyMix = dlyMixSmooth.getNextValue();
        dlyHp[0] += (outL - dlyHp[0]) * dlyHpK; dlyHp[1] += (outR - dlyHp[1]) * dlyHpK;   // Wiederholungen ohne Bass-Matsch
        dL[delayWritePos] = in + (outR - dlyHp[1]) * fb;
        dR[delayWritePos] = (outL - dlyHp[0]) * fb;
        delayWritePos = (delayWritePos + 1) % dlySize;

        L[i] += outL * dlyMix;
        R[i] += outR * dlyMix;
    }

    // --- Reverb
    const float rMix = p ("revMix");
    const bool useHall = rMix > 0.001f && p ("revMode") > 0.5f, usePlate = rMix > 0.001f && ! useHall;
    if (useHall && ! hallRan) hall.reset();              // sonst kaeme die Hallfahne von vorhin noch einmal
    if (usePlate && ! plateRan) plate.reset();
    hallRan = useHall; plateRan = usePlate;
    if (useHall)
    {
        hall.process (L, R, n, p ("revSize"), rMix);
    }
    else if (usePlate)
    {
        plate.process (L, R, n, p ("revSize"), p ("revDamp"), rMix);
    }

    // --- Trance gate (16 steps, tempo synced)
    const double ppqPerSample = bpm / 60.0 / sr;
    double ppq = playing ? ppqStart : internalPpq;
    const double blockBeat = ppq;
    internalPpq = ppq + ppqPerSample * n;

    if (p ("gateOn") > 0.5f)
    {
        const double stepLen = gateBeats[(int) p ("gateRate")];
        const float depth = p ("gateDepth"), len = p ("gateLen");
        const float smoothMs = 1.0f + p ("gateSmooth") * 40.0f;
        const float coeff = std::exp (-1.0f / (smoothMs * 0.001f * (float) sr));
        bool steps[16];
        for (int s = 0; s < 16; ++s)
            steps[s] = gateSteps[(size_t) s]->load() > 0.5f;

        int step = 0;
        for (int i = 0; i < n; ++i)
        {
            const double pos = ppq / stepLen;
            step = (int) std::fmod (std::floor (pos), 16.0);
            const double within = pos - std::floor (pos);
            const bool open = steps[step] && within < len;
            const float target = open ? 1.0f : 1.0f - depth;
            gateGain = target + coeff * (gateGain - target);
            L[i] *= gateGain;
            R[i] *= gateGain;
            ppq += ppqPerSample;
        }
        currentGateStep.store (step);
    }
    else
    {
        gateGain = 1.0f;
        currentGateStep.store (-1);
    }

    fxExtra.processOutput (buffer, fxSettings);        // compressor, stereo width
    processPump (L, R, n, blockBeat, ppqPerSample);

    // Der Plattenhall gibt das Direktsignal doppelt so laut aus. Ohne Hall und mit Concert Hall gleicht das hier aus, sonst
    // wuerde der Klang halb so laut, sobald man REVERB ganz zudreht oder die Hallart wechselt.
    levelMatch.setTargetValue (usePlate ? 1.0f : juce::Decibels::decibelsToGain (plateDryDb));
    if (levelMatch.isSmoothing() || ! usePlate)
        for (int i = 0; i < n; ++i) { const float g = levelMatch.getNextValue(); L[i] *= g; R[i] *= g; }
    masterOut (buffer);
}

//==============================================================================
void NeonForgeProcessor::masterOut (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    // --- Master, Limiter, Oszilloskop
    masterSmooth.setTargetValue (juce::Decibels::decibelsToGain (p ("master")));
    for (int i = 0; i < n; ++i) { const float gain = masterSmooth.getNextValue(); L[i] *= gain; R[i] *= gain; }
    if (beatSounds)                                    // der Beat hat seine eigene Lautstaerke: Presets wechseln, ohne dass er springt
    {
        const auto *bL = beatBuffer.getReadPointer (0), *bR = beatBuffer.getReadPointer (1);
        for (int i = 0; i < n; ++i) { const float g = beatGain.getNextValue(); L[i] += bL[i] * g; R[i] += bR[i] * g; }
    }
    performer.process (L, R, n, liveSettings, songPpq, blockBeatsPerSample, clockOn);      // Seite LIVE: Synth und Beat zusammen
    limiter.process (L, R, n);
    int wp = scopeWritePos.load();
    float peak = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        scopeData[(size_t) wp] = (L[i] + R[i]) * 0.5f;
        wp = (wp + 1) % scopeSize;
        peak = juce::jmax (peak, std::abs (L[i]), std::abs (R[i]));
    }

    scopeWritePos.store (wp);
    outputLevel.store (juce::jmax (peak, outputLevel.load() * std::exp (-(float) n / (0.066f * (float) sr))));      // faellt bei jeder Puffergroesse gleich schnell
}

//==============================================================================
bool NeonForgeProcessor::monoActive() const
{
    // die Linie des Sequencers ist einstimmig, damit Slides gleiten
    if (drumsOn() || seqMode == 2) return false;
    return (seqMode == 1 || (p ("voiceMode") > 0.5f && p ("arpOn") < 0.5f)) && p ("chordMode") < 0.5f;
}

// Mono / Legato: a key pressed while another is held moves the sounding voice to the new
// note (with glide) instead of starting a new one; releasing it returns to the
// last key still held (trills), the voice is released only when no key is down.
void NeonForgeProcessor::renderMono (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const bool retrigger = p ("voiceMode") < 1.5f && p ("seqOn") < 0.5f;
    juce::MidiBuffer pass;
    int pos = 0;
    const int n = buffer.getNumSamples();

    auto findVoice = [this]() -> SynthVoice*
    {
        for (int i = 0; i < synth.getNumVoices(); ++i)
            if (auto* v = dynamic_cast<SynthVoice*> (synth.getVoice (i)))
                if (v->getCurrentlyPlayingNote() == legatoBase)
                    return v;
        return nullptr;
    };
    auto renderTo = [&] (int s)
    {
        if (s > pos) { synth.renderNextBlock (buffer, pass, pos, s - pos); pos = s; }
    };

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int s = juce::jlimit (0, n, meta.samplePosition);

        if (msg.isNoteOn())
        {
            const int note = msg.getNoteNumber();
            legatoHeld.removeFirstMatchingValue (note);

            SynthVoice* v = nullptr;
            if (! legatoHeld.isEmpty() && legatoBase >= 0)
            {
                renderTo (s);
                v = findVoice();
            }

            if (v != nullptr)
                v->changeNote (note, msg.getFloatVelocity(), retrigger);
            else
            {
                if (legatoBase >= 0) pass.addEvent (juce::MidiMessage::noteOff (1, legatoBase), s);
                pass.addEvent (msg, s);
                legatoBase = note;
            }
            legatoHeld.add (note);
            legatoCurrent = note;
            legatoVel = msg.getFloatVelocity();
        }
        else if (msg.isNoteOff())
        {
            const int note = msg.getNoteNumber();
            legatoHeld.removeFirstMatchingValue (note);
            if (note != legatoCurrent)
                continue;                                   // a key that is not sounding

            if (! legatoHeld.isEmpty())
            {
                renderTo (s);
                if (auto* v = findVoice())
                {
                    legatoCurrent = legatoHeld.getLast();
                    v->changeNote (legatoCurrent, legatoVel, false);
                    continue;
                }
                legatoHeld.clearQuick();
            }
            if (legatoBase >= 0)
                pass.addEvent (juce::MidiMessage::noteOff (1, legatoBase), s);
            legatoBase = legatoCurrent = -1;
        }
        else
        {
            if (msg.isAllNotesOff() || msg.isAllSoundOff()) { legatoHeld.clearQuick(); legatoBase = legatoCurrent = -1; }
            pass.addEvent (msg, s);
        }
    }

    renderTo (n);
}

//==============================================================================
void NeonForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    double bpm = p ("tempo"), ppq = 0.0;               // tempo knob applies without a host
    bool playing = false, hosted = false;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())         bpm = juce::jlimit (20.0, 400.0, *b);
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
            hosted = ! isStandalone();
        }
    currentBpm.store (bpm, std::memory_order_relaxed);

    // Gemeinsamer Takt fuer Beat, Sequencer, Pump und Gate: der Song der DAW, in der App ohne DAW ein eigener
    const bool beatOn = p ("beatOn") > 0.5f, seqOn = p ("seqOn") > 0.5f, seqAlways = p ("seqPlay") > 0.5f, clockRuns = playing || ! hosted;
    if (! playing && ((beatOn && ! beatWasOn) || (seqOn && seqAlways && ! seqWasOn && ! beatOn))) internalPpq = 0.0;      // Druck auf PLAY beginnt bei der Eins
    const double beat = playing ? ppq : internalPpq, beatsPerSample = bpm / 60.0 / sr;
    beatWasOn = beatOn;
    blockBeatsPerSample = beatsPerSample; clockOn = clockRuns;
    songPpq = beat; songRuns = playing || (beatOn && clockRuns);

    updateParams (bpm);
    processBeat (buffer.getNumSamples(), beat, beatsPerSample, beatOn && clockRuns);
    if (isStandalone())
        midiCollector.removeNextBlockOfMessages (midi, buffer.getNumSamples());
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isController() && msg.getControllerNumber() == 1) params.modWheel = (float) msg.getControllerValue() / 127.0f;
        else if (msg.isChannelPressure())                         params.pressure = (float) msg.getChannelPressureValue() / 127.0f;
    }

    processPreview (midi, buffer.getNumSamples(), playing || isNonRealtime());
    if (const int mode = ! seqOn ? 0 : p ("seqChord") > 0.5f ? 2 : 1; mode != seqMode)
    {
        seqRelease (midi, 0); if (seqOn != seqWasOn) seqClock.stop();
        seqMode = mode;
        std::fill (std::begin (chordCount), std::end (chordCount), 0); chordHeld = 0;
        legatoHeld.clearQuick(); legatoBase = legatoCurrent = -1;
        synth.allNotesOff (0, true);
        seqWasOn = seqOn;
        currentSeqStep.store (-1);
    }
    processSeq (midi, buffer.getNumSamples(), beat, beatsPerSample, clockRuns && (playing || beatOn || seqAlways));
    processChord (midi);
    if (arpSwitch (midi, buffer.getNumSamples(), bpm))
        synth.allNotesOff (0, true);     // avoid hanging notes when switching the arp on
    tapNotes (midi, buffer.getNumSamples());

    const bool legato = monoActive();
    if (legatoWasOn && ! legato)
    {
        if (legatoBase >= 0) midi.addEvent (juce::MidiMessage::noteOff (1, legatoBase), 0);
        legatoHeld.clearQuick(); legatoBase = legatoCurrent = -1;
    }
    legatoWasOn = legato;

    renderSynth (buffer, midi, legato);

    processFx (buffer, bpm, ppq, playing);
}

//==============================================================================
int NeonForgeProcessor::getNumPrograms()
{
    return (int) getFactoryPresets().size();
}

const juce::String NeonForgeProcessor::getProgramName (int index)
{
    const auto& ps = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) ps.size()))
        return {};
    return juce::String (ps[(size_t) index].category) + " - " + juce::String::fromUTF8 (ps[(size_t) index].name);
}

void NeonForgeProcessor::setCurrentProgram (int index)
{
    const auto& ps = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) ps.size()))
        return;

    currentProgram = index;
    userPresetName.clear();
    const auto& preset = ps[(size_t) index];
    auto put = [this] (const char* id, float v) { if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (v)); };

    // reset everything to defaults first
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (! groove::keepsOnPresetChange (rp->paramID)) rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& [id, value] : preset.values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));

    // Presets ohne eigene Matrix reagieren trotzdem auf Aftertouch, Mod-Rad und zwei Macros (in Ruhe unveraendert)
    if (std::none_of (preset.values.begin(), preset.values.end(), [] (const auto& v) { return juce::String (v.first) == "m1Src"; }))
    {
        put ("m1Src", mod::sPressure); put ("m1Dst", mod::dCutoff); put ("m1Amt", 0.25f);
        put ("m2Src", mod::sWheel);    put ("m2Dst", mod::dCutoff); put ("m2Amt", 0.15f);
        put ("m3Src", mod::sMacro1);   put ("m3Dst", mod::dCutoff); put ("m3Amt", 0.5f);
        put ("m4Src", mod::sMacro2);   put ("m4Dst", mod::dDetune); put ("m4Amt", 0.5f);
        put ("drift", 0.18f);           // leicht lebendige Stimmung wie bei analogen Oszillatoren
    }

    if (auto* master = apvts.getParameter ("master"))
        master->setValueNotifyingHost (master->convertTo0to1 (master->convertFrom0to1 (master->getDefaultValue()) + presetTrimDb (index)));

    const juce::String gate (preset.gate);
    if (gate.length() == 16)
        for (int i = 0; i < 16; ++i)
            if (auto* rp = apvts.getParameter ("gateStep" + juce::String (i)))
                rp->setValueNotifyingHost (gate[i] == 'x' ? 1.0f : 0.0f);

    matchLevel();                       // die Pegel der Werks-Presets sind ohne den Ausgleich gemessen
}

// ohne Plattenhall ist der Klang jetzt um plateDryDb lauter (siehe processFx): MASTER nimmt genau das zurueck
void NeonForgeProcessor::matchLevel()
{
    if (p ("revMix") > 0.001f && p ("revMode") < 0.5f) return;
    if (auto* master = apvts.getParameter ("master"))
        master->setValueNotifyingHost (master->convertTo0to1 (p ("master") - plateDryDb));
}

//==============================================================================
juce::ValueTree NeonForgeProcessor::fullState()
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("userPreset", userPresetName, nullptr);
    state.setProperty ("pureSynth", true, nullptr);
    state.setProperty ("dynamics", true, nullptr);
    state.setProperty ("levelMatch", true, nullptr);
    return state;
}

void NeonForgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = fullState().createXml())
        copyXmlToBinary (*xml, destData);
}

juce::File NeonForgeProcessor::userPresetFile (const juce::String& name) const { return dataFolder.getChildFile ("Presets").getChildFile (name + ".neonforge"); }

juce::String NeonForgeProcessor::displayName()
{
    return userPresetName.isNotEmpty() ? userPresetName : juce::String::fromUTF8 (getFactoryPresets()[(size_t) currentProgram].name);
}

juce::Array<juce::File> NeonForgeProcessor::userPresets() const
{
    auto files = dataFolder.getChildFile ("Presets").findChildFiles (juce::File::findFiles, false, "*.neonforge");
    files.sort();
    return files;
}

bool NeonForgeProcessor::saveUserPreset (const juce::String& name)
{
    const auto file = userPresetFile (name);
    if (file.getParentDirectory().createDirectory().failed()) return false;
    auto state = fullState();
    state.setProperty ("userPreset", name, nullptr);
    auto xml = state.createXml();
    if (xml == nullptr || ! xml->writeTo (file)) return false;
    userPresetName = name;
    return true;
}

void NeonForgeProcessor::loadUserPreset (const juce::File& file)
{
    if (auto xml = juce::parseXML (file))
        if (xml->hasTagName (apvts.state.getType()))
        {
            // Beat, Linie und Pump laufen weiter, ausser das Preset bringt selbst welche mit
            std::vector<std::pair<juce::RangedAudioParameter*, float>> before;
            for (auto* par : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par); rp != nullptr && groove::keepsOnPresetChange (rp->paramID)) before.push_back ({ rp, rp->getValue() });
            applyState (juce::ValueTree::fromXml (*xml));
            const bool beat = p ("beatOn") > 0.5f, drums = beat || p ("drumKit") > 0.5f, seq = p ("seqOn") > 0.5f, pump = p ("pumpAmt") > 0.001f;
            for (auto [rp, v] : before)
                if (rp->paramID.startsWith ("live") || ! (rp->paramID.startsWith ("seq") ? seq : rp->paramID.startsWith ("pump") ? pump : rp->paramID.startsWith ("pad") ? drums : beat)) rp->setValueNotifyingHost (v);
            userPresetName = file.getFileNameWithoutExtension();
        }
}

juce::StringArray NeonForgeProcessor::loadFavourites() const
{
    juce::StringArray a; a.addLines (dataFolder.getChildFile ("Favoriten.txt").loadFileAsString());
    a.removeEmptyStrings();
    return a;
}

void NeonForgeProcessor::saveFavourites (const juce::StringArray& list) const
{
    if (dataFolder.createDirectory().wasOk())
        dataFolder.getChildFile ("Favoriten.txt").replaceWithText (list.joinIntoString ("\n"));
}

void NeonForgeProcessor::pushTo (std::vector<juce::ValueTree>& stack, juce::ValueTree state)
{
    stack.push_back (std::move (state));
    if (stack.size() > 60) stack.erase (stack.begin());
}

void NeonForgeProcessor::pushUndo()
{
    pushTo (undoStack, fullState());
    redoStack.clear(); lastGesture = -1;
}

void NeonForgeProcessor::undo()
{
    if (undoStack.empty()) return;
    pushTo (redoStack, fullState());
    const auto last = undoStack.back(); undoStack.pop_back(); lastGesture = -1;
    applyState (last);
}

void NeonForgeProcessor::redo()
{
    if (redoStack.empty()) return;
    pushTo (undoStack, fullState());
    const auto next = redoStack.back(); redoStack.pop_back(); lastGesture = -1;
    applyState (next);
}

void NeonForgeProcessor::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index)
{
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (getParameters()[index]); rp != nullptr && rp->paramID.startsWith ("live")) return;      // Spielgriffe sind keine Schritte
    if (auto* par = getParameters()[index]) gestures.push_back ({ index, par->getValue(), fullState() });
}

void NeonForgeProcessor::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index)
{
    const auto it = std::find_if (gestures.begin(), gestures.end(), [index] (const auto& g) { return g.index == index; });
    if (it == gestures.end()) return;
    const auto g = *it; gestures.erase (it);
    if (juce::exactlyEqual (getParameters()[index]->getValue(), g.before)) return;        // nur angeklickt, nichts geaendert

    const auto now = juce::Time::getMillisecondCounter();       // Mausrad: viele kleine Schritte sind ein Schritt zurueck
    const bool same = index == lastGesture && now - lastGestureAt < 600 && ! undoStack.empty();
    lastGesture = index; lastGestureAt = now;
    redoStack.clear();
    if (! same) pushTo (undoStack, g.state);
}

//==============================================================================
namespace
{
    struct PreviewNote { float at, len; int note; float vel; };
    const std::vector<PreviewNote>& previewPhrase_ (int i)
    {
        static const std::vector<PreviewNote> phrases[] {
            {},
            { { 0, .28f, 69, .8f }, { .3f, .28f, 72, .75f }, { .6f, .28f, 76, .85f }, { .9f, .9f, 74, .95f } },                       // Melodie
            { { 0, .26f, 33, .85f }, { .3f, .12f, 33, .6f }, { .45f, .26f, 45, .95f }, { .75f, .26f, 36, .8f }, { 1.05f, .7f, 33, .9f } },   // Basslauf
            { { 0, 2.4f, 57, .75f }, { 0, 2.4f, 60, .75f }, { 0, 2.4f, 64, .75f }, { 0, 2.4f, 71, .7f } },                             // Flaeche
            { { 0, .3f, 57, .75f }, { .2f, .3f, 64, .7f }, { .4f, .3f, 69, .8f }, { .6f, .3f, 72, .85f }, { .8f, .3f, 76, .9f }, { 1.0f, .8f, 81, .95f } },  // gebrochener Akkord
            { { 0, .35f, 57, .7f }, { 0, .35f, 60, .7f }, { 0, .35f, 64, .7f }, { .45f, .35f, 53, .8f }, { .45f, .35f, 60, .8f }, { .45f, .35f, 65, .8f }, { .9f, 1.0f, 55, .9f }, { .9f, 1.0f, 59, .9f }, { .9f, 1.0f, 67, .9f } },   // Akkorde
            { { 0, 2.0f, 57, .85f }, { 0, 2.0f, 60, .85f }, { 0, 2.0f, 64, .85f } },                                                  // gehalten fuer Arp und Gate
            { { 0, 1.8f, 60, .9f } },                                                                                                  // ein Ton
            { { 0, 1.8f, 33, .9f } },                                                                                                  // ein tiefer Ton
            { { 0, .1f, 36, .95f }, { .24f, .1f, 46, .7f }, { .48f, .1f, 36, .9f }, { .48f, .1f, 39, .85f }, { .6f, .1f, 42, .5f }, { .72f, .1f, 46, .75f }, { .96f, .1f, 36, .95f }, { 1.08f, .1f, 56, .6f }, { 1.2f, .1f, 46, .7f },
              { 1.32f, .1f, 37, .7f }, { 1.44f, .1f, 36, .9f }, { 1.44f, .1f, 38, .9f }, { 1.56f, .1f, 42, .5f }, { 1.68f, .1f, 46, .75f }, { 1.8f, .1f, 47, .8f }, { 1.92f, .1f, 36, 1.f }, { 1.92f, .1f, 49, .7f } },   // ein Takt House mit dem ganzen Kit
            { { 0, .1f, 60, .85f }, { .48f, .1f, 60, .6f }, { .72f, .1f, 60, .75f }, { .96f, .1f, 60, 1.f } } };                        // einzelner Drum-Klang
        return phrases[juce::jlimit (0, 10, i)];
    }
}

void NeonForgeProcessor::requestPreview()
{
    if (! previewOn || (p ("arpLatch") > 0.5f && p ("seqOn") < 0.5f) || (p ("seqOn") > 0.5f && p ("seqPlay") > 0.5f)) { previewRequest = -1; return; }      // mit Latch wuerde der Arp nie aufhoeren
    const juce::String cat (getFactoryPresets()[(size_t) currentProgram].category);
    const bool bass = presetIsBass (currentProgram), low = juce::String (getFactoryPresets()[(size_t) currentProgram].name).contains ("Bass");
    const juce::String title (getFactoryPresets()[(size_t) currentProgram].name);
    int phrase = cat == "Lead" || title.contains ("Lead") ? 1 : bass ? 2 : cat == "Pad" || title.endsWith ("Pad") ? 3 : cat == "Keys" || cat == "Piano" || title.endsWith ("Keys") ? 5 : cat == "FX" || title.endsWith ("Riser") ? 7 : 4;
    if (p ("arpOn") > 0.5f || p ("gateOn") > 0.5f) phrase = 6;
    if (phrase == 6 && (p ("chordMode") > 0.5f || low)) phrase = low ? 8 : 7;       // Akkord-Taste: ein Ton genuegt
    if (phrase != 6 && phrase != 7 && drumsOn()) phrase = p ("drumSolo") > 0.5f ? 10 : 9;
    if (phrase == 6 && drumsOn()) phrase = 7;
    if (p ("seqOn") > 0.5f) phrase = 8;                                             // der Sequencer spielt seine Linie zu einem gehaltenen Ton
    previewRequest = phrase;
}

void NeonForgeProcessor::processPreview (juce::MidiBuffer& midi, int n, bool hostPlaying)
{
    auto silence = [&]
    {
        if (previewSounding != 0)
            for (const auto& q : previewPhrase_ (previewPhrase))
                if (previewSounding & (juce::uint64 (1) << (&q - previewPhrase_ (previewPhrase).data())))
                    midi.addEvent (juce::MidiMessage::noteOff (1, q.note), 0);
        previewSounding = 0; previewPhrase = 0;
    };

    bool userPlays = hostPlaying;                      // wer selbst spielt oder den Song laufen hat, wird nicht gestoert
    for (const auto meta : midi) userPlays = userPlays || meta.getMessage().isNoteOn();

    if (const int r = previewRequest.exchange (0); r != 0)
    {
        silence();
        if (r > 0) { previewPhrase = r; previewPos = -(juce::int64) (0.08 * sr); }   // erst den alten Klang loslassen
    }
    if (previewPhrase == 0) return;
    if (userPlays) { silence(); return; }

    const auto& notes = previewPhrase_ (previewPhrase);
    bool pending = false;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto on = (juce::int64) (notes[i].at * sr), off = (juce::int64) ((notes[i].at + notes[i].len) * sr);
        const auto bit = juce::uint64 (1) << i;
        if (on >= previewPos && on < previewPos + n) { midi.addEvent (juce::MidiMessage::noteOn (1, notes[i].note, notes[i].vel), (int) (on - previewPos)); previewSounding |= bit; }
        if (off >= previewPos && off < previewPos + n) { midi.addEvent (juce::MidiMessage::noteOff (1, notes[i].note), (int) (off - previewPos)); previewSounding &= ~bit; }
        pending = pending || off >= previewPos + n;
    }
    previewPos += n;
    if (! pending) previewPhrase = 0;
}

void NeonForgeProcessor::loadPreviewSetting() { previewOn = ! dataFolder.getChildFile ("Hoerprobe-aus.txt").existsAsFile(); }

void NeonForgeProcessor::setPreviewOn (bool on)
{
    previewOn = on;
    if (! on) previewRequest = -1;
    const auto flag = dataFolder.getChildFile ("Hoerprobe-aus.txt");
    if (on) flag.deleteFile(); else if (dataFolder.createDirectory().wasOk()) flag.create();
}

float NeonForgeProcessor::loadUiScale() const
{
    const float v = dataFolder.getChildFile ("Fenstergroesse.txt").loadFileAsString().getFloatValue();
    return v >= 0.4f && v <= 4.0f ? v : 1.0f;
}

void NeonForgeProcessor::saveUiScale (float scale) const
{
    if (dataFolder.createDirectory().wasOk()) dataFolder.getChildFile ("Fenstergroesse.txt").replaceWithText (juce::String (scale, 3));
}

// Variation des aktuellen Klangs: Klangfarbe und Bewegung aendern sich, Tonhoehe, Lautstaerke und Rhythmus bleiben.
void NeonForgeProcessor::randomise()
{
    pushUndo();
    auto& r = random2;
    auto nudge = [&] (const char* id, float amount)
    {
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, rp->getValue() + (r.nextFloat() + r.nextFloat() - 1.0f) * amount));
    };
    for (auto id : { "osc1Pos", "osc2Pos" }) nudge (id, 0.6f);
    for (auto id : { "fltCutoff", "fltEnv", "osc1Detune", "osc2Detune", "osc2Level", "pulseW", "modD", "lfo2Rate" }) nudge (id, 0.25f);
    if (p ("lfoPitch") < 0.02f) nudge ("lfoRate", 0.25f);          // Vibrato behaelt sein Tempo
    for (auto id : { "fltReso", "fltDrive", "fltD", "fltS", "chorusMix", "phsMix", "dlyMix", "revMix", "revSize" }) nudge (id, 0.16f);
    for (auto id : { "ampD", "ampR" }) nudge (id, 0.08f);
    if (drumsOn()) { nudge ("drumTune", 0.12f); for (auto id : { "drumDecay", "drumPunch", "drumTone", "drumCrunch" }) nudge (id, 0.3f); }
    if (r.nextInt (4) == 0)
        for (auto id : { "osc1Wave", "osc2Wave" })
            if (r.nextBool()) if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 ((float) r.nextInt (waveNames.size())));
    for (int i = 1; i <= mod::slots; ++i)
    {
        const auto m = "m" + juce::String (i);
        const int dst = (int) apvts.getRawParameterValue (m + "Dst")->load();
        if (dst != mod::dPitch && dst != mod::dPitchB && apvts.getRawParameterValue (m + "Src")->load() > 0.5f)
            nudge ((m + "Amt").toRawUTF8(), 0.2f);
    }
    if (auto* rp = apvts.getParameter ("fltCutoff"))               // nie ganz zu
        rp->setValueNotifyingHost (juce::jmax (rp->convertTo0to1 (220.0f), rp->getValue()));
}

void NeonForgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            applyState (juce::ValueTree::fromXml (*xml));
}

void NeonForgeProcessor::applyState (juce::ValueTree state)
{
        {
            state = state.createCopy();
            currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("program", 0));
            if (! state.hasProperty ("pureSynth"))
            {
                // Projekt aus der Fassung mit Orchester: alte Preset-Nummer umrechnen, frueheren Instrumentenklang durch Init Saw ersetzen
                static constexpr int kept[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 63, 64, 65, 66, 100, 101, 102, 109, 110, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 135, 136, 137, 138 };
                const int before = state.getProperty ("program", 0);
                const auto* hit = std::find (std::begin (kept), std::end (kept), before);
                if (hit == std::end (kept)) { setCurrentProgram (0); return; }
                currentProgram = (int) (hit - kept);
            }
            // was das alte Projekt noch nicht kannte, steht auf neutral, damit es klingt wie zuvor
            for (auto* par : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par)) rp->setValueNotifyingHost (rp->getDefaultValue());
            apvts.replaceState (state);
            userPresetName = state.getProperty ("userPreset", "").toString();
            if (! state.hasProperty ("dynamics"))
                for (auto [id, v] : { std::pair<const char*, float> { "velAmp", 0.35f }, { "velCut", 0.0f } })
                    if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (v));
            for (auto id : { "liveRise", "liveRepeat", "liveStop" })                        // gehaltene Griffe gehoeren nicht ins Projekt
                if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (0.0f);
            if (! state.hasProperty ("levelMatch")) matchLevel();       // Projekt aus 1.0.0: klingt so laut wie zuvor
        }
}

juce::AudioProcessorEditor* NeonForgeProcessor::createEditor()
{
    return new NeonForgeEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NeonForgeProcessor();
}
