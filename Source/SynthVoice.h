#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "WaveTables.h"
#include "FxPolish.h"
#include "PianoTone.h"

//==============================================================================
// Snapshot of all sound parameters, refreshed once per audio block by the processor.
// ADSR mit gebogenen Verlaeufen wie bei analogen Synths (Biegung 0 = linear); das Ausklingen startet immer beim aktuellen Pegel und dauert die
// eingestellte Zeit. juce::ADSR rechnet die Release-Rate bei jedem setParameters aus dem Sustain neu;
// mit Sustain 0 (alle gezupften Klaenge) brach der Ton beim Loslassen in einem Sample ab und knackste.
class LinearEnv
{
public:
    using Parameters = juce::ADSR::Parameters;
    void setSampleRate (double newRate) noexcept          { rate = (float) newRate; }
    void setCurve (float c) noexcept                      { curve = c; }
    void setParameters (const Parameters& newP) noexcept
    {
        par = newP;
        const float stretch = 1.0f + 0.07f * curve, e = std::exp (-curve);
        over = e / (1.0f - e);                          // so weit zielt der Verlauf ueber das Ende hinaus
        auto k = [this] (float c, float sec) { return 1.0f - std::exp (-c / (sec * rate)); };
        kA = k (1.1f, juce::jmax (0.0005f, par.attack));
        kD = k (curve, juce::jmax (0.001f, par.decay) * stretch);
        kR = k (curve, juce::jmax (0.004f, par.release) * stretch);
    }
    bool isActive() const noexcept                        { return state != idle; }
    void reset() noexcept                                 { state = idle; val = 0.0f; }
    void noteOn() noexcept                                { state = attack; }
    void noteOff() noexcept
    {
        if (state == idle) return;
        state = release; relFrom = val;
    }
    float getNextSample() noexcept
    {
        switch (state)
        {
            case idle:    return 0.0f;
            case attack:
                val += (1.4990f - val) * kA;                 // 1 + e^-1.1 / (1 - e^-1.1)
                if (val >= 1.0f) { val = 1.0f; state = decay; }
                break;
            case decay:
                val += (par.sustain - over * (1.0f - par.sustain) - val) * kD;
                if (par.sustain >= 1.0f) val = 1.0f;
                if (val <= par.sustain) { val = par.sustain; state = sustain; }
                break;
            case sustain:
                val += juce::jlimit (-0.001f, 0.001f, par.sustain - val);      // Regler folgt ohne Sprung
                break;
            case release:
                val += (-over * relFrom - val) * kR;
                if (val <= 0.0f || relFrom <= 0.0f) reset();
                break;
        }
        return val;
    }
private:
    enum State { idle, attack, decay, sustain, release };
    State state = idle;
    Parameters par;
    float curve = 3.0f, over = 0.0524f, kA = 0.01f, kD = 0.001f, kR = 0.001f;
    float rate = 44100.0f, val = 0.0f, relFrom = 0.0f;
};

// Modulationsmatrix: Quellen und Ziele, Reihenfolge = Parameterwerte (nur anhaengen)
namespace mod
{
enum Source { sNone, sLfo1, sLfo2, sEnv, sVelocity, sWheel, sPressure, sKey, sRandom, sMacro1, sMacro2, sMacro3, sMacro4, numSources };
enum Dest   { dNone, dPitch, dPitchB, dCutoff, dReso, dFltEnv, dPosA, dPosB, dLevelA, dLevelB, dSub, dNoise, dFm, dRing, dPulse, dDetune, dVolume, dPan, dRate1, dRate2, numDests };
constexpr int slots = 8;
inline juce::StringArray sourceNames() { return { "-", "LFO 1", "LFO 2", "Mod Env", "Velocity", "Mod Wheel", "Aftertouch", "Key", "Random", "Macro 1", "Macro 2", "Macro 3", "Macro 4" }; }
inline juce::StringArray destNames()   { return { "-", "Pitch", "Pitch Osc B", "Cutoff", "Resonance", "Filter Env", "Wave A", "Wave B", "Level A", "Level B", "Sub", "Noise", "FM", "Ring Mod",
                                                  "Pulse Width", "Detune", "Volume", "Pan", "LFO 1 Rate", "LFO 2 Rate" }; }
}

