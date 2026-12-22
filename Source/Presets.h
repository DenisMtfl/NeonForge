#pragma once

#include <vector>
#include <utility>

// Factory presets. Values are given in real parameter units
// (choices = index, bools = 0/1). Anything not listed uses the parameter default.
// gate: 16 characters, 'x' = step on, '.' = step off (empty = all on).
struct FactoryPreset
{
    const char* category;
    const char* name;
    const char* gate;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& getBasePresets()
{
    static const std::vector<FactoryPreset> presets =
    {
        { "Init", "Init Saw", "", {} },

        { "Lead", "Festival Supersaw", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 9 }, { "osc1Detune", 0.45f }, { "osc1Spread", 1.0f }, { "osc1Level", 0.8f },
            { "osc2Wave", 0 }, { "osc2Oct", 1 }, { "osc2Voices", 7 }, { "osc2Detune", 0.4f }, { "osc2Spread", 1.0f }, { "osc2Level", 0.45f },
            { "subLevel", 0.3f }, { "fltCutoff", 9000 }, { "fltReso", 0.1f },
            { "ampA", 0.003f }, { "ampD", 0.4f }, { "ampS", 0.85f }, { "ampR", 0.35f },
            { "chorusMix", 0.25f }, { "dlyTime", 2 }, { "dlyFb", 0.35f }, { "dlyMix", 0.22f },
            { "revSize", 0.75f }, { "revMix", 0.3f } } },

