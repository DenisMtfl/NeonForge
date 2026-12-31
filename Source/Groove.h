#pragma once

#include "DrumEngine.h"
#include <array>
#include <cmath>
#include <cstring>

// Beat-Sequencer, Melodie-Sequencer und Pump: Muster, Taktgeber und Ausgabe als MIDI-Datei.
// Die Muster liegen als Bitmasken in Parametern (Bit 0 = erster Schritt), so gehoeren sie zu Projekt, Preset und Rueckgaengig.
namespace groove
{
constexpr int numTracks = 8, numSteps = 16, numPatterns = 4;
constexpr double stepBeats = 0.25;                              // ein Beat-Schritt ist 1/16

// gleicht die Kits auf etwa -14 LUFS ab (NeonForgeSoundAudit beat), so uebersteuert der Beat neben dem Synth nicht
constexpr std::array<float, 8> kitTrim { 1.0f, 1.12f, 0.76f, 1.07f, 0.65f, 1.4f, 0.79f, 0.93f };

struct Track { const char* name; int pad; };
inline const std::array<Track, numTracks>& tracks()
{
    static const std::array<Track, numTracks> t {{ { "KICK", 0 }, { "CLAP", 3 }, { "SNARE", 2 }, { "HAT", 6 }, { "OPEN HAT", 10 }, { "RIDE", 15 }, { "RIM", 1 }, { "CONGA", 22 } }};
    return t;
}
// Kennungen der Regler: Pattern A heisst wie in 1.2.0 ("beatHit0", "seqHit"), B bis D tragen ihren Buchstaben ("beatHitB0", "seqHitB")
inline juce::String patternId (const juce::String& what, int pattern) { return pattern == 0 ? what : what + juce::String::charToString ((juce::juce_wchar) ('A' + pattern)); }
inline juce::String trackId (const juce::String& what, int t, int pattern = 0) { return patternId (what, pattern) + juce::String (t); }

// Ein Schritt eines Drums: aus, Schlag, betont oder Roll (zwei schnelle Schlaege). Der Roll steht als Betonung ohne Schlag in den Masken.
enum StepState { stepOff, stepHit, stepAccent, stepRoll };
inline int stateOf (int hits, int accents, int s) { const bool h = (hits >> s & 1) != 0, a = (accents >> s & 1) != 0; return h ? (a ? stepAccent : stepHit) : a ? stepRoll : stepOff; }

// Abfolge der Patterns, je Takt eines
struct Chain { const char* name; const char* order; };
inline const std::array<Chain, 5>& chains()
{
    static const std::array<Chain, 5> c {{ { "Loop one", "" }, { "A B", "AB" }, { "A A A B", "AAAB" }, { "A B C D", "ABCD" }, { "A A B B C C D D", "AABBCCDD" } }};
    return c;
}
inline int patternAt (double beat, int chain, int selected)
{
    const char* order = chains()[(size_t) juce::jlimit (0, 4, chain)].order; const int len = (int) std::strlen (order);
    if (len == 0) return juce::jlimit (0, numPatterns - 1, selected);
    const int bar = (int) ((juce::int64) std::floor (beat / 4.0 + 1.0e-6) % len);
    return order[bar < 0 ? bar + len : bar] - 'A';
}

inline int maskOf (const char* s, bool accents)                  // x = Schlag, X = betont
{
    int m = 0;
    for (int i = 0; i < numSteps && s[i] != 0; ++i) if (s[i] == 'X' || (! accents && s[i] == 'x')) m |= 1 << i;
    return m;
}

struct Beat { const char* name; int kit; float swing; std::array<const char*, numTracks> rows; };
inline const std::vector<Beat>& beats()
{
    static constexpr const char* o = "................";
    static const std::vector<Beat> b {
        //                                     Kick                Clap                Snare               Hat                 Open Hat            Ride                Rim                 Conga
        { "House Classic",     4, .08f, {{ "X...X...X...X...", "....X.......X...", o,                  "x.x.x.x.x.x.x.x.", "..X...X...X...X.", o,                  o,                  "......x..x......" }} },
        { "Deep House",        4, .18f, {{ "X...X...X...X...", "....x.......x...", o,                  "x..xx..xx..xx.xx", "..X...X...X...X.", o,                  "...x..x....x....", "..x....x..x....x" }} },
        { "Tech House",        1, .12f, {{ "X...X...X...X...", "....X.......X..x", o,                  "xxXxxxXxxxXxxxXx", "..x...x...x...x.", o,                  "x..x..x...x..x..", "...x..X...x..Xx." }} },
        { "Garage Shuffle",    4, .30f, {{ "X.....x...X.....", "....X.......X...", "...............x", "x.xxx.xxx.xxx.xx", "..x.......x...x.", o,                  ".......x.x....x.", o                  }} },
        { "Techno Drive",      3, 0,    {{ "X...X...X...X...", "............X...", o,                  "xxxxxxxxxxxxxxxx", "..X...X...X...X.", o,                  "...x.....x...x..", o                  }} },
        { "Warehouse",         3, 0,    {{ "X...X...X...X...", o,                  o,                  "..x...x...x...x.", o,                  "X.x.X.x.X.x.X.x.", "x..x..x..x..x...", ".......x.......X" }} },
        { "Peak Time",         1, 0,    {{ "X...X...X...X...", "....X.......X...", "..............xx", "xxxxxxxxxxxxxxxx", "..X...X...X...X.", "x.x.x.x.x.x.x.x.", o,                  o                  }} },
        { "Minimal Click",     6, .14f, {{ "X...X...X...X...", "....x.......x...", o,                  "..x...x..xx...x.", "..............x.", o,                  "x..x...x..x.x...", "....x..x......x." }} },
        { "Hard Techno",       5, 0,    {{ "X..xX..xX..xX.xx", "....X.......X...", o,                  "..X...X...X...X.", "..x...x...x...x.", "x...x...x...x...", ".xx..x...xx..x..", o                  }} },
        { "Rave Breaks",       7, .06f, {{ "X..x..x...X..x..", o,                  "....X..x.x..X..x", "x.x.x.x.x.x.x.x.", "..........X.....", "X...X...X...X...", o,                  o                  }} },
        { "Electro",           2, 0,    {{ "X..x..X...x..x..", "....X.......X...", o,                  "x.xxx.xxx.xxx.xx", "......x.......x.", o,                  "..x....x..x....x", o                  }} },
        { "Trap Half-Time",    2, 0,    {{ "X......x..X.....", "........X.......", o,                  "x.x.xxx.x.x.xxxx", "......x.......x.", o,                  "...x............", o                  }} },
        { "Lo-Fi House",       8, .22f, {{ "X...X...X...X...", "....x.......x...", ".......x.......x", "x.x.x.x.x.x.x.x.", "..X...X...X...X.", o,                  o,                  "x..x..x...x..x.." }} },
        { "Trance Offbeat",    1, 0,    {{ "X...X...X...X...", "....X.......X...", o,                  "x.xxx.xxx.xxx.xx", "..X...X...X...X.", "..x...x...x...x.", o,                  o                  }} },
        { "Tribal",            4, .16f, {{ "X...X...X...X...", o,                  o,                  "..x...x...x...x.", "..............X.", o,                  "x..x..x.x..x..x.", "x.xX..x.xxX..xx." }} },
        { "Four to the Floor", 1, 0,    {{ "X...X...X...X...", o,                  o,                  o,                  o,                  o,                  o,                  o                  }} },
    };
    return b;
}

// Basslinie: Halbtoene gegen den Grundton, dazu Schritte, Betonung und Slide
struct Line { const char* name; const char *on, *slide; std::array<int, numSteps> note; };
inline const std::vector<Line>& lines()
{
    static const std::vector<Line> l {
        { "Acid One",       "Xxx.xXx.xx.xX.xx", ".x...x...x..x..x", { 0, 0, 12, 0, 0, 3, 0, 0, 0, 12, 0, 10, 0, 0, 7, 12 } },
        { "Acid Climb",     "Xx.xXx.xXx.xXxxx", ".x...x...x...x.x", { 0, 12, 0, 0, 1, 13, 0, 0, 3, 15, 0, 3, 7, 12, 10, 1 } },
        { "Rolling Techno", ".xxx.xxX.xxx.xxX", "................", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { "Offbeat House",  "..X...X...X...X.", "................", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 5, 0 } },
        { "Deep Groove",    "X..x..x.X..x..xx", ".......x.......x", { 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 10, 0, 0, 12, 10 } },
        { "Tech Bounce",    "X.xx.xX..xx.X.x.", "................", { 0, 0, 0, 12, 0, 0, 3, 0, 0, 0, 12, 0, -2, 0, 0, 0 } },
        { "Octave Jump",    "x.X.x.X.x.X.x.X.", "................", { 0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0 } },
        { "Dark Pulse",     "Xxx.xx.xXxx.x.xx", "................", { 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, -2, 0, 1, 0 } },
        { "Rave Stab",      "X..X..X...X..X..", "................", { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 5, 0, 0 } },
        { "Melodic Eight",  "X.x.x.x.X.x.x.x.", "................", { 0, 0, 7, 0, 12, 0, 15, 0, 14, 0, 12, 0, 7, 0, 10, 0 } },
    };
    return l;
}

//==============================================================================
// Akkorde des Sequencers: die Stufe der Tonleiter bestimmt Dur oder Moll, die Toene liegen immer nah beieinander um die Mitte der
// Klaviatur, dazu der Grundton darunter. So springt eine Folge nicht hin und her.
enum ChordMode { chordOff, chordMinor, chordMinor7, chordMajor, chordMajor7, chordStab };
inline juce::StringArray chordNames() { return { "Single notes", "Minor key", "Minor key 7", "Major key", "Major key 7", "Minor 7 stab" }; }

struct ChordTones { int count = 0; std::array<int, 4> above {}; };            // Halbtoene ueber dem Grundton des Akkords, der erste ist 0
inline ChordTones chordTones (int semi, int mode)
{
    static constexpr int minor[] { 0, 2, 3, 5, 7, 8, 10 }, major[] { 0, 2, 4, 5, 7, 9, 11 };
    if (mode == chordStab) return { 4, { 0, 3, 7, 10 } };
    const int* scale = mode == chordMajor || mode == chordMajor7 ? major : minor; const int pc = ((semi % 12) + 12) % 12;
    int degree = -1; for (int i = 0; i < 7; ++i) if (scale[i] == pc) degree = i;
    ChordTones t; t.count = mode == chordMinor7 || mode == chordMajor7 ? 4 : 3;
    if (degree < 0) { t.above = { 0, mode >= chordMajor ? 4 : 3, 7, 10 }; return t; }       // Ton ausserhalb der Leiter: einfacher Akkord
    for (int k = 0; k < 4; ++k) { const int d = degree + 2 * k; t.above[(size_t) k] = scale[d % 7] + 12 * (d / 7) - pc; }
    return t;
}
inline int chordNotes (int key, int semi, int mode, std::array<int, 6>& out)
{
    while (key < 48) key += 12;
    const int up = semi >= 12 ? 12 * (semi / 12) : 0; const auto t = chordTones (semi, mode); int n = 0;
    auto add = [&] (int note, int from) { note = from + (((note - from) % 12) + 12) % 12 + up; if (note > 127) return; for (int i = 0; i < n; ++i) if (out[(size_t) i] == note) return; out[(size_t) n++] = note; };
    add (key + semi, key - 5);
    for (int k = 0; k < t.count; ++k) add (key + semi + t.above[(size_t) k], key + 7);
    return n;
}
inline juce::String chordLabel (int note, int semi, int mode)
{
    const auto t = chordTones (semi, mode); const bool minor3 = t.above[1] == 3, dim = t.above[2] == 6;
    juce::String s = juce::MidiMessage::getMidiNoteName (note, true, false, 4) + (dim ? "dim" : minor3 ? "m" : "");
    return t.count == 4 && ! dim ? s + (t.above[3] == 11 ? "M7" : "7") : s;
}

// Fertige Akkordfolgen: ein Rhythmus und je Pattern A bis D zwei Grundtoene, der zweite gilt ab dem Schritt "split"
struct Keys { const char* name; int mode; float gate; const char* on; int split; std::array<std::array<int, 2>, numPatterns> roots; };
inline const std::vector<Keys>& keys()
{
    static const std::vector<Keys> k {
        { "Piano House",      chordMinor,  .75f, "X..X..X...X..X..", 16, {{ { 0, 0 }, { 8, 8 }, { 3, 3 }, { 10, 10 } }} },
        { "Rave Piano",       chordMajor,  .70f, "X..X..X.X..X..X.", 16, {{ { 0, 0 }, { 7, 7 }, { 9, 9 }, { 5, 5 } }} },
        { "Hands Up Piano",   chordMinor,  .80f, "X..X..X..X..X.x.", 9,  {{ { 0, 8 }, { 3, 10 }, { 0, 8 }, { 5, 7 } }} },
        { "Soulful Sevenths", chordMinor7, .85f, "X.....X..X......", 16, {{ { 5, 5 }, { 10, 10 }, { 3, 3 }, { 8, 8 } }} },
        { "Deep Stabs",       chordStab,   .45f, "...X......X..X..", 16, {{ { 0, 0 }, { 0, 0 }, { 3, 3 }, { -2, -2 } }} },
        { "Offbeat Chords",   chordMinor,  .60f, "..X...X...X...X.", 16, {{ { 0, 0 }, { 0, 0 }, { 8, 8 }, { 10, 10 } }} },
        { "Disco Lift",       chordMajor7, .60f, "X..x..X.x..X..x.", 16, {{ { 5, 5 }, { 7, 7 }, { 4, 4 }, { 9, 9 } }} },
        { "Melodic Pulse",    chordMinor,  .55f, "X.x.x.X.x.x.X.x.", 16, {{ { 0, 0 }, { 8, 8 }, { 5, 5 }, { 7, 7 } }} },
        { "Dub Chord",        chordStab,   .50f, "..X.............", 16, {{ { 0, 0 }, { 0, 0 }, { 0, 0 }, { 5, 5 } }} },
        { "Tech Stab",        chordStab,   .40f, "X..X...X..X..X..", 10, {{ { 0, 0 }, { 0, 3 }, { 0, 0 }, { 1, -2 } }} },
        { "Slow Sunrise",     chordMajor,  .95f, "X.......X.......", 8,  {{ { 9, 5 }, { 0, 7 }, { 9, 5 }, { 7, 7 } }} },
    };
    return k;
}

//==============================================================================
// Beginn eines Schritts in Schritten; Swing verschiebt jeden zweiten nach hinten
inline double onsetOf (juce::int64 step, double swing) { return (double) step + ((step & 1) != 0 ? swing : 0.0); }
inline int wrap (juce::int64 step, int length)         { const auto m = (int) (step % length); return m < 0 ? m + length : m; }

// Liefert je Block alle faelligen Schritte. Ein Schritt faellt nie doppelt und nie aus, auch wenn der Host seine Position rundet;
// nach einem Sprung (Schleife, neue Songstelle) geht es dort weiter.
struct Clock
{
    double expected = 0.0; juce::int64 next = 0; bool running = false;
    void stop() { running = false; }

