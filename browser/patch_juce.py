"""Bereitet JUCE 8.0.4 fuer den Browser vor (Emscripten). Mehrfaches Ausfuehren schadet nicht.
Aufruf: python3 browser/patch_juce.py <JUCE-Ordner>

JUCE laeuft im Browser als "Linux" (Emscripten bringt eine Linux-aehnliche C-Bibliothek mit). Alles, was dort
X11, ALSA oder Threads braucht, ersetzen die Dateien in browser/native. Jede Aenderung haengt an __EMSCRIPTEN__."""
import sys, pathlib

root = pathlib.Path(sys.argv[1]) / 'modules'
MARK = '__EMSCRIPTEN__'

def patch(name, *pairs, everywhere=False):
    path = root / name
    raw = path.read_bytes().decode('utf-8')
    if MARK in raw: return
    crlf = '\r\n' in raw
    text = raw.replace('\r\n', '\n')
    for old, new in pairs:
        if old not in text: sys.exit(f'{name}: Stelle nicht gefunden, andere JUCE-Fassung?\n{old}')
        text = text.replace(old, new) if everywhere else text.replace(old, new, 1)
    path.write_bytes((text.replace('\n', '\r\n') if crlf else text).encode('utf-8'))
    print('angepasst:', name)

patch('juce_core/juce_core.cpp',
      (' #if ! (JUCE_ANDROID || JUCE_WASM)\n  #include <execinfo.h>', ' #if ! (JUCE_ANDROID || JUCE_WASM || defined (__EMSCRIPTEN__))\n  #include <execinfo.h>'))
patch('juce_core/system/juce_SystemStats.cpp', ('#if JUCE_ANDROID || JUCE_WASM', '#if JUCE_ANDROID || JUCE_WASM || defined (__EMSCRIPTEN__)'))
patch('juce_events/juce_events.cpp',
      (' #include "native/juce_Messaging_linux.cpp"', ' #ifdef __EMSCRIPTEN__\n  #include "juce_Messaging_wasm.cpp"\n #else\n  #include "native/juce_Messaging_linux.cpp"\n #endif'))
patch('juce_events/timers/juce_Timer.cpp',
      ('        if (! isThreadRunning())\n            startThread (Thread::Priority::high);',
       '       #ifndef __EMSCRIPTEN__\n        if (! isThreadRunning())\n            startThread (Thread::Priority::high);\n       #endif'),
      ('    void callTimersSynchronously()\n    {\n',
       '    void callTimersSynchronously()\n    {\n       #ifdef __EMSCRIPTEN__   // keine Threads: der Bildtakt des Browsers treibt die Timer an\n'
       '        const auto now = Time::getMillisecondCounter();\n        const auto elapsed = lastPump == 0 ? 0 : (int) (now - lastPump);\n        lastPump = now;\n'
       '        if (getTimeUntilFirstTimer (elapsed) > 0) return;\n       #endif\n'),
      ('    WaitableEvent callbackArrived;\n', '    WaitableEvent callbackArrived;\n    [[maybe_unused]] uint32 lastPump = 0;\n'))
patch('juce_graphics/colour/juce_PixelFormats.h',      # Bytefolge RGBA wie im Canvas
      ('#if JUCE_ANDROID', '#if JUCE_ANDROID || defined (__EMSCRIPTEN__)'), everywhere=True)
patch('juce_gui_basics/juce_gui_basics.cpp',
      (' #include "native/juce_XSymbols_linux.cpp"\n', '#ifdef __EMSCRIPTEN__\n #include "juce_Windowing_wasm.cpp"\n #include "native/juce_NativeMessageBox_linux.cpp"\n#else\n #include "native/juce_XSymbols_linux.cpp"\n'),
      (' #include "native/juce_FileChooser_linux.cpp"\n', ' #include "native/juce_FileChooser_linux.cpp"\n#endif\n'))
patch('juce_gui_extra/juce_gui_extra.cpp',
      ('#elif JUCE_LINUX || JUCE_BSD\n #include "native/juce_SystemTrayIcon_linux.cpp"', '#elif (JUCE_LINUX || JUCE_BSD) && ! defined (__EMSCRIPTEN__)\n #include "native/juce_SystemTrayIcon_linux.cpp"'),
      ('#elif JUCE_LINUX || JUCE_BSD\n JUCE_BEGIN_IGNORE', '#elif (JUCE_LINUX || JUCE_BSD) && ! defined (__EMSCRIPTEN__)\n JUCE_BEGIN_IGNORE'))
patch('juce_gui_extra/misc/juce_SystemTrayIconComponent.cpp',
      ('#if JUCE_WINDOWS || JUCE_LINUX || JUCE_BSD || JUCE_MAC', '#if (JUCE_WINDOWS || JUCE_LINUX || JUCE_BSD || JUCE_MAC) && ! defined (__EMSCRIPTEN__)'))
patch('juce_audio_devices/juce_audio_devices.cpp',
      ('  #include "native/juce_Midi_linux.cpp"', '  #ifdef __EMSCRIPTEN__\n   #include "juce_Midi_wasm.cpp"\n  #else\n   #include "native/juce_Midi_linux.cpp"\n  #endif'))
patch('juce_audio_processors/processors/juce_AudioPluginInstance.h',      # ungenutzte Vorlage, die neuere Clang-Fassungen ablehnen
      ('    template <size_t numLayouts>\n    AudioPluginInstance (const short channelLayoutList[numLayouts][2]) : AudioProcessor (channelLayoutList) {}\n',
       '   #ifndef __EMSCRIPTEN__\n    template <size_t numLayouts>\n    AudioPluginInstance (const short channelLayoutList[numLayouts][2]) : AudioProcessor (channelLayoutList) {}\n   #endif\n'))
patch('juce_gui_basics/juce_gui_basics.h', (' #if JUCE_GUI_BASICS_INCLUDE_XHEADERS', ' #if JUCE_GUI_BASICS_INCLUDE_XHEADERS && ! defined (__EMSCRIPTEN__)'))
