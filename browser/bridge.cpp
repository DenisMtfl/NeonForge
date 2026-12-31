// NeonForge im Browser. Dieselbe WebAssembly-Datei laeuft zweimal:
//   - auf der Seite mit der echten Oberflaeche des Plugins (nf_ui_...),
//   - im AudioWorklet mit der echten Klangerzeugung (nf_audio_...).
// Reglerwerte und Noten gehen als Nachrichten zum Klang, Oszilloskop und Lauflichter zurueck zur Oberflaeche.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <emscripten.h>

namespace juce
{
    void juce_wasmPump(); void juce_wasmFrame(); void juce_wasmScreen (int, int); void juce_wasmMouse (int, float, float, int, int);
    void juce_wasmTouchEnd (int, int); void juce_wasmWheel (int, float, float, float, float, bool); bool juce_wasmKey (bool, int, int, int);
    void juce_wasmActive (bool); bool juce_wasmTyping(); void juce_wasmClipboard (const String&); void juce_wasmSetMidiDevices (const StringArray&);
}

#define EXPORT extern "C" EMSCRIPTEN_KEEPALIVE

namespace
{
    std::unique_ptr<NeonForgeProcessor> proc;
    std::vector<float> values;                                    // Reglerstaende 0..1 in der Reihenfolge der Parameter

    // Anzeige: Pegel, Gate-Schritt, Arp-Schritt, Schreibstelle, 24 Pad-Zaehler, Beat-Schritt, Sequencer-Schritt, Pattern, Build-up, 24 Zaehler des Beats, danach das Oszilloskop
    constexpr int meterHead = 8 + 2 * drum::numPads, meterSize = meterHead + NeonForgeProcessor::scopeSize;
    std::array<float, (size_t) meterSize> meters {};

    //==============================================================================
    struct Ui : private juce::MidiKeyboardState::Listener
    {
        Ui()
        {
            holder.setOpaque (true);
            editor.reset (proc->createEditor());
            holder.addAndMakeVisible (*editor);
            holder.setSize (editor->getWidth(), editor->getHeight());
            holder.addToDesktop (0);
            holder.setVisible (true);
            holder.toFront (true);
            proc->keyboardState.addListener (this);
        }
        void handleNoteOn (juce::MidiKeyboardState*, int, int note, float vel) override  { sendParams(); EM_ASM ({ Module.nfNote ($0, $1); }, note, vel); }
        void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override     { EM_ASM ({ Module.nfNote ($0, 0); }, note); }

        void sendParams()                                         // nur was sich geaendert hat
        {
            const auto& ps = proc->getParameters();
            int from = -1, to = -1;
            for (int i = 0; i < ps.size(); ++i)
                if (const float v = ps[i]->getValue(); ! juce::exactlyEqual (v, values[(size_t) i])) { values[(size_t) i] = v; if (from < 0) from = i; to = i; }
            if (from >= 0) EM_ASM ({ Module.nfParams ($0, $1, $2); }, from, values.data() + from, to - from + 1);
        }

        struct Holder : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (NeonColours::bg); } } holder;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
    };
    std::unique_ptr<Ui> ui;

    juce::AudioBuffer<float> block;
    juce::MidiBuffer pending;
}

static void createProcessor (juce::AudioProcessor::WrapperType type)
{
    juce::initialiseJuce_GUI();
    juce::AudioProcessor::setTypeOfNextNewPlugin (type);
    proc = std::make_unique<NeonForgeProcessor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
    for (auto* p : proc->getParameters()) values.push_back (p->getValue());
}

EXPORT int    nf_param_count()  { return (int) values.size(); }
EXPORT float* nf_param_values() { return values.data(); }
EXPORT float* nf_meters()       { return meters.data(); }
EXPORT int    nf_meter_size()   { return meterSize; }

//==============================================================================
// Seite
EXPORT void nf_ui_start (int preset)
{
    createProcessor (juce::AudioProcessor::wrapperType_Standalone);      // zeigt die Klaviatur und die MIDI-Zeile
    proc->setCurrentProgram (preset);
    ui = std::make_unique<Ui>();
}
EXPORT int nf_ui_width()  { return ui->holder.getWidth(); }
EXPORT int nf_ui_height() { return ui->holder.getHeight(); }

EXPORT void nf_ui_screen (int w, int h)
{
    juce::juce_wasmScreen (w, h);
    ui->holder.setTopLeftPosition (juce::jmax (0, (w - ui->holder.getWidth()) / 2), juce::jmax (0, (h - ui->holder.getHeight()) / 2));
}

EXPORT void nf_ui_frame()
{
    juce::juce_wasmPump();
    ui->sendParams();
    if (const int r = proc->takePreviewRequest(); r != 0) EM_ASM ({ Module.nfPreview ($0); }, r);
    if (const int a = proc->auditionPad.exchange (-1); a >= 0) EM_ASM ({ Module.nfPreview ($0); }, 100 + a);        // HEAR auf der Seite SOUND
    juce::juce_wasmFrame();
}