        { "Lead", "Hyper Lead", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 5 }, { "osc1Detune", 0.25f }, { "osc1Spread", 0.7f },
            { "osc2Wave", 1 }, { "osc2Semi", 7 }, { "osc2Voices", 3 }, { "osc2Detune", 0.15f }, { "osc2Level", 0.35f },
            { "fltCutoff", 2500 }, { "fltReso", 0.35f }, { "fltEnv", 0.45f }, { "fltD", 0.5f }, { "fltS", 0.3f },
            { "lfoRate", 5.5f }, { "lfoPitch", 0.15f }, { "glide", 0.08f },
            { "distDrive", 0.3f }, { "distMix", 0.35f }, { "dlyTime", 2 }, { "dlyFb", 0.4f }, { "dlyMix", 0.25f },
            { "revSize", 0.6f }, { "revMix", 0.22f } } },

        { "Lead", "Acid Screamer", "",
          { { "osc1Wave", 1 }, { "osc1Voices", 1 }, { "osc1Level", 0.9f }, { "osc1Oct", -1 },
            { "fltMode", 0 }, { "fltCutoff", 350 }, { "fltReso", 0.82f }, { "fltDrive", 0.6f }, { "fltEnv", 0.7f },
            { "fltD", 0.25f }, { "fltS", 0.1f }, { "ampA", 0.002f }, { "ampS", 1.0f }, { "ampR", 0.1f }, { "glide", 0.1f },
            { "distDrive", 0.55f }, { "distMix", 0.6f }, { "dlyTime", 3 }, { "dlyFb", 0.3f }, { "dlyMix", 0.2f } } },

        { "Pad", "Galaxy Pad", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 7 }, { "osc1Detune", 0.4f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 2 }, { "osc2Oct", 1 }, { "osc2Voices", 5 }, { "osc2Detune", 0.3f }, { "osc2Level", 0.4f }, { "osc2Spread", 1.0f },
            { "fltCutoff", 1800 }, { "fltReso", 0.2f }, { "lfoRate", 0.2f }, { "lfoCut", 0.35f },
            { "ampA", 1.2f }, { "ampD", 1.0f }, { "ampS", 0.9f }, { "ampR", 2.5f },
            { "chorusMix", 0.5f }, { "revSize", 0.9f }, { "revMix", 0.5f } } },

        { "Pad", "Dark Matter", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 5 }, { "osc1Detune", 0.3f }, { "osc1Oct", -1 },
            { "osc2Wave", 1 }, { "osc2Voices", 3 }, { "osc2Level", 0.4f }, { "osc2Semi", -5 },
            { "fltCutoff", 600 }, { "fltReso", 0.5f }, { "lfoRate", 0.12f }, { "lfoCut", 0.6f },
            { "ampA", 2.0f }, { "ampS", 1.0f }, { "ampR", 3.5f }, { "distDrive", 0.2f }, { "distMix", 0.3f },
            { "revSize", 0.95f }, { "revMix", 0.6f } } },

        { "Pad", "Trance Gate Pad", "x.xxx.xx.xx.x.xx",
          { { "osc1Wave", 0 }, { "osc1Voices", 9 }, { "osc1Detune", 0.4f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 0 }, { "osc2Oct", 1 }, { "osc2Voices", 5 }, { "osc2Level", 0.4f },
            { "fltCutoff", 4000 }, { "ampA", 0.3f }, { "ampS", 1.0f }, { "ampR", 1.5f },
            { "gateOn", 1 }, { "gateRate", 1 }, { "gateDepth", 1.0f }, { "gateLen", 0.75f }, { "gateSmooth", 0.2f },
            { "dlyTime", 2 }, { "dlyFb", 0.3f }, { "dlyMix", 0.2f }, { "revSize", 0.8f }, { "revMix", 0.35f } } },

        { "Pluck", "Crystal Pluck", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 5 }, { "osc1Detune", 0.2f }, { "osc1Spread", 0.8f },
            { "osc2Wave", 3 }, { "osc2Oct", 1 }, { "osc2Level", 0.3f },
            { "fltCutoff", 300 }, { "fltReso", 0.25f }, { "fltEnv", 0.8f }, { "fltA", 0.001f }, { "fltD", 0.25f }, { "fltS", 0.0f },
            { "ampA", 0.001f }, { "ampD", 0.5f }, { "ampS", 0.0f }, { "ampR", 0.35f },
            { "dlyTime", 2 }, { "dlyFb", 0.4f }, { "dlyMix", 0.3f }, { "revSize", 0.6f }, { "revMix", 0.3f } } },

        { "Pluck", "Bell Pluck", "",
          { { "osc1Wave", 3 }, { "osc1Voices", 3 }, { "osc1Detune", 0.1f },
            { "osc2Wave", 2 }, { "osc2Semi", 19 }, { "osc2Level", 0.35f },
            { "fltCutoff", 2000 }, { "fltEnv", 0.5f }, { "fltD", 0.6f }, { "fltS", 0.0f },
            { "ampA", 0.001f }, { "ampD", 1.2f }, { "ampS", 0.0f }, { "ampR", 1.0f },
            { "chorusMix", 0.3f }, { "dlyTime", 0 }, { "dlyFb", 0.3f }, { "dlyMix", 0.2f }, { "revSize", 0.8f }, { "revMix", 0.4f } } },

        { "Bass", "Reese Bass", "",
          { { "osc1Wave", 0 }, { "osc1Oct", -1 }, { "osc1Voices", 3 }, { "osc1Detune", 0.15f }, { "osc1Spread", 0.3f },
            { "osc2Wave", 0 }, { "osc2Oct", -1 }, { "osc2Voices", 3 }, { "osc2Detune", 0.22f }, { "osc2Level", 0.7f }, { "osc2Spread", 0.3f },
            { "subLevel", 0.5f }, { "fltCutoff", 900 }, { "fltReso", 0.3f }, { "fltDrive", 0.4f }, { "keyTrack", 0.0f },
            { "lfoRate", 0.4f }, { "lfoCut", 0.2f }, { "ampA", 0.003f }, { "ampS", 1.0f }, { "ampR", 0.15f },
            { "distDrive", 0.35f }, { "distMix", 0.45f } } },

        { "Bass", "Sub Thunder", "",
          { { "osc1Wave", 3 }, { "osc1Oct", -1 }, { "osc1Level", 0.8f },
            { "osc2Wave", 2 }, { "osc2Level", 0.25f }, { "subLevel", 0.7f },
            { "fltCutoff", 2500 }, { "ampA", 0.002f }, { "ampS", 1.0f }, { "ampR", 0.12f }, { "glide", 0.05f },
            { "distDrive", 0.25f }, { "distMix", 0.3f } } },

        { "Arp", "Neon Arp", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 5 }, { "osc1Detune", 0.25f }, { "osc1Spread", 0.9f },
            { "fltCutoff", 700 }, { "fltReso", 0.3f }, { "fltEnv", 0.6f }, { "fltD", 0.2f }, { "fltS", 0.1f },
            { "ampA", 0.001f }, { "ampD", 0.3f }, { "ampS", 0.2f }, { "ampR", 0.2f },
            { "arpOn", 1 }, { "arpMode", 0 }, { "arpRate", 2 }, { "arpOct", 2 }, { "arpGate", 0.6f },
            { "dlyTime", 2 }, { "dlyFb", 0.45f }, { "dlyMix", 0.3f }, { "revSize", 0.7f }, { "revMix", 0.3f } } },

        { "Arp", "Euphoria Arp", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 7 }, { "osc1Detune", 0.35f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 1 }, { "osc2Oct", 1 }, { "osc2Level", 0.3f },
            { "fltCutoff", 1500 }, { "fltEnv", 0.5f }, { "fltD", 0.3f }, { "fltS", 0.2f },
            { "ampA", 0.001f }, { "ampD", 0.35f }, { "ampS", 0.3f }, { "ampR", 0.3f },
            { "arpOn", 1 }, { "arpMode", 2 }, { "arpRate", 2 }, { "arpOct", 3 }, { "arpGate", 0.5f },
            { "chorusMix", 0.3f }, { "dlyTime", 2 }, { "dlyFb", 0.4f }, { "dlyMix", 0.25f }, { "revSize", 0.8f }, { "revMix", 0.35f } } },

        { "Keys", "Glass Keys", "",
          { { "osc1Wave", 2 }, { "osc1Voices", 3 }, { "osc1Detune", 0.12f },
            { "osc2Wave", 3 }, { "osc2Oct", 1 }, { "osc2Level", 0.4f },
            { "fltCutoff", 3500 }, { "fltEnv", 0.3f }, { "fltD", 0.8f }, { "fltS", 0.2f },
            { "ampA", 0.002f }, { "ampD", 1.0f }, { "ampS", 0.35f }, { "ampR", 0.6f },
            { "chorusMix", 0.45f }, { "revSize", 0.7f }, { "revMix", 0.3f } } },

        { "Gated", "Gated Supersaw", "xx.xx.x.xx.xx.x.",
          { { "osc1Wave", 0 }, { "osc1Voices", 9 }, { "osc1Detune", 0.5f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 0 }, { "osc2Oct", 1 }, { "osc2Voices", 9 }, { "osc2Detune", 0.45f }, { "osc2Level", 0.5f }, { "osc2Spread", 1.0f },
            { "subLevel", 0.25f }, { "fltCutoff", 7000 }, { "ampA", 0.01f }, { "ampS", 1.0f }, { "ampR", 0.5f },
            { "gateOn", 1 }, { "gateRate", 1 }, { "gateDepth", 1.0f }, { "gateLen", 0.6f }, { "gateSmooth", 0.15f },
            { "dlyTime", 2 }, { "dlyFb", 0.35f }, { "dlyMix", 0.25f }, { "revSize", 0.8f }, { "revMix", 0.35f } } },

        { "FX", "Noise Riser", "",
          { { "osc1Level", 0.0f }, { "noiseLevel", 1.0f }, { "fltMode", 4 }, { "fltCutoff", 400 }, { "fltReso", 0.6f },
            { "fltEnv", 0.9f }, { "fltA", 6.0f }, { "fltS", 1.0f }, { "keyTrack", 0.0f },
            { "ampA", 5.0f }, { "ampS", 1.0f }, { "ampR", 2.0f },
            { "chorusMix", 0.5f }, { "dlyTime", 0 }, { "dlyFb", 0.6f }, { "dlyMix", 0.3f }, { "revSize", 0.95f }, { "revMix", 0.6f } } },

        // ---- Erweiterung: neue Presets. Immer HINTEN anhaengen, damit die Preset-Nummern
        //      in gespeicherten Projekten gleich bleiben (das Menue sortiert nach Kategorie).

        // Lead
        { "Lead", "Square Glide Lead", "",
          { { "osc1Wave", 1 }, { "osc1Voices", 2 }, { "osc1Detune", 0.08f }, { "osc1Level", 0.8f },
            { "osc2Wave", 1 }, { "osc2Oct", 1 }, { "osc2Level", 0.2f },
            { "fltMode", 1 }, { "fltCutoff", 3000 }, { "fltReso", 0.25f }, { "fltEnv", 0.25f }, { "fltD", 0.4f }, { "fltS", 0.5f },
            { "ampA", 0.003f }, { "ampS", 1.0f }, { "ampR", 0.2f }, { "glide", 0.25f },
            { "lfoRate", 5.0f }, { "lfoPitch", 0.08f },
            { "dlyTime", 2 }, { "dlyFb", 0.35f }, { "dlyMix", 0.22f }, { "revSize", 0.6f }, { "revMix", 0.2f } } },

        { "Lead", "Sine Whistle", "",
          { { "osc1Wave", 3 }, { "osc1Voices", 1 }, { "osc1Oct", 1 }, { "osc1Level", 0.75f },
            { "osc2Wave", 2 }, { "osc2Oct", 2 }, { "osc2Level", 0.12f },
            { "fltCutoff", 12000 }, { "ampA", 0.03f }, { "ampS", 1.0f }, { "ampR", 0.3f }, { "glide", 0.15f },
            { "lfoRate", 6.0f }, { "lfoPitch", 0.12f },
            { "dlyTime", 4 }, { "dlyFb", 0.4f }, { "dlyMix", 0.25f }, { "revSize", 0.8f }, { "revMix", 0.35f } } },

        { "Lead", "Rave Hoover", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 9 }, { "osc1Detune", 0.7f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 1 }, { "osc2Oct", -1 }, { "osc2Voices", 5 }, { "osc2Detune", 0.6f }, { "osc2Level", 0.55f },
            { "fltMode", 1 }, { "fltCutoff", 4500 }, { "fltReso", 0.2f },
            { "ampA", 0.01f }, { "ampS", 1.0f }, { "ampR", 0.4f }, { "glide", 0.3f },
            { "lfoRate", 3.0f }, { "lfoPitch", 0.1f },
            { "chorusMix", 0.6f }, { "distDrive", 0.25f }, { "distMix", 0.3f }, { "revSize", 0.7f }, { "revMix", 0.25f } } },

        { "Lead", "Chip Lead", "",
          { { "osc1Wave", 1 }, { "osc1Voices", 1 }, { "osc1Level", 0.7f },
            { "osc2Wave", 1 }, { "osc2Oct", 1 }, { "osc2Level", 0.25f },
            { "fltCutoff", 16000 }, { "keyTrack", 0.0f },
            { "ampA", 0.001f }, { "ampD", 0.2f }, { "ampS", 0.7f }, { "ampR", 0.05f },
            { "lfoRate", 7.0f }, { "lfoPitch", 0.05f }, { "revMix", 0.05f } } },

        // Pad
        { "Pad", "Warm Analog Pad", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 4 }, { "osc1Detune", 0.2f }, { "osc1Spread", 0.9f },
            { "osc2Wave", 2 }, { "osc2Voices", 3 }, { "osc2Detune", 0.15f }, { "osc2Level", 0.5f },
            { "fltMode", 1 }, { "fltCutoff", 1200 }, { "fltReso", 0.15f }, { "fltEnv", 0.2f }, { "fltA", 1.5f }, { "fltD", 2.0f }, { "fltS", 0.5f },
            { "ampA", 0.8f }, { "ampD", 1.0f }, { "ampS", 0.9f }, { "ampR", 2.0f },
            { "chorusMix", 0.4f }, { "revSize", 0.8f }, { "revMix", 0.4f } } },

        { "Pad", "Frozen String Machine", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 9 }, { "osc1Detune", 0.25f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 0 }, { "osc2Oct", 1 }, { "osc2Voices", 5 }, { "osc2Detune", 0.2f }, { "osc2Level", 0.3f },
            { "fltMode", 1 }, { "fltCutoff", 3500 }, { "fltReso", 0.05f },
            { "ampA", 0.6f }, { "ampD", 0.5f }, { "ampS", 1.0f }, { "ampR", 1.6f },
            { "lfoRate", 4.5f }, { "lfoPitch", 0.03f },
            { "chorusMix", 0.55f }, { "revSize", 0.85f }, { "revMix", 0.45f } } },

        { "Pad", "Vox Air", "",
          { { "osc1Wave", 2 }, { "osc1Voices", 5 }, { "osc1Detune", 0.2f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 3 }, { "osc2Oct", 1 }, { "osc2Level", 0.4f }, { "noiseLevel", 0.08f },
            { "fltMode", 5 }, { "fltCutoff", 1400 }, { "fltReso", 0.35f },
            { "lfoRate", 0.3f }, { "lfoCut", 0.25f },
            { "ampA", 1.0f }, { "ampS", 1.0f }, { "ampR", 2.2f },
            { "chorusMix", 0.6f }, { "revSize", 0.95f }, { "revMix", 0.55f } } },

        { "Pad", "Evolving Sweep", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 7 }, { "osc1Detune", 0.35f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 1 }, { "osc2Semi", 7 }, { "osc2Voices", 3 }, { "osc2Level", 0.35f },
            { "fltCutoff", 500 }, { "fltReso", 0.55f }, { "fltEnv", 0.5f }, { "fltA", 4.0f }, { "fltD", 4.0f }, { "fltS", 0.4f },
            { "lfoRate", 0.08f }, { "lfoCut", 0.5f },
            { "ampA", 1.5f }, { "ampS", 1.0f }, { "ampR", 3.0f },
            { "dlyTime", 4 }, { "dlyFb", 0.5f }, { "dlyMix", 0.25f }, { "revSize", 0.95f }, { "revMix", 0.55f } } },

        // Pluck
        { "Pluck", "Wood Pluck", "",
          { { "osc1Wave", 3 }, { "osc1Voices", 1 },
            { "osc2Wave", 3 }, { "osc2Semi", 24 }, { "osc2Level", 0.2f },
            { "fltCutoff", 5000 },
            { "ampA", 0.001f }, { "ampD", 0.35f }, { "ampS", 0.0f }, { "ampR", 0.3f },
            { "revSize", 0.5f }, { "revMix", 0.2f } } },

        { "Pluck", "Future Pluck", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 7 }, { "osc1Detune", 0.3f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 1 }, { "osc2Oct", 1 }, { "osc2Level", 0.3f }, { "subLevel", 0.2f },
            { "fltCutoff", 400 }, { "fltReso", 0.3f }, { "fltEnv", 0.75f }, { "fltA", 0.001f }, { "fltD", 0.18f }, { "fltS", 0.05f },
            { "ampA", 0.001f }, { "ampD", 0.3f }, { "ampS", 0.1f }, { "ampR", 0.25f },
            { "distDrive", 0.3f }, { "distMix", 0.3f },
            { "dlyTime", 3 }, { "dlyFb", 0.35f }, { "dlyMix", 0.25f }, { "revSize", 0.55f }, { "revMix", 0.25f } } },

        { "Pluck", "Tine Pluck", "",
          { { "osc1Wave", 2 }, { "osc1Voices", 1 }, { "osc1Level", 0.8f },
            { "osc2Wave", 3 }, { "osc2Semi", 19 }, { "osc2Level", 0.25f },
            { "fltCutoff", 2500 }, { "fltEnv", 0.4f }, { "fltD", 0.3f }, { "fltS", 0.0f },
            { "ampA", 0.001f }, { "ampD", 0.7f }, { "ampS", 0.0f }, { "ampR", 0.6f },
            { "dlyTime", 1 }, { "dlyFb", 0.25f }, { "dlyMix", 0.15f }, { "revSize", 0.7f }, { "revMix", 0.3f } } },

        // Bass
        { "Bass", "Acid 303 Bass", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 1 }, { "osc1Oct", -1 }, { "osc1Level", 0.9f },
            { "fltMode", 0 }, { "fltCutoff", 250 }, { "fltReso", 0.75f }, { "fltDrive", 0.5f }, { "fltEnv", 0.65f },
            { "fltA", 0.001f }, { "fltD", 0.2f }, { "fltS", 0.0f }, { "keyTrack", 0.2f },
            { "ampA", 0.002f }, { "ampD", 0.3f }, { "ampS", 0.8f }, { "ampR", 0.08f }, { "glide", 0.12f },
            { "distDrive", 0.35f }, { "distMix", 0.4f }, { "revMix", 0.05f } } },

        { "Bass", "Wobble Bass", "",
          { { "osc1Wave", 0 }, { "osc1Oct", -1 }, { "osc1Voices", 3 }, { "osc1Detune", 0.15f },
            { "osc2Wave", 1 }, { "osc2Oct", -1 }, { "osc2Level", 0.6f }, { "subLevel", 0.6f },
            { "fltMode", 0 }, { "fltCutoff", 300 }, { "fltReso", 0.55f }, { "fltDrive", 0.5f }, { "keyTrack", 0.0f },
            { "lfoRate", 3.0f }, { "lfoCut", 0.8f },
            { "ampA", 0.003f }, { "ampS", 1.0f }, { "ampR", 0.15f },
            { "distDrive", 0.5f }, { "distMix", 0.5f }, { "revMix", 0.05f } } },

        { "Bass", "Pluck Bass", "",
          { { "osc1Wave", 1 }, { "osc1Oct", -1 }, { "osc1Voices", 2 }, { "osc1Detune", 0.1f },
            { "osc2Wave", 0 }, { "osc2Oct", -1 }, { "osc2Level", 0.5f }, { "subLevel", 0.4f },
            { "fltCutoff", 200 }, { "fltReso", 0.3f }, { "fltEnv", 0.6f }, { "fltA", 0.001f }, { "fltD", 0.25f }, { "fltS", 0.1f },
            { "ampA", 0.001f }, { "ampD", 0.4f }, { "ampS", 0.3f }, { "ampR", 0.1f },
            { "revMix", 0.05f } } },

        { "Bass", "Deep House Bass", "",
          { { "osc1Wave", 1 }, { "osc1Oct", -2 }, { "osc1Voices", 1 }, { "osc1Level", 0.7f },
            { "osc2Wave", 3 }, { "osc2Oct", -1 }, { "osc2Level", 0.5f },
            { "fltMode", 1 }, { "fltCutoff", 700 }, { "fltReso", 0.2f }, { "fltEnv", 0.3f }, { "fltD", 0.3f }, { "fltS", 0.2f }, { "keyTrack", 0.5f },
            { "ampA", 0.002f }, { "ampD", 0.5f }, { "ampS", 0.6f }, { "ampR", 0.1f },
            { "chorusMix", 0.15f }, { "revMix", 0.05f } } },

        // Arp
        { "Arp", "Random Sparkle", "",
          { { "osc1Wave", 2 }, { "osc1Voices", 3 }, { "osc1Detune", 0.15f }, { "osc1Oct", 1 },
            { "osc2Wave", 3 }, { "osc2Oct", 2 }, { "osc2Level", 0.3f },
            { "fltCutoff", 6000 },
            { "ampA", 0.001f }, { "ampD", 0.2f }, { "ampS", 0.0f }, { "ampR", 0.3f },
            { "arpOn", 1 }, { "arpMode", 3 }, { "arpRate", 3 }, { "arpOct", 3 }, { "arpGate", 0.4f },
            { "dlyTime", 2 }, { "dlyFb", 0.55f }, { "dlyMix", 0.35f }, { "revSize", 0.9f }, { "revMix", 0.45f } } },

        { "Arp", "Rolling Bass Arp", "",
          { { "osc1Wave", 0 }, { "osc1Oct", -1 }, { "osc1Voices", 2 }, { "osc1Detune", 0.1f }, { "subLevel", 0.5f },
            { "fltCutoff", 400 }, { "fltReso", 0.35f }, { "fltEnv", 0.55f }, { "fltD", 0.15f }, { "fltS", 0.1f },
            { "ampA", 0.001f }, { "ampD", 0.2f }, { "ampS", 0.4f }, { "ampR", 0.08f },
            { "arpOn", 1 }, { "arpMode", 1 }, { "arpRate", 2 }, { "arpOct", 1 }, { "arpGate", 0.7f },
            { "revMix", 0.05f } } },

        { "Arp", "Retro Sequencer", "",
          { { "osc1Wave", 1 }, { "osc1Voices", 1 },
            { "osc2Wave", 0 }, { "osc2Semi", 12 }, { "osc2Level", 0.35f },
            { "fltMode", 1 }, { "fltCutoff", 900 }, { "fltReso", 0.5f }, { "fltEnv", 0.5f }, { "fltD", 0.12f }, { "fltS", 0.0f },
            { "lfoRate", 0.15f }, { "lfoCut", 0.4f },
            { "ampA", 0.001f }, { "ampD", 0.25f }, { "ampS", 0.0f }, { "ampR", 0.15f },
            { "arpOn", 1 }, { "arpMode", 2 }, { "arpRate", 2 }, { "arpOct", 2 }, { "arpGate", 0.5f },
            { "dlyTime", 2 }, { "dlyFb", 0.45f }, { "dlyMix", 0.3f }, { "revSize", 0.6f }, { "revMix", 0.2f } } },

        // Keys
        { "Keys", "Analog E-Keys", "",
          { { "osc1Wave", 3 }, { "osc1Voices", 2 }, { "osc1Detune", 0.05f },
            { "osc2Wave", 2 }, { "osc2Oct", 1 }, { "osc2Level", 0.25f },
            { "fltMode", 1 }, { "fltCutoff", 2500 }, { "fltEnv", 0.3f }, { "fltD", 0.6f }, { "fltS", 0.2f },
            { "ampA", 0.002f }, { "ampD", 1.5f }, { "ampS", 0.25f }, { "ampR", 0.4f },
            { "lfoRate", 4.0f }, { "lfoCut", 0.08f },
            { "chorusMix", 0.5f }, { "revSize", 0.55f }, { "revMix", 0.25f } } },

        { "Keys", "Sine Organ", "",
          { { "osc1Wave", 3 }, { "osc1Voices", 1 }, { "osc1Level", 0.6f },
            { "osc2Wave", 3 }, { "osc2Oct", 1 }, { "osc2Level", 0.45f }, { "subLevel", 0.35f },
            { "fltCutoff", 8000 },
            { "ampA", 0.005f }, { "ampD", 0.1f }, { "ampS", 1.0f }, { "ampR", 0.08f },
            { "chorusMix", 0.7f }, { "distDrive", 0.15f }, { "distMix", 0.2f }, { "revSize", 0.5f }, { "revMix", 0.2f } } },

        { "Keys", "Lofi Keys", "",
          { { "osc1Wave", 2 }, { "osc1Voices", 2 }, { "osc1Detune", 0.1f },
            { "osc2Wave", 3 }, { "osc2Level", 0.4f }, { "noiseLevel", 0.03f },
            { "fltMode", 1 }, { "fltCutoff", 1400 }, { "fltReso", 0.1f },
            { "lfoRate", 0.6f }, { "lfoPitch", 0.03f },
            { "ampA", 0.003f }, { "ampD", 1.2f }, { "ampS", 0.3f }, { "ampR", 0.5f },
            { "distDrive", 0.2f }, { "distMix", 0.25f }, { "chorusMix", 0.35f }, { "revSize", 0.6f }, { "revMix", 0.3f } } },

        // Gated
        { "Gated", "Stutter Chords", "xxx.xx.xxx.x.xxx",
          { { "osc1Wave", 0 }, { "osc1Voices", 7 }, { "osc1Detune", 0.35f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 1 }, { "osc2Oct", 1 }, { "osc2Level", 0.3f },
            { "fltCutoff", 5000 }, { "ampA", 0.005f }, { "ampS", 1.0f }, { "ampR", 0.3f },
            { "gateOn", 1 }, { "gateRate", 2 }, { "gateDepth", 1.0f }, { "gateLen", 0.5f }, { "gateSmooth", 0.05f },
            { "revSize", 0.6f }, { "revMix", 0.25f } } },

        { "Gated", "Sidechain Pump", ".xxx.xxx.xxx.xxx",
          { { "osc1Wave", 0 }, { "osc1Voices", 9 }, { "osc1Detune", 0.4f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 0 }, { "osc2Oct", -1 }, { "osc2Voices", 3 }, { "osc2Level", 0.4f },
            { "fltCutoff", 3000 }, { "ampA", 0.05f }, { "ampS", 1.0f }, { "ampR", 0.8f },
            { "gateOn", 1 }, { "gateRate", 1 }, { "gateDepth", 0.85f }, { "gateLen", 1.0f }, { "gateSmooth", 0.7f },
            { "chorusMix", 0.3f }, { "revSize", 0.8f }, { "revMix", 0.35f } } },

        // FX
        { "FX", "Laser Zap", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 1 }, { "osc1Oct", 1 },
            { "fltMode", 0 }, { "fltCutoff", 200 }, { "fltReso", 0.9f }, { "fltEnv", 1.0f },
            { "fltA", 0.001f }, { "fltD", 0.15f }, { "fltS", 0.0f },
            { "ampA", 0.001f }, { "ampD", 0.25f }, { "ampS", 0.0f }, { "ampR", 0.2f },
            { "dlyTime", 3 }, { "dlyFb", 0.5f }, { "dlyMix", 0.35f }, { "revSize", 0.7f }, { "revMix", 0.3f } } },

        { "FX", "Wind Storm", "",
          { { "osc1Level", 0.0f }, { "noiseLevel", 0.9f },
            { "fltMode", 5 }, { "fltCutoff", 900 }, { "fltReso", 0.7f }, { "keyTrack", 0.6f },
            { "lfoRate", 0.15f }, { "lfoCut", 0.7f },
            { "ampA", 1.5f }, { "ampS", 1.0f }, { "ampR", 3.0f },
            { "chorusMix", 0.5f }, { "revSize", 0.95f }, { "revMix", 0.6f } } },

        { "FX", "Space Drone", "",
          { { "osc1Wave", 0 }, { "osc1Oct", -2 }, { "osc1Voices", 9 }, { "osc1Detune", 0.8f }, { "osc1Spread", 1.0f },
            { "osc2Wave", 2 }, { "osc2Semi", 7 }, { "osc2Voices", 5 }, { "osc2Detune", 0.6f }, { "osc2Level", 0.4f },
            { "noiseLevel", 0.1f }, { "fltCutoff", 800 }, { "fltReso", 0.6f },
            { "lfoRate", 0.05f }, { "lfoCut", 0.7f },
            { "ampA", 3.0f }, { "ampS", 1.0f }, { "ampR", 6.0f },
            { "dlyTime", 5 }, { "dlyFb", 0.7f }, { "dlyMix", 0.35f }, { "revSize", 1.0f }, { "revMix", 0.7f } } },

        // ---- Arpeggiator (Pattern, Swing, Triolen, Chord-Modus)
        { "Arp", "Trance Chord Arp", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 7 }, { "osc1Detune", 0.3f }, { "osc1Spread", 1.0f }, { "osc2Wave", 0 }, { "osc2Oct", 1 }, { "osc2Level", 0.3f }, { "fltCutoff", 1200 }, { "fltReso", 0.25f }, { "fltEnv", 0.55f }, { "fltD", 0.22f }, { "fltS", 0.15f }, { "ampA", 0.001f }, { "ampD", 0.3f }, { "ampS", 0.25f }, { "ampR", 0.25f }, { "arpOn", 1 }, { "arpMode", 0 }, { "arpRate", 2 }, { "arpOct", 2 }, { "arpGate", 0.55f }, { "chordMode", 2 }, { "arpVel", 2 }, { "arpStep2", 0 }, { "arpStep6", 0 }, { "arpStep10", 0 }, { "arpStep13", 0 }, { "dlyTime", 2 }, { "dlyFb", 0.4f }, { "dlyMix", 0.25f }, { "revSize", 0.8f }, { "revMix", 0.3f } } },
        { "Arp", "Shuffle Pluck Arp", "",
          { { "osc1Wave", 1 }, { "osc1Voices", 2 }, { "osc1Detune", 0.08f }, { "osc2Wave", 2 }, { "osc2Oct", 1 }, { "osc2Level", 0.35f }, { "fltMode", 1 }, { "fltCutoff", 1400 }, { "fltReso", 0.3f }, { "fltEnv", 0.5f }, { "fltD", 0.15f }, { "fltS", 0.0f }, { "ampA", 0.001f }, { "ampD", 0.25f }, { "ampS", 0.0f }, { "ampR", 0.2f }, { "arpOn", 1 }, { "arpMode", 6 }, { "arpRate", 2 }, { "arpOct", 2 }, { "arpGate", 0.5f }, { "arpSwing", 0.22f }, { "arpVel", 2 }, { "dlyTime", 1 }, { "dlyFb", 0.3f }, { "dlyMix", 0.2f }, { "revSize", 0.6f }, { "revMix", 0.22f } } },
        { "Arp", "Triplet Cascade", "",
          { { "osc1Wave", 2 }, { "osc1Voices", 3 }, { "osc1Detune", 0.12f }, { "osc2Wave", 3 }, { "osc2Oct", 1 }, { "osc2Level", 0.4f }, { "fltCutoff", 5000 }, { "ampA", 0.001f }, { "ampD", 0.4f }, { "ampS", 0.1f }, { "ampR", 0.4f }, { "arpOn", 1 }, { "arpMode", 5 }, { "arpRate", 6 }, { "arpOct", 3 }, { "arpGate", 0.6f }, { "chorusMix", 0.3f }, { "dlyTime", 2 }, { "dlyFb", 0.5f }, { "dlyMix", 0.3f }, { "revSize", 0.85f }, { "revMix", 0.4f } } },
        { "Arp", "Chord Stabs", "",
          { { "osc1Wave", 0 }, { "osc1Voices", 5 }, { "osc1Detune", 0.25f }, { "osc1Spread", 0.9f }, { "osc2Wave", 1 }, { "osc2Level", 0.3f }, { "fltCutoff", 2200 }, { "fltReso", 0.2f }, { "fltEnv", 0.4f }, { "fltD", 0.18f }, { "fltS", 0.2f }, { "ampA", 0.001f }, { "ampD", 0.2f }, { "ampS", 0.4f }, { "ampR", 0.15f }, { "arpOn", 1 }, { "arpMode", 8 }, { "arpRate", 2 }, { "arpOct", 1 }, { "arpGate", 0.35f }, { "chordMode", 4 }, { "arpStep1", 0 }, { "arpStep2", 0 }, { "arpStep4", 0 }, { "arpStep5", 0 }, { "arpStep7", 0 }, { "arpStep8", 0 }, { "arpStep9", 0 }, { "arpStep11", 0 }, { "arpStep12", 0 }, { "arpStep14", 0 }, { "arpStep15", 0 }, { "dlyTime", 2 }, { "dlyFb", 0.35f }, { "dlyMix", 0.22f }, { "revSize", 0.7f }, { "revMix", 0.25f } } },
    };

    return presets;
}

#include "PresetsExtra.h"