constexpr int pianoWave = 4 + WaveTables::numTables;       // Oszillator-Wellenform "Piano"

struct SynthParams
{
    float wavePos[2] { 0.0f, 0.0f };
    int   lfo2Wave = 0;
    float lfo2Rate = 1.0f, lfoFade = 0.0f;
    juce::ADSR::Parameters modEnv { 0.005f, 0.5f, 0.0f, 0.3f };
    float velAmp = 0.6f, velCut = 0.3f, drift = 0.0f, macro[4] {}, pressure = 0.0f;
    struct Slot { int src = 0, dst = 0; float amount = 0.0f; } matrix[mod::slots];

    int   wave[2]    { 0, 0 };
    int   octave[2]  { 0, 0 };
    int   semi[2]    { 0, 0 };
    int   voices[2]  { 1, 1 };
    float detune[2]  { 0.2f, 0.2f };
    float spread[2]  { 0.5f, 0.5f };
    float level[2]   { 0.8f, 0.0f };

    float subLevel   = 0.0f;
    float noiseLevel = 0.0f;

    int   filterMode = 0;
    float cutoff     = 12000.0f;
    float resonance  = 0.1f;
    float drive      = 0.0f;
    float envAmount  = 0.0f;
    float keyTrack   = 0.3f;

    juce::ADSR::Parameters ampEnv { 0.005f, 0.3f, 0.8f, 0.3f };
    juce::ADSR::Parameters fltEnv { 0.005f, 0.4f, 0.0f, 0.3f };

    float lfoRate    = 1.0f;
    float lfoCutoff  = 0.0f;
    float lfoPitch   = 0.0f;
    float glide      = 0.0f;

    // --- extra modulation (defaults = neutral)
    float fm = 0.0f, ring = 0.0f, pulseWidth = 0.5f, lfoPwm = 0.0f, pitchEnv = 0.0f, pitchTime = 0.1f;
    int   lfoWave = 0;
    float lfoAmp = 0.0f, wheelVib = 0.0f;
    PianoTone::Colour piano;

    // live MIDI controllers (not overwritten by updateParams)
    float modWheel = 0.0f;      // CC1 -> Vibrato
};

//==============================================================================
// The subtractive synth voice DSP, independent of juce::Synthesiser so it can be
// tested on its own.
class SynthCore
{
public:
    static constexpr int maxUnison = 9;

    void prepare (double sr, int maxBlockSize)
    {
        sampleRate = sr;
        ampEnv.setSampleRate (sr);
        fltEnv.setSampleRate (sr);
        modEnv.setSampleRate (sr);
        tables = &WaveTables::get();
        mipScale = sr > 80000.0 ? 1.65f : 1.0f;          // ueber etwa 29 kHz keine Obertoene erzeugen, sie wuerden in der Saettigung zurueckfalten
        fltEnv.setCurve (1.5f);
        modEnv.setCurve (2.0f);
        filter.setSampleRate ((float) sr);
        tailK = std::exp (-1.0f / (0.002f * (float) sr));
        temp.setSize (2, juce::jmax (64, maxBlockSize));
        last[0] = last[1] = tail[0] = tail[1] = 0.0f;
    }

    void setParams (const SynthParams* p) noexcept   { params = p; }
    bool isActive() const noexcept                   { return ampEnv.isActive(); }
    void setPitchBend (float semis) noexcept         { pitchBend = semis; }
    int  getNote() const noexcept                    { return (int) noteTarget; }