    template <typename Fire>
    void block (double beat, double beatsPerSample, int n, double beatsPerStep, double swing, Fire&& fire)
    {
        if (! running || std::abs (beat - expected) > 0.01) locate (beat, beatsPerStep, swing);
        running = true;
        const double end = beat + beatsPerSample * n;
        while (onsetOf (next, swing) * beatsPerStep < end - beatsPerSample * 0.5)
        {
            const int at = juce::jlimit (0, n - 1, (int) std::floor ((onsetOf (next, swing) * beatsPerStep - beat) / beatsPerSample + 0.5));
            fire (at, next); ++next;
        }
        expected = end;
    }
    void locate (double beat, double beatsPerStep, double swing)
    {
        next = (juce::int64) std::floor (beat / beatsPerStep) - 1;
        while (onsetOf (next, swing) * beatsPerStep < beat - 0.002) ++next;
    }
};

//==============================================================================
struct NoteEvent { double beat, length; int note; float velocity; };

// MIDI-Datei zum Ziehen in die DAW: ein Takt (oder die Laenge der Linie), 960 Ticks je Viertel
inline juce::File writeMidi (const juce::File& file, const juce::String& name, const std::vector<NoteEvent>& notes, double beatsLong, double bpm)
{
    juce::MidiMessageSequence s; constexpr double ppq = 960.0;
    s.addEvent (juce::MidiMessage::textMetaEvent (3, name));
    s.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4));
    s.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / bpm)));
    for (const auto& e : notes)
    {
        s.addEvent (juce::MidiMessage::noteOn (1, e.note, e.velocity), std::round (e.beat * ppq));
        s.addEvent (juce::MidiMessage::noteOff (1, e.note), std::round (juce::jmin (e.beat + e.length, beatsLong) * ppq));
    }
    s.sort(); s.updateMatchedPairs();
    s.addEvent (juce::MidiMessage::endOfTrack(), beatsLong * ppq);
    juce::MidiFile m; m.setTicksPerQuarterNote ((int) ppq); m.addTrack (s);
    file.getParentDirectory().createDirectory(); file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && m.writeTo (out, 0) ? file : juce::File();
}

