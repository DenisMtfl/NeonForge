#pragma once

#include "SynthVoice.h"
#include "HallReverb.h"
#include "FxExtra.h"
#include "Groove.h"
#include "SoundFx.h"
#include <array>
#include <atomic>
#include <cstring>

class NeonForgeProcessor : public juce::AudioProcessor,
                           private juce::MidiInputCallback,
                           private juce::AudioProcessorListener,
                           private juce::Timer
{
public:
    NeonForgeProcessor();
    ~NeonForgeProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;              // Host haelt an oder beginnt einen Export: alles verstummt, keine alten Hallfahnen
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                 { return true; }

    const juce::String getName() const override      { return "NeonForge"; }
    bool acceptsMidi() const override                { return true; }
    bool producesMidi() const override               { return false; }
    bool isMidiEffect() const override               { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override                 { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // --- eigene Presets, Favoriten, Rueckgaengig, Zufallsvariation (nur Nachrichten-Thread)
    juce::File dataFolder;                              // Tests setzen hier einen eigenen Ordner
    juce::String userPresetName;                        // leer = Werks-Preset
    juce::String displayName();
    juce::File userPresetFile (const juce::String& name) const;
    juce::Array<juce::File> userPresets() const;
    bool saveUserPreset (const juce::String& name);
    void loadUserPreset (const juce::File& file);
    juce::StringArray loadFavourites() const;
    void saveFavourites (const juce::StringArray& list) const;
    void pushUndo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void undo();
    void redo();
    void randomise();

    // Hoerprobe: spielt nach der Auswahl eines Presets ein paar Toene, passend zur Klangart
    void requestPreview();
    bool previewOn = true;
    void setPreviewOn (bool on);
    void loadPreviewSetting();
    float loadUiScale() const;                          // Fenstergroesse, gilt fuer alle Instanzen
    void saveUiScale (float scale) const;
    int takePreviewRequest()   { return previewRequest.exchange (0); }      // Browser-Fassung: Oberflaeche und Klang laufen getrennt
    void startPreview (int r)  { previewRequest = r; }

    juce::AudioProcessorValueTreeState apvts;

    // --- data for the GUI (written on audio thread, read on message thread)
    static constexpr int scopeSize = 2048;
    std::array<float, scopeSize> scopeData {};
    std::atomic<int> scopeWritePos { 0 };
    std::atomic<int> currentGateStep { -1 };
    std::atomic<int> currentArpStep { -1 };
    std::atomic<int> currentBeatStep { -1 };
    std::atomic<int> currentSeqStep { -1 };
    std::atomic<int> currentPattern { -1 };      // Pattern, das gerade klingt

    // tests: note-ons after chord + arp, as (sample since prepare, note, velocity 0..127)
    std::vector<std::array<int, 3>>* noteTap = nullptr;
    std::atomic<float> outputLevel { 0.0f };

    drum::Engine drums;
    bool drumsOn() const { return p ("drumKit") > 0.5f; }

    // --- Groove: Beat- und Melodie-Sequencer (Nachrichten-Thread)
    void setGroove (const std::vector<std::pair<juce::String, float>>& values);      // ein Schritt fuer Rueckgaengig
    void loadBeat (int index);
    void randomBeat();
    void clearBeat();
    void loadLine (int index);
    void randomLine();
    void clearLine();
    int shownPattern() const { return juce::jlimit (0, groove::numPatterns - 1, (int) p ("groovePat")); }      // das ausgewaehlte, alle Befehle hier wirken darauf
    void selectPattern (int index);
    bool patternIsEmpty (int index) const;
    void copyPattern (int to, bool withFill);
    void setChain (int index);                  // fuellt leere Patterns der Abfolge aus dem ausgewaehlten
    void loadKeys (int index);                  // Akkordfolge ueber die Patterns A bis D
    void editPad (int pad, bool strike);        // Seite SOUND: Klang anhoeren
    void resetPad (int pad);
    bool padIsEdited (int pad) const;
    std::atomic<int> auditionPad { -1 };
    void drop();                                // Seite LIVE: Filter, Build-up und Repeat auf null
    live::Performer performer;
    int beatHits (int pad) const { return beatDrums.hits[(size_t) pad].load(); }
    void showBeatHits (int pad, int count) { beatDrums.hits[(size_t) pad].store (count); }      // Browser: Anzeige aus dem Klang-Thread
    juce::File exportBeat (const juce::File& file) const;
    juce::File exportLine (const juce::File& file) const;
    std::atomic<double> currentBpm { 120.0 };

    // on-screen keyboard (shown in the standalone app)
    juce::MidiKeyboardState keyboardState;

    // Standalone: MIDI devices are connected automatically (incl. hot-plug)
    juce::String getConnectedMidiDevices() const     { return connectedMidiNames; }
    bool isStandalone() const                        { return wrapperType == wrapperType_Standalone; }

private:
    juce::ValueTree fullState();
    void applyState (juce::ValueTree state);
    void matchLevel();
    using Values = std::vector<std::pair<juce::String, float>>;
    void copyInto (Values& v, int from, int to, bool withFill) const;
    std::vector<juce::ValueTree> undoStack, redoStack;
    static void pushTo (std::vector<juce::ValueTree>& stack, juce::ValueTree state);
    // Rueckgaengig fuer jeden Griff an der Oberflaeche: Regler, Auswahlbox, Schalter und Step melden Anfang und Ende
    struct Gesture { int index; float before; juce::ValueTree state; };
    std::vector<Gesture> gestures;
    int lastGesture = -1; juce::uint32 lastGestureAt = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int index) override;
    juce::Random random2;
    std::atomic<int> previewRequest { 0 };              // 0 nichts, -1 abbrechen, sonst Nummer der Tonfolge
    int previewPhrase = 0;                              // nur Audio-Thread
    juce::int64 previewPos = 0;
    juce::uint64 previewSounding = 0;
    void processPreview (juce::MidiBuffer& midi, int numSamples, bool hostPlaying);
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void timerCallback() override;      // scans for MIDI devices
    void updateParams (double bpm);
    std::array<std::array<std::atomic<float>*, 3>, mod::slots> matrixParams {};
    void processArp (juce::MidiBuffer& midi, int numSamples, double bpm);
    void arpFollowSong (double stepSamples, float swing);
    void processChord (juce::MidiBuffer& midi);
    void arpAllOff (juce::MidiBuffer& out, int pos);
    void arpReset();
    void tapNotes (const juce::MidiBuffer& midi, int numSamples);
    int tapClock = 0;
    bool arpSwitch (juce::MidiBuffer& midi, int numSamples, double bpm);
    void processFx (juce::AudioBuffer<float>& buffer, double bpm, double ppqStart, bool playing);
    void masterOut (juce::AudioBuffer<float>& buffer);
    // Reglerwerte ueber eine eigene kleine Tabelle: apvts sucht jedes Mal in einem Baum, das kostet bei kleinen Puffern spuerbar Zeit
    struct ParamSlot { const char* id = nullptr; std::atomic<float>* value = nullptr; };
    std::array<ParamSlot, 4096> paramTable {};
    juce::StringArray paramIds;
    void buildParamTable();
    static size_t hashOf (const char* s) noexcept    { juce::uint32 h = 2166136261u; for (; *s != 0; ++s) h = (h ^ (juce::uint8) *s) * 16777619u; return (size_t) (h ^ (h >> 15)); }
    float p (const char* id) const noexcept
    {
        for (size_t i = hashOf (id);; ++i)
        {
            const auto& s = paramTable[i % paramTable.size()];
            if (s.id == nullptr) { jassertfalse; return 0.0f; }
            if (std::strcmp (s.id, id) == 0) return s.value->load (std::memory_order_relaxed);
        }
    }
    struct OscParams { std::atomic<float> *wave, *oct, *semi, *voices, *detune, *spread, *level; };
    std::array<OscParams, 2> oscParams {};
    std::array<std::atomic<float>*, 16> gateSteps {}, arpStepsOn {};

    juce::MidiMessageCollector midiCollector;
    std::vector<std::unique_ptr<juce::MidiInput>> midiInputs;
    juce::String connectedMidiNames;

    juce::Synthesiser synth;

    FxExtra fxExtra;
    sound::Effects soundFx; sound::Effects::Settings soundSettings;
    drum::PadValues padValues {};
    FxExtra::Settings fxSettings;
    float dlyLpL = 0.0f, dlyLpR = 0.0f;

    // Mono / Legato
    bool monoActive() const;
    void renderMono (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi);
    juce::Array<int> legatoHeld;
    int legatoBase = -1, legatoCurrent = -1;
    float legatoVel = 0.8f;
    bool legatoWasOn = false;
    SynthParams params;
    drum::Settings drumSettings;
    juce::MidiBuffer drumOffs;
    int currentProgram = 0;
    double sr = 44100.0;

    // Groove
    struct GrooveParams
    {
        struct Pattern { std::array<std::atomic<float>*, groove::numTracks> hit {}, acc {}; std::array<std::atomic<float>*, groove::numSteps> note {}; std::atomic<float> *seqHit = nullptr, *seqAcc = nullptr, *seqSlide = nullptr; };
        std::array<Pattern, groove::numPatterns> pattern;
        std::array<std::atomic<float>*, groove::numTracks> level {}, mute {};
    } grooveParams;
    const GrooveParams::Pattern& patternOf (double beat) const { return grooveParams.pattern[(size_t) groove::patternAt (beat, (int) p ("grooveChain"), (int) p ("groovePat"))]; }
    int rollMask = 0, rollIn = -1;               // zweiter Schlag der Rolls und wann er faellt
    drum::Engine beatDrums;
    drum::Settings beatSettings;
    std::array<float, drum::numPads> beatPadGain {};
    std::unique_ptr<juce::dsp::Oversampling<float>> beatOs;
    juce::AudioBuffer<float> beatBuffer;
    juce::MidiBuffer beatMidi, beatMidiUp;
    juce::SmoothedValue<float> beatGain;
    groove::Clock beatClock, seqClock;
    bool beatWasOn = false, seqWasOn = false, beatSounds = false;
    void processBeat (int numSamples, double beat, double beatsPerSample, bool running);
    void processSeq (juce::MidiBuffer& midi, int numSamples, double beat, double beatsPerSample, bool grid);
    void processPump (float* L, float* R, int numSamples, double beat, double beatsPerSample);
    juce::Array<int> seqKeys;
    std::array<int, 6> seqSounding {};           // klingende Noten: eine, oder die Toene eines Akkords
    int seqCount = 0, seqOffIn = -1, seqMode = 0;       // Samples bis zum Loslassen (-1: gehalten bis zum naechsten Schritt); Modus: 0 aus, 1 Linie, 2 Akkorde
    void seqRelease (juce::MidiBuffer& midi, int pos);
    double seqFreeBeat = 0.0;
    double pumpBeats = 100.0;                    // Viertel seit dem letzten Anstoss
    float pumpGain = 1.0f;
    std::array<int, 64> kickAt {}; int kickCount = 0;

    // Arpeggiator
    juce::SortedSet<int> heldNotes;      // notes the arp plays (sorted)
    juce::SortedSet<int> keysDown;       // keys physically held (latch)
    juce::Array<int> playedOrder;        // "As Played" mode
    juce::Array<int> arpSounding;        // notes the arp has switched on
    int arpPos = 0, arpStepNo = 0, arpLastSingle = -1;
    double arpSamplesToNext = 0.0;
    int arpNoteSamples = 0, arpNoteLength = 0;
    float arpVelocity = 0.8f;
    bool arpWasOn = false, arpLatchWas = false;
    double songPpq = 0.0;                // Stand des Songs am Blockanfang, fuer Arp Start "Song Grid"
    bool songRuns = false;
    bool arpCatchUp = false;
    int arpSinceStep = 1 << 20;          // Samples seit dem letzten Schritt
    juce::MidiBuffer midiScratch;        // Arbeitspuffer, damit der Audio-Thread keinen Speicher anfordert
    juce::Random random;

    // Chord memory: one key plays a chord
    int chordNotes[128][6] {};
    int chordCount[128] {};
    int chordHeld = 0;

    // FX
    fx::WideChorus chorus;
    fx::Plate plate;
    fx::Limiter limiter;
    live::Tape tape;
    live::Performer::Settings liveSettings;
    double blockBeatsPerSample = 0.0;
    bool clockOn = false;
    using Oversampler = juce::dsp::Oversampling<float>;
    std::unique_ptr<Oversampler> synthOs, distOs;      // Stimmen in doppelter, Verzerrung in vierfacher Abtastrate
    juce::AudioBuffer<float> silence;
    juce::MidiBuffer midiUp;
    int osMax = 0;
    void renderSynth (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool legato);
    void prepareOversampling (int maxBlock);
    float dcX[2] {}, dcY[2] {}, dlyHp[2] {};
    juce::SmoothedValue<float> masterSmooth, dlyMixSmooth, dlyFbSmooth;
    fx::ConcertHall hall;
    juce::AudioBuffer<float> delayBuffer;
    int delayWritePos = 0;
    juce::SmoothedValue<float> delaySamplesSmoothed;
    double internalPpq = 0.0;
    float gateGain = 1.0f;
    bool chorusRan = false, plateRan = false, hallRan = false;
    juce::SmoothedValue<float> levelMatch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeonForgeProcessor)
};