EXPORT void nf_ui_meters_arrived()
{
    proc->outputLevel.store (meters[0]);
    proc->currentGateStep.store ((int) meters[1]);
    proc->currentArpStep.store ((int) meters[2]);
    for (int i = 0; i < drum::numPads; ++i) { proc->drums.hits[(size_t) i].store ((int) meters[(size_t) (4 + i)]); proc->showBeatHits (i, (int) meters[(size_t) (8 + drum::numPads + i)]); }
    proc->currentBeatStep.store ((int) meters[(size_t) (4 + drum::numPads)]); proc->currentSeqStep.store ((int) meters[(size_t) (5 + drum::numPads)]);
    proc->currentPattern.store ((int) meters[(size_t) (6 + drum::numPads)]); proc->performer.progress.store (meters[(size_t) (7 + drum::numPads)]);
    std::copy (meters.begin() + meterHead, meters.end(), proc->scopeData.begin());
    proc->scopeWritePos.store ((int) meters[3]);
}

EXPORT void nf_ui_mouse (int window, float x, float y, int flags, int touch)                 { juce::juce_wasmMouse (window, x, y, flags, touch); }
EXPORT void nf_ui_touch_end (int window, int touch)                                          { juce::juce_wasmTouchEnd (window, touch); }
EXPORT void nf_ui_wheel (int window, float x, float y, float dx, float dy, int smooth)       { juce::juce_wasmWheel (window, x, y, dx, dy, smooth != 0); }
EXPORT int  nf_ui_key (int down, int code, int character, int flags)                         { return juce::juce_wasmKey (down != 0, code, character, flags); }
EXPORT void nf_ui_active (int active)                                                        { juce::juce_wasmActive (active != 0); }
EXPORT int  nf_ui_typing()                                                                   { return juce::juce_wasmTyping(); }
EXPORT void nf_ui_clipboard (const char* text)                                               { juce::juce_wasmClipboard (juce::String::fromUTF8 (text)); }
EXPORT void nf_ui_midi_devices (const char* lines)
{
    juce::StringArray names; names.addLines (juce::String::fromUTF8 (lines)); names.removeEmptyStrings();
    juce::juce_wasmSetMidiDevices (names);
}
// Note von einem MIDI-Geraet: laeuft ueber die Klaviatur, damit die Taste auf dem Bildschirm mitgeht
EXPORT void nf_ui_note (int note, float vel) { if (vel > 0) proc->keyboardState.noteOn (1, note, vel); else proc->keyboardState.noteOff (1, note, 0.0f); }

//==============================================================================
// Klang
EXPORT void nf_audio_start (double sampleRate, int blockSize)
{
    createProcessor (juce::AudioProcessor::wrapperType_Undefined);
    proc->setPlayConfigDetails (0, 2, sampleRate, blockSize);
    proc->prepareToPlay (sampleRate, blockSize);
    block.setSize (2, blockSize);
}
EXPORT void nf_audio_params (int from, int count)                // die neuen Werte stehen schon in nf_param_values()
{
    const auto& ps = proc->getParameters();
    for (int i = from; i < from + count && i < ps.size(); ++i) ps[i]->setValueNotifyingHost (values[(size_t) i]);
}
EXPORT void nf_audio_midi (int status, int d1, int d2, int offset) { pending.addEvent (juce::MidiMessage (status, d1, d2), offset); }
EXPORT void nf_audio_preview (int phrase)                        { if (phrase >= 100) proc->auditionPad.store (phrase - 100); else proc->startPreview (phrase); }
EXPORT float* nf_audio_channel (int c)                           { return block.getWritePointer (c); }
EXPORT void nf_audio_render (int n)
{
    juce::AudioBuffer<float> part (block.getArrayOfWritePointers(), 2, n);
    proc->processBlock (part, pending);
    pending.clear();
}
EXPORT void nf_audio_collect()
{
    meters[0] = proc->outputLevel.load(); meters[1] = (float) proc->currentGateStep.load(); meters[2] = (float) proc->currentArpStep.load();
    meters[3] = (float) proc->scopeWritePos.load();
    for (int i = 0; i < drum::numPads; ++i) { meters[(size_t) (4 + i)] = (float) proc->drums.hits[(size_t) i].load(); meters[(size_t) (8 + drum::numPads + i)] = (float) proc->beatHits (i); }
    meters[(size_t) (4 + drum::numPads)] = (float) proc->currentBeatStep.load(); meters[(size_t) (5 + drum::numPads)] = (float) proc->currentSeqStep.load();
    meters[(size_t) (6 + drum::numPads)] = (float) proc->currentPattern.load(); meters[(size_t) (7 + drum::numPads)] = proc->performer.progress.load();
    std::copy (proc->scopeData.begin(), proc->scopeData.end(), meters.begin() + meterHead);
}

//==============================================================================
// Pruefung: ein Preset ohne Oberflaeche rechnen (browser/test)
EXPORT void nf_test_program (int preset) { proc->setCurrentProgram (preset); }
EXPORT int  nf_test_programs()           { return proc->getNumPrograms(); }