//==============================================================================
inline void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using namespace juce;
    auto F = [&] (const String& id, const String& name, NormalisableRange<float> r, float def)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 2 }, name, r, def)); };
    auto B = [&] (const char* id, const char* name) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 2 }, name, false)); };
    auto Ch = [&] (const char* id, const char* name, const StringArray& c, int def) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 2 }, name, c, def)); };
    // Muster gehoeren zum Projekt, sollen aber die Automationsliste der DAW nicht fuellen
    auto I = [&] (const String& id, const String& name, int lo, int hi, int def)
    { l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 2 }, name, lo, hi, def, AudioParameterIntAttributes().withAutomatable (false))); };
    const NormalisableRange<float> unit { 0.0f, 1.0f };

    B ("beatOn", "Beat On");
    auto kits = drum::kitNames(); kits.remove (0);
    Ch ("beatKit", "Beat Kit", kits, beats()[0].kit - 1);
    F ("beatLevel", "Beat Level", unit, 0.7f);
    F ("beatDecay", "Beat Decay", unit, 0.5f);
    F ("beatTone",  "Beat Tone",  unit, 0.5f);
    F ("beatDrive", "Beat Drive", unit, 0.0f);
    F ("grooveSwing", "Groove Swing", { 0.0f, 0.5f }, beats()[0].swing);
    for (int t = 0; t < numTracks; ++t)
    {
        const String name = String ("Beat ") + tracks()[(size_t) t].name;
        I (trackId ("beatHit", t), name + " Steps",   0, 65535, maskOf (beats()[0].rows[(size_t) t], false));
        I (trackId ("beatAcc", t), name + " Accents", 0, 65535, maskOf (beats()[0].rows[(size_t) t], true));
        F (trackId ("beatLv", t),  name + " Level", unit, 0.8f);
    }

    B ("seqOn", "Sequencer On");
    Ch ("seqPlay", "Sequencer Play", { "Hold a key", "Always run" }, 0);
    Ch ("seqRate", "Sequencer Rate", { "1/16", "1/8", "1/32", "1/8 T", "1/16 T", "1/4" }, 0);
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "seqRoot", 2 }, "Sequencer Root", 24, 72, 36,
           AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return MidiMessage::getMidiNoteName (v, true, true, 4); })));
    F ("seqGate", "Sequencer Gate", { 0.1f, 1.0f }, 0.55f);
    I ("seqLen", "Sequencer Steps", 1, numSteps, numSteps);
    I ("seqHit",   "Sequencer Notes",   0, 65535, maskOf (lines()[0].on, false));
    I ("seqAcc",   "Sequencer Accents", 0, 65535, maskOf (lines()[0].on, true));
    I ("seqSlide", "Sequencer Slides",  0, 65535, maskOf (lines()[0].slide, false));
    for (int i = 0; i < numSteps; ++i) I ("seqNote" + String (i), "Sequencer Note " + String (i + 1), -12, 24, lines()[0].note[(size_t) i]);

    F ("pumpAmt",  "Pump Amount", unit, 0.0f);
    F ("pumpLen",  "Pump Length", { 0.2f, 1.0f }, 0.75f);
    Ch ("pumpRate", "Pump Rate", { "1/4", "1/8", "1/2", "Beat Kick" }, 0);
}

