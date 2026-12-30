#pragma once

#include "SynthVoice.h"
#include "DrumEngine.h"

// Alle zusaetzlichen Parameter. Die Standardwerte lassen den bisherigen Klang unveraendert.
namespace extra
{
inline void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using namespace juce;
    auto F = [&] (const char* id, const char* name, NormalisableRange<float> r, float def)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def)); };
    const NormalisableRange<float> unit { 0.0f, 1.0f };

    F ("oscFm",    "Osc FM B>A",      unit, 0.0f);
    F ("oscRing",  "Osc Ring Mod",    unit, 0.0f);
    F ("pulseW",   "Pulse Width",     { 0.05f, 0.95f }, 0.5f);
    F ("lfoPwm",   "LFO > Pulse W",   unit, 0.0f);
    F ("pitchEnv", "Pitch Env",       { -48.0f, 48.0f }, 0.0f);
    F ("pitchTime","Pitch Env Time",  NormalisableRange<float> (0.005f, 3.0f, 0.0f, 0.35f), 0.1f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lfoWave", 1 }, "LFO Wave",
                                                   StringArray { "Sine", "Triangle", "Saw", "Square", "S&H" }, 0));
    F ("lfoAmp",   "LFO > Volume",    unit, 0.0f);
    F ("wheelVib", "Mod Wheel Vibrato", unit, 0.3f);

    F ("tempo",     "Tempo (Standalone)", NormalisableRange<float> (40.0f, 240.0f, 1.0f), 120.0f);

    F ("crush",     "Bitcrusher",    unit, 0.0f);
    F ("phsMix",    "Phaser Mix",    unit, 0.0f);
    F ("phsRate",   "Phaser Rate",   NormalisableRange<float> (0.05f, 8.0f, 0.0f, 0.4f), 0.5f);
    F ("choRate",   "Chorus Rate",   NormalisableRange<float> (0.05f, 8.0f, 0.0f, 0.4f), 0.6f);
    F ("choDepth",  "Chorus Depth",  unit, 0.35f);
    F ("dlyTone",   "Delay Tone",    unit, 1.0f);
    F ("revDamp",   "Reverb Damping",unit, 0.35f);
    F ("comp",      "Compressor",    unit, 0.0f);
    F ("stWidth",   "Stereo Width",  { 0.0f, 2.0f }, 1.0f);
    F ("eqLow",     "EQ Low",        { -15.0f, 15.0f }, 0.0f);
    F ("eqMid",     "EQ Mid",        { -15.0f, 15.0f }, 0.0f);
    F ("eqHigh",    "EQ High",       { -15.0f, 15.0f }, 0.0f);

    // Poly, Mono (jede Note startet die Huellkurven neu), Legato (gebundene Noten gleiten nur in der Tonhoehe)
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "voiceMode", 1 }, "Voice Mode",
                                                   StringArray { "Poly", "Mono", "Legato" }, 0));

    // ---- Wavetables, LFO 2, Mod-Huellkurve, Dynamik, Macros, Matrix
    auto Ch = [&] (const String& id, const String& name, const StringArray& c)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, 0)); };
    const StringArray sync { "Free", "4 Bars", "2 Bars", "1/1", "1/2", "1/4", "1/8 D", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
    NormalisableRange<float> time (0.001f, 10.0f); time.setSkewForCentre (0.8f);
    F ("osc1Pos",  "Osc A Wave Position", unit, 0.0f);
    F ("osc2Pos",  "Osc B Wave Position", unit, 0.0f);
    Ch ("lfoSync", "LFO 1 Sync", sync);
    F ("lfoFade",  "LFO 1 Fade In", { 0.0f, 5.0f, 0.0f, 0.4f }, 0.0f);
    Ch ("lfo2Wave", "LFO 2 Wave", { "Sine", "Triangle", "Saw", "Square", "S&H" });
    F ("lfo2Rate", "LFO 2 Rate", NormalisableRange<float> (0.05f, 20.0f, 0.0f, 0.4f), 1.0f);
    Ch ("lfo2Sync", "LFO 2 Sync", sync);
    F ("modA", "Mod Env Attack",  time, 0.005f);
    F ("modD", "Mod Env Decay",   time, 0.5f);
    F ("modS", "Mod Env Sustain", unit, 0.0f);
    F ("modR", "Mod Env Release", time, 0.3f);
    F ("velAmp", "Velocity > Volume", unit, 0.6f);
    F ("velCut", "Velocity > Cutoff", unit, 0.3f);
    F ("drift",  "Analog Drift", unit, 0.0f);
    for (int i = 1; i <= 4; ++i)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mac" + String (i), 1 }, "Macro " + String (i), unit, 0.0f));
    for (int i = 1; i <= mod::slots; ++i)
    {
        const String id = "m" + String (i), name = "Matrix " + String (i) + " ";
        Ch (id + "Src", name + "Source", mod::sourceNames());
        Ch (id + "Dst", name + "Target", mod::destNames());
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "Amt", 1 }, name + "Amount", NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    }

    // ---- Drums
    Ch ("drumKit", "Drum Kit", drum::kitNames());
    StringArray solo { "Full Kit" }; solo.addArray (drum::padNames());
    Ch ("drumSolo", "Drum Sound", solo);
    F ("drumTune",   "Drum Tune",   { -12.0f, 12.0f }, 0.0f);
    F ("drumDecay",  "Drum Decay",  unit, 0.5f);
    F ("drumPunch",  "Drum Punch",  unit, 0.5f);
    F ("drumTone",   "Drum Tone",   unit, 0.5f);
    F ("drumCrunch", "Drum Crunch", unit, 0.0f);
    F ("drumLv0", "Drum Level Kick",  unit, 0.8f);
    F ("drumLv1", "Drum Level Snare", unit, 0.8f);
    F ("drumLv2", "Drum Level Hats",  unit, 0.8f);
    F ("drumLv3", "Drum Level Perc",  unit, 0.8f);

    // Arp beginnt mit der Taste (wie bisher) oder rastet bei laufendem Song auf dessen Raster ein
    // (neu nach 1.0.0, darum Versionsnummer 2: so bleibt in Logic die Reihenfolge der alten Regler gleich)
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "arpStart", 2 }, "Arp Start", StringArray { "Start: Key", "Start: Song Grid" }, 0));
}

inline double syncBeats (int choice)
{
    static constexpr double b[] { 0, 16, 8, 4, 2, 1, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return b[juce::jlimit (0, 11, choice)];
}
}