    void start (int midiNote, float vel, float bendSemis)
    {
        const auto& P = *params;
        const auto targetNote = (float) midiNote;

        if (! ampEnv.isActive() || P.glide <= 0.0001f)
            currentNote = targetNote;          // glide only from a sounding note

        noteTarget = targetNote;
        velocity   = vel;
        pitchBend  = bendSemis;

        if (! ampEnv.isActive())
        {
            for (auto& o : phases)
                for (auto& ph : o)
                    ph = random.nextFloat();   // free-running phases = lively unison

            subPhase = 0.0f;
            lfoPhase = 0.0f;
            wheelPhase = modPhase = 0.0f;
            lfoHold = random.nextFloat() * 2.0f - 1.0f;
            lfo2 = {}; lfo2.hold = random.nextFloat() * 2.0f - 1.0f;
            for (auto& d : driftNow) d = random.nextFloat() * 2.0f - 1.0f;
            fresh = true;
            filter.reset();
        }

        ampEnv.setParameters (P.ampEnv);
        fltEnv.setParameters (P.fltEnv);
        modEnv.setParameters (P.modEnv);
        strike[0] = strike[1] = true;
        noteAge = 0.0f;
        noteRandom = random.nextFloat() * 2.0f - 1.0f;
        polyPressure = 0.0f;
        ampEnv.noteOn();
        fltEnv.noteOn();
        modEnv.noteOn();
    }

    // Mono/Legato: neue Tonhoehe auf der klingenden Stimme, mit retrigger starten die Huellkurven neu
    void changeNote (int midiNote, float vel, bool retrigger) noexcept
    {
        noteTarget = (float) midiNote;
        if (retrigger) { strike[0] = strike[1] = true; velocity = vel; noteAge = 0.0f; noteRandom = random.nextFloat() * 2.0f - 1.0f; ampEnv.noteOn(); fltEnv.noteOn(); modEnv.noteOn(); }
    }

    void release() noexcept   { ampEnv.noteOff(); fltEnv.noteOff(); modEnv.noteOff(); }
    void setPolyPressure (float v) noexcept { polyPressure = v; }
    void kill() noexcept      { tail[0] += last[0]; tail[1] += last[1]; last[0] = last[1] = 0.0f; ampEnv.reset(); fltEnv.reset(); modEnv.reset(); }

