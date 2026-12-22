// MIDI im Browser: Web MIDI liegt in JavaScript und schickt die Noten direkt an die Klangerzeugung.
// JUCE bekommt hier nur die Geraetenamen, damit die Oberflaeche sie anzeigen kann.
namespace juce
{

static StringArray& wasmMidiNames() { static StringArray names; return names; }

void juce_wasmSetMidiDevices (const StringArray& names);
void juce_wasmSetMidiDevices (const StringArray& names) { wasmMidiNames() = names; }

class MidiInput::Pimpl {};

MidiInput::MidiInput (const String& deviceName, const String& deviceID) : deviceInfo (deviceName, deviceID) {}
MidiInput::~MidiInput() {}
void MidiInput::start() {}
void MidiInput::stop() {}

Array<MidiDeviceInfo> MidiInput::getAvailableDevices()
{
    Array<MidiDeviceInfo> devices;
    for (const auto& n : wasmMidiNames()) devices.add ({ n, n });
    return devices;
}

std::unique_ptr<MidiInput> MidiInput::openDevice (const String& id, MidiInputCallback*)
{
    if (! wasmMidiNames().contains (id)) return {};
    return std::unique_ptr<MidiInput> (new MidiInput (id, id));
}

MidiDeviceInfo MidiInput::getDefaultDevice()                                              { return {}; }
std::unique_ptr<MidiInput> MidiInput::createNewDevice (const String&, MidiInputCallback*) { return {}; }
StringArray MidiInput::getDevices()                                                       { return wasmMidiNames(); }
int MidiInput::getDefaultDeviceIndex()                                                    { return 0; }
std::unique_ptr<MidiInput> MidiInput::openDevice (int, MidiInputCallback*)                { return {}; }

class MidiOutput::Pimpl {};

MidiOutput::~MidiOutput() {}
void MidiOutput::sendMessageNow (const MidiMessage&) {}
Array<MidiDeviceInfo> MidiOutput::getAvailableDevices()                 { return {}; }
MidiDeviceInfo MidiOutput::getDefaultDevice()                           { return {}; }
std::unique_ptr<MidiOutput> MidiOutput::openDevice (const String&)      { return {}; }
std::unique_ptr<MidiOutput> MidiOutput::createNewDevice (const String&) { return {}; }
StringArray MidiOutput::getDevices()                                    { return {}; }
int MidiOutput::getDefaultDeviceIndex()                                 { return 0; }
std::unique_ptr<MidiOutput> MidiOutput::openDevice (int)                { return {}; }

MidiDeviceListConnection MidiDeviceListConnection::make (std::function<void()> cb)
{
    auto& broadcaster = MidiDeviceListConnectionBroadcaster::get();
    return { &broadcaster, broadcaster.add (std::move (cb)) };
}

} // namespace juce