// Neu in 1.3.0: Patterns B bis D, Abfolge, Akkorde, Mutes. Aeltere Projekte liegen in Pattern A und klingen wie zuvor.
inline void addPatternParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using namespace juce;
    auto Ch = [&] (const char* id, const char* name, const StringArray& c) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 3 }, name, c, 0)); };
    auto I = [&] (const String& id, const String& name, int lo, int hi)
    { l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 3 }, name, lo, hi, 0, AudioParameterIntAttributes().withAutomatable (false))); };
    StringArray order; for (const auto& c : chains()) order.add (c.name);
    Ch ("groovePat", "Pattern", { "A", "B", "C", "D" });
    Ch ("grooveChain", "Pattern Chain", order);
    Ch ("seqChord", "Sequencer Chords", chordNames());
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "beatHuman", 3 }, "Beat Human", NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    for (int t = 0; t < numTracks; ++t) l.add (std::make_unique<AudioParameterBool> (ParameterID { trackId ("beatMute", t), 3 }, String ("Beat Mute ") + tracks()[(size_t) t].name, false));
    for (int p = 1; p < numPatterns; ++p)
    {
        const String at = " " + String::charToString ((juce_wchar) ('A' + p));
        for (int t = 0; t < numTracks; ++t)
        {
            const String name = String ("Beat ") + tracks()[(size_t) t].name;
            I (trackId ("beatHit", t, p), name + " Steps" + at, 0, 65535); I (trackId ("beatAcc", t, p), name + " Accents" + at, 0, 65535);
        }
        I (patternId ("seqHit", p), "Sequencer Notes" + at, 0, 65535); I (patternId ("seqAcc", p), "Sequencer Accents" + at, 0, 65535); I (patternId ("seqSlide", p), "Sequencer Slides" + at, 0, 65535);
        for (int i = 0; i < numSteps; ++i) I (trackId ("seqNote", i, p), "Sequencer Note " + String (i + 1) + at, -12, 24);
    }
}
constexpr double seqBeats[] { 0.25, 0.5, 0.125, 1.0 / 3.0, 1.0 / 6.0, 1.0 };

// Der Groove laeuft weiter, wenn man durch die Presets blaettert
inline bool keepsOnPresetChange (const juce::String& id)
{
    return id.startsWith ("beat") || id.startsWith ("seq") || id.startsWith ("pump") || id.startsWith ("groove") || id.startsWith ("live") || id.startsWith ("pad");
}
}