    // adds the voice to out; returns false once the voice has finished
    bool render (juce::AudioBuffer<float>& out, int startSample, int numSamples)
    {
        if (! ampEnv.isActive())
            return false;

        const auto& P = *params;
        ampEnv.setParameters (P.ampEnv);
        fltEnv.setParameters (P.fltEnv);
        filter.setMode (P.filterMode);
        modEnv.setParameters (P.modEnv);
        filter.setDrive (1.0f + P.drive * 9.0f);

        constexpr int sub = 32;   // modulation rate: every 32 samples
        int done = 0;

        while (done < numSamples)
        {
            const int n = juce::jmin (sub, numSamples - done);
            renderChunk (n);

            auto* L = temp.getWritePointer (0);
            auto* R = temp.getWritePointer (1);
            // bei Anschlag 0.8 immer gleich laut, darunter und darueber je nach VEL > VOL
            const float velTarget = 0.87f * std::pow (juce::jmax (0.02f, velocity) / 0.8f, P.velAmp * 1.6f);
            if (done == 0 && fresh2) { velSmooth = velTarget; fresh2 = false; }

            for (int i = 0; i < n; ++i)
            {
                velSmooth += (velTarget - velSmooth) * 0.005f;
                const float env = ampEnv.getNextSample() * velSmooth;
                last[0] = L[i] * env; last[1] = R[i] * env;
                out.addSample (0, startSample + done + i, last[0] + tail[0]);
                out.addSample (1, startSample + done + i, last[1] + tail[1]);
                tail[0] *= tailK; tail[1] *= tailK;      // Rest einer gestohlenen Stimme klingt in 2 ms aus
            }

            done += n;

            if (! ampEnv.isActive())
                return false;
        }
        return true;
    }

private:
    void renderChunk (int n)
    {
        const float sr = (float) sampleRate;

        // --- glide
        const float chunkSec = (float) n / sr;
        if (params->glide > 0.0001f)
            currentNote += (noteTarget - currentNote) * (1.0f - std::exp (-chunkSec / (params->glide * 0.4f)));
        else
            currentNote = noteTarget;

        // --- LFOs (per voice, retriggered)
        const bool snap = fresh; fresh = false; if (snap) fresh2 = true;
        const float fade = params->lfoFade > 0.001f ? juce::jmin (1.0f, noteAge / params->lfoFade) : 1.0f;
        lfoSmooth = smoothLfo (lfoSmooth, lfoShape (params->lfoWave, lfoPhase, lfoHold), params->lfoWave, chunkSec, snap);
        lfo2.smooth = smoothLfo (lfo2.smooth, lfoShape (params->lfo2Wave, lfo2.phase, lfo2.hold), params->lfo2Wave, chunkSec, snap);
        const float lfo = lfoSmooth * fade;

        // --- Mod-Huellkurve und Matrix
        float mEnv = 0.0f;
        for (int i = 0; i < n; ++i) mEnv = modEnv.getNextSample();
        const float ctl[6] { params->modWheel, juce::jmax (params->pressure, polyPressure), params->macro[0], params->macro[1], params->macro[2], params->macro[3] };
        const float ck = snap ? 1.0f : 1.0f - std::exp (-chunkSec / 0.012f);
        for (int i = 0; i < 6; ++i) ctlSmooth[i] += (ctl[i] - ctlSmooth[i]) * ck;       // Raeder und Regler ohne Stufen
        const float src[mod::numSources] { 0.0f, lfo, lfo2.smooth, mEnv, velocity, ctlSmooth[0], ctlSmooth[1], (currentNote - 60.0f) / 36.0f, noteRandom,
                                           ctlSmooth[2], ctlSmooth[3], ctlSmooth[4], ctlSmooth[5] };
        float m[mod::numDests] {};
        for (const auto& sl : params->matrix)
            if (sl.src > 0 && sl.dst > 0)
                m[sl.dst] += src[sl.src] * sl.amount;

        auto advance = [&] (float& phase, float& hold, float hz)
        {
            phase += hz * chunkSec;
            if (phase >= 1.0f) { phase -= std::floor (phase); hold = random.nextFloat() * 2.0f - 1.0f; }
        };
        advance (lfoPhase, lfoHold, juce::jmin (60.0f, params->lfoRate * std::exp2 (4.0f * m[mod::dRate1])));
        advance (lfo2.phase, lfo2.hold, juce::jmin (60.0f, params->lfo2Rate * std::exp2 (4.0f * m[mod::dRate2])));

        // --- analoge Drift: langsam wandernde Stimmung je Oszillator
        for (auto& d : driftNow) d += (random.nextFloat() * 2.0f - 1.0f) * 2.4f * std::sqrt (chunkSec) - d * chunkSec * 1.5f;

        wheelPhase += 5.4f * chunkSec;
        wheelPhase -= std::floor (wheelPhase);

        // --- filter envelope -> cutoff (advance env by n samples)
        float fEnv = 0.0f;
        for (int i = 0; i < n; ++i)
            fEnv = fltEnv.getNextSample();

        const float octaves = (params->envAmount + m[mod::dFltEnv]) * fEnv * 7.0f
                            + m[mod::dCutoff] * 6.0f
                            + params->velCut * (velocity - 0.8f) * 4.0f
                            + params->lfoCutoff * lfo * 3.0f
                            + params->keyTrack * (currentNote - 60.0f) / 12.0f;
        const float cutoff = juce::jlimit (20.0f, juce::jmin (20000.0f, sr * 0.45f),
                                           params->cutoff * std::pow (2.0f, octaves));
        const float reso = juce::jlimit (0.0f, 0.97f, params->resonance + m[mod::dReso]);

        // --- oscillator increments
        const float vibratoSemis = params->lfoPitch * lfo * 0.5f
                                 + params->wheelVib * params->modWheel * 0.6f * std::sin (juce::MathConstants<float>::twoPi * wheelPhase)
                                 + params->pitchEnv * std::exp (-noteAge / params->pitchTime)
                                 + m[mod::dPitch] * 24.0f;
        noteAge += chunkSec;
        const float pw   = juce::jlimit (0.04f, 0.96f, params->pulseWidth + params->lfoPwm * lfo * 0.45f + m[mod::dPulse] * 0.45f);
        const float trem = 1.0f - params->lfoAmp * 0.5f * (1.0f - lfo);
        const float fm   = juce::jlimit (0.0f, 1.0f, params->fm + m[mod::dFm]);
        const float ring = juce::jlimit (0.0f, 1.0f, params->ring + m[mod::dRing]);
        const bool  crossMod = fm > 0.0001f || ring > 0.0001f;
        const float vol = trem * juce::jlimit (0.0f, 2.0f, 1.0f + m[mod::dVolume]), pan = juce::jlimit (-1.0f, 1.0f, m[mod::dPan]);
        // Zielwerte dieses Blocks; alles laeuft linear vom letzten Wert dorthin
        const float target[numRamps] { juce::jlimit (0.0f, 1.0f, params->level[0] + m[mod::dLevelA]), juce::jlimit (0.0f, 1.0f, params->level[1] + m[mod::dLevelB]),
                                       juce::jlimit (0.0f, 1.0f, params->wavePos[0] + m[mod::dPosA]), juce::jlimit (0.0f, 1.0f, params->wavePos[1] + m[mod::dPosB]),
                                       juce::jlimit (0.0f, 1.0f, params->subLevel + m[mod::dSub]), juce::jlimit (0.0f, 1.0f, params->noiseLevel + m[mod::dNoise]),
                                       fm * fm * 1.2f, ring * 0.8f, vol * juce::jmin (1.0f, 1.0f - pan), vol * juce::jmin (1.0f, 1.0f + pan) };
        float val[numRamps], step[numRamps];
        for (int k = 0; k < numRamps; ++k)
        {
            val[k] = snap ? target[k] : rampNow[k];
            step[k] = (target[k] - val[k]) / (float) n;
            rampNow[k] = target[k];
        }
        int    mip[2][maxUnison] {};
        const bool sounding[2] { val[0] > 0.0001f || target[0] > 0.0001f, val[1] > 0.0001f || target[1] > 0.0001f };
        float  inc[2][maxUnison];
        float  panL[2][maxUnison], panR[2][maxUnison];
        int    nv[2];

        for (int o = 0; o < 2; ++o)
        {
            nv[o] = juce::jlimit (1, maxUnison, params->voices[o]);
            const float baseNote = currentNote + pitchBend + vibratoSemis
                                 + 12.0f * (float) params->octave[o] + (float) params->semi[o]
                                 + (o == 1 ? m[mod::dPitchB] * 24.0f : 0.0f) + params->drift * 0.14f * driftNow[o];
            const float detune = juce::jlimit (0.0f, 1.0f, params->detune[o] + m[mod::dDetune]);
            const float gainNorm = 1.0f / std::sqrt ((float) nv[o]);
            pianoOn[o] = params->wave[o] == pianoWave && sounding[o];
            if (pianoOn[o])
            {
                if (strike[o]) { piano[o].strike (params->piano, strikeNote[o] = baseNote, velocity, target[2 + o], detune, params->spread[o], sr, random); strike[o] = false; }
                piano[o].render (pianoBuf[o][0], pianoBuf[o][1], n, baseNote - strikeNote[o]);
                nv[o] = 1;
            }

            for (int v = 0; v < nv[o]; ++v)
            {
                const float pos = nv[o] == 1 ? 0.0f : 2.0f * (float) v / (float) (nv[o] - 1) - 1.0f;
                // slightly curved spread like classic supersaws
                const float cents = pos * std::abs (pos) * 0.4f * detune * 100.0f
                                  + pos * detune * 30.0f;
                const float freq = 440.0f * std::pow (2.0f, (baseNote - 69.0f + cents / 100.0f) / 12.0f);
                inc[o][v] = juce::jmin (freq / sr, 0.49f);
                mip[o][v] = WaveTables::mipFor (inc[o][v] * mipScale);

                const float angle = (pos * params->spread[o] + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                panL[o][v] = std::cos (angle) * gainNorm * 1.414f;
                panR[o][v] = std::sin (angle) * gainNorm * 1.414f;
            }
        }

        const float subFreq = 440.0f * std::pow (2.0f, (currentNote + pitchBend + 12.0f * (float) params->octave[0] - 12.0f - 69.0f) / 12.0f);
        const float subInc  = subFreq / sr;

        auto osc = [&] (int o, int v, float t)
        {
            const int w = params->wave[o];
            constexpr float k = 1.1547f;                // Tabellen haben Effektivwert 0.5, ein Saegezahn 0.577
            switch (w)                                  // Bild 10 und 5 der ersten Tabelle sind Saegezahn und Dreieck
            {
                case 0:  return -k * tables->single (0, mip[o][v], 10, t);
                case 1:                                 // Rechteck = Differenz zweier Saegezaehne, jede Pulsbreite sauber und ohne Gleichanteil
                {
                    float t2 = t + 1.0f - pw; if (t2 >= 1.0f) t2 -= 1.0f;
                    return k * (tables->single (0, mip[o][v], 10, t) - tables->single (0, mip[o][v], 10, t2));
                }
                case 2:  return k * tables->single (0, mip[o][v], 5, t);
                case 3:  return std::sin (juce::MathConstants<float>::twoPi * t);
                case pianoWave: return std::sin (juce::MathConstants<float>::twoPi * t);        // nur fuer FM und Ringmodulation
                default: return tables->read (w - 4, mip[o][v], val[2 + o], t);
            }
        };

        auto* L = temp.getWritePointer (0);
        auto* R = temp.getWritePointer (1);

        for (int i = 0; i < n; ++i)
        {
            for (int k = 0; k < numRamps; ++k) val[k] += step[k];
            float l = 0.0f, r = 0.0f, fmOffset = 0.0f;

            if (crossMod)                          // osc B modulates osc A (also with osc B level at 0)
            {
                const float modulator = osc (1, 0, modPhase);
                modPhase += inc[1][0]; if (modPhase >= 1.0f) modPhase -= 1.0f;
                fmOffset = val[6] * modulator;
                if (ring > 0.0001f)
                {
                    const float s = osc (0, 0, phases[0][0]) * modulator * val[7];
                    l += s; r += s;
                }
            }

            for (int o = 0; o < 2; ++o)
            {
                if (! sounding[o])
                    continue;
                if (pianoOn[o]) { l += pianoBuf[o][0][i] * val[o]; r += pianoBuf[o][1][i] * val[o]; continue; }

                for (int v = 0; v < nv[o]; ++v)
                {
                    float& ph = phases[o][v];
                    float t = ph;
                    if (o == 0 && crossMod) { t += fmOffset; t -= std::floor (t); if (t >= 1.0f) t = 0.0f; }
                    const float s = osc (o, v, t) * val[o];
                    l += s * panL[o][v];
                    r += s * panR[o][v];
                    ph += inc[o][v];
                    if (ph >= 1.0f) ph -= 1.0f;
                }
            }

            const float subS = std::sin (juce::MathConstants<float>::twoPi * subPhase) * val[4];
            subPhase += subInc; if (subPhase >= 1.0f) subPhase -= 1.0f;

            const float noise = (random.nextFloat() * 2.0f - 1.0f) * val[5] * 0.5f;

            gainL += (val[8] - gainL) * (snap ? 1.0f : 0.02f); gainR += (val[9] - gainR) * (snap ? 1.0f : 0.02f);
            L[i] = (l + subS + noise) * 0.5f * gainL;
            R[i] = (r + subS + noise) * 0.5f * gainR;
        }

        filter.process (L, R, n, cutoff, reso);
    }

    // eckige Formen (Saegezahn, Rechteck, S&H) in ~4 ms ueberblenden, sonst knackst jeder Sprung
    static float smoothLfo (float now, float raw, int shape, float sec, bool snap) noexcept
    {
        return snap || shape < 2 || shape > 4 ? raw : now + (raw - now) * (1.0f - std::exp (-sec / 0.004f));
    }
    static float lfoShape (int shape, float phase, float hold) noexcept
    {
        switch (shape)
        {
            case 1:  return 1.0f - 4.0f * std::abs (phase - 0.5f);             // Triangle
            case 2:  return 1.0f - 2.0f * phase;                               // Saw (falling)
            case 3:  return phase < 0.5f ? 1.0f : -1.0f;                       // Square
            case 4:  return hold;                                              // Sample & Hold
            default: return std::sin (juce::MathConstants<float>::twoPi * phase);
        }
    }

    PianoTone piano[2]; float pianoBuf[2][2][32] {}, strikeNote[2] {}; bool strike[2] {}, pianoOn[2] {};
    static constexpr int numRamps = 10;
    const WaveTables* tables = nullptr;
    LinearEnv modEnv;
    struct { float phase = 0, hold = 0, smooth = 0; } lfo2;
    float rampNow[numRamps] {}, ctlSmooth[6] {}, driftNow[2] {};
    float noteRandom = 0.0f, polyPressure = 0.0f, gainL = 1.0f, gainR = 1.0f, velSmooth = 1.0f;
    bool  fresh = true, fresh2 = true;
    float wheelPhase = 0.0f, modPhase = 0.0f, lfoHold = 0.0f, noteAge = 0.0f;
    const SynthParams* params = nullptr;
    double sampleRate = 44100.0;

    LinearEnv ampEnv, fltEnv;
    float mipScale = 1.0f, lfoSmooth = 0.0f, last[2] {}, tail[2] {}, tailK = 0.98f;
    fx::Ladder filter;
    juce::AudioBuffer<float> temp;
    juce::Random random;

    float phases[2][maxUnison] {};
    float subPhase = 0.0f, lfoPhase = 0.0f;
    float currentNote = 60.0f, noteTarget = 60.0f;
    float velocity = 1.0f, pitchBend = 0.0f;
};

//==============================================================================
struct SynthSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
class SynthVoice : public juce::SynthesiserVoice
{
public:
    explicit SynthVoice (const SynthParams& p) : params (p) { core.setParams (&params); }

    bool canPlaySound (juce::SynthesiserSound* s) override
    {
        return dynamic_cast<SynthSound*> (s) != nullptr;
    }

    void prepare (double sr, int maxBlockSize)     { core.prepare (sr, maxBlockSize); }

    void startNote (int midiNote, float vel, juce::SynthesiserSound*, int pitchWheel) override
    {
        core.start (midiNote, vel, bendOf (pitchWheel));
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff) core.release();
        else { core.kill(); clearCurrentNote(); }
    }

    void pitchWheelMoved (int v) override          { core.setPitchBend (bendOf (v)); }
    void controllerMoved (int, int) override       {}
    void aftertouchChanged (int v) override        { core.setPolyPressure ((float) v / 127.0f); }
    void changeNote (int note, float vel, bool retrigger) noexcept  { core.changeNote (note, vel, retrigger); }

    void renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples) override
    {
        if (isVoiceActive() && ! core.render (out, startSample, numSamples))
            clearCurrentNote();
    }

private:
    static float bendOf (int v) noexcept           { return ((float) v - 8192.0f) / 8192.0f * 2.0f; }
    const SynthParams& params;
    SynthCore core;
};
