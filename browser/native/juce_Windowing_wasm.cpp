// JUCE-Fenster im Browser: jedes Fenster (Hauptfenster, Auswahllisten, Werteanzeigen) ist ein <canvas>.
// Gezeichnet wird mit dem Software-Renderer von JUCE in ein Bild im WebAssembly-Speicher, von dem immer nur die
// geaenderten Rechtecke ins Canvas wandern. Die Gegenstuecke zu Module.nf... stehen in browser/page/app.js.
#include <emscripten.h>
#include <iostream>
#include <set>

namespace juce
{

struct WindowUtilsInternal { inline static int numAlwaysOnTopPeers = 0; };
bool WindowUtils::areThereAnyAlwaysOnTopWindows() { return WindowUtilsInternal::numAlwaysOnTopPeers > 0; }

//==============================================================================
namespace wasmState
{
    static constexpr double renderScale = 2.0;             // fest: passt pixelgenau zum doppelt aufgeloesten Glas-Hintergrund
    static Rectangle<int> screen { 0, 0, 1100, 852 };      // sichtbare Seite in Koordinaten der Oberflaeche
    static Point<float> mouse, mouseOffset;                // der Zeiger laesst sich nicht versetzen, darum ein Versatz
    static bool pageActive = true;
    static std::set<int> keysDown;
    static String clipboard;
}

//==============================================================================
class WasmComponentPeer final : public ComponentPeer
{
public:
    WasmComponentPeer (Component& c, int flags) : ComponentPeer (c, flags), id (nextId++), transparent (! c.isOpaque())
    {
        getPeers().add (this);
        if (c.isAlwaysOnTop()) { onTop = true; ++WindowUtilsInternal::numAlwaysOnTopPeers; }
        getNativeRealtimeModifiers = [] { return ModifierKeys::currentModifiers; };
        EM_ASM ({ Module.nfWindow ($0, $1, $2); }, id, transparent, (flags & windowIgnoresMouseClicks) != 0);
    }

    ~WasmComponentPeer() override
    {
        getPeers().removeFirstMatchingValue (this);
        if (onTop) --WindowUtilsInternal::numAlwaysOnTopPeers;
        EM_ASM ({ Module.nfClose ($0); }, id);
        if (focused == this)
        {
            focused = nullptr;
            if (auto* main = getPeers().getFirst()) main->grabFocus();
        }
    }

    static Array<WasmComponentPeer*>& getPeers() { static Array<WasmComponentPeer*> peers; return peers; }
    static WasmComponentPeer* find (int wanted) { for (auto* p : getPeers()) if (p->id == wanted) return p; return nullptr; }
    static WasmComponentPeer* getFocused()      { return focused; }

    void* getNativeHandle() const override { return reinterpret_cast<void*> ((pointer_sized_int) id); }
    StringArray getAvailableRenderingEngines() override { return { "Software Renderer" }; }

    //==============================================================================
    void setBounds (const Rectangle<int>& r, bool nowFullScreen) override
    {
        const auto next = r.withSize (jmax (1, r.getWidth()), jmax (1, r.getHeight()));
        fullScreen = nowFullScreen;
        if (next == bounds) return;
        const bool sized = next.getWidth() != bounds.getWidth() || next.getHeight() != bounds.getHeight();
        bounds = next;
        if (sized) { image = Image(); dirty.clear(); dirty.add (bounds.withZeroOrigin()); }
        EM_ASM ({ Module.nfPlace ($0, $1, $2, $3, $4, $5); }, id, bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(), wasmState::renderScale);
        const WeakReference<Component> alive (&component);
        handleMovedOrResized();
    }
    Rectangle<int> getBounds() const override                        { return bounds; }
    Point<float> localToGlobal (Point<float> p) override             { return p + bounds.getPosition().toFloat(); }
    Point<float> globalToLocal (Point<float> p) override             { return p - bounds.getPosition().toFloat(); }
    using ComponentPeer::localToGlobal;
    using ComponentPeer::globalToLocal;

    void setVisible (bool v) override                                { visible = v; EM_ASM ({ Module.nfShow ($0, $1); }, id, v); }
    void setTitle (const String&) override                           {}
    void setMinimised (bool) override                                {}
    bool isMinimised() const override                                { return false; }
    bool isShowing() const override                                  { return visible; }
    void setFullScreen (bool) override                               {}
    bool isFullScreen() const override                               { return fullScreen; }
    void setIcon (const Image&) override                             {}
    OptionalBorderSize getFrameSizeIfPresent() const override        { return OptionalBorderSize { BorderSize<int>() }; }
    BorderSize<int> getFrameSize() const override                    { return {}; }
    bool setAlwaysOnTop (bool) override                              { return true; }
    void setAlpha (float a) override                                 { EM_ASM ({ Module.nfAlpha ($0, $1); }, id, a); }
    double getPlatformScaleFactor() const noexcept override          { return wasmState::renderScale; }

    bool contains (Point<int> p, bool) const override
    {
        if (! bounds.withZeroOrigin().contains (p)) return false;
        const auto global = p + bounds.getPosition();                // liegt ein spaeter geoeffnetes Fenster darueber?
        for (int i = getPeers().size(); --i >= 0;)
        {
            auto* other = getPeers()[i];
            if (other == this) break;
            if (other->visible && other->bounds.contains (global) && (other->styleFlags & windowIgnoresMouseClicks) == 0) return false;
        }
        return true;
    }

    //==============================================================================
    void toFront (bool makeActive) override
    {
        EM_ASM ({ Module.nfRaise ($0); }, id);
        if (makeActive) grabFocus();
        handleBroughtToFront();
    }
    void toBehind (ComponentPeer*) override {}

    bool isFocused() const override { return focused == this; }
    void grabFocus() override
    {
        if (focused == this) return;
        auto* before = std::exchange (focused, this);
        if (before != nullptr) before->handleFocusLoss();
        if (focused == this) handleFocusGain();
    }
    void textInputRequired (Point<int>, TextInputTarget&) override { EM_ASM ({ Module.nfText (1); }); }
    void dismissPendingTextInput() override                        { EM_ASM ({ Module.nfText (0); }); }

    //==============================================================================
    void repaint (const Rectangle<int>& area) override { dirty.add (area.getIntersection (bounds.withZeroOrigin())); }

    void performAnyPendingRepaintsNow() override
    {
        if (dirty.isEmpty() || ! visible) return;
        const int scale = (int) wasmState::renderScale, W = bounds.getWidth() * scale, H = bounds.getHeight() * scale;
        if (image.isNull()) image = Image (std::make_unique<SoftwareImageType>()->create (Image::ARGB, W, H, true));

        RectangleList<int> region;
        for (const auto& r : dirty) region.add (r * scale);
        dirty.clear();
        region.consolidate();
        if (transparent) for (const auto& r : region) image.clear (r);

        {
            auto context = component.getLookAndFeel().createGraphicsContext (image, {}, region);
            context->addTransform (AffineTransform::scale ((float) wasmState::renderScale));
            handlePaint (*context);
        }

        const Image::BitmapData pixels (image, Image::BitmapData::readOnly);
        for (const auto& r : region)
            EM_ASM ({ Module.nfBlit ($0, $1, $2, $3, $4, $5, $6, $7); }, id, pixels.data, W, H, r.getX(), r.getY(), r.getWidth(), r.getHeight());
    }

    void frame()
    {
        callVBlankListeners (Time::getMillisecondCounterHiRes() / 1000.0);
        performAnyPendingRepaintsNow();
    }

private:
    inline static int nextId = 1;
    inline static WasmComponentPeer* focused = nullptr;
    const int id;
    const bool transparent;
    bool visible = false, fullScreen = false, onTop = false;
    Rectangle<int> bounds;
    Image image;
    RectangleList<int> dirty;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WasmComponentPeer)
};

ComponentPeer* Component::createNewPeer (int styleFlags, void*) { return new WasmComponentPeer (*this, styleFlags); }

//==============================================================================
// Einstiege fuer browser/bridge.cpp
void juce_wasmFrame();
void juce_wasmFrame()
{
    const auto peers = WasmComponentPeer::getPeers();
    for (auto* p : peers) if (WasmComponentPeer::getPeers().contains (p)) p->frame();
}

void juce_wasmScreen (int w, int h);
void juce_wasmScreen (int w, int h)
{
    wasmState::screen = { 0, 0, jmax (1, w), jmax (1, h) };
    const_cast<Displays&> (Desktop::getInstance().getDisplays()).refresh();
}

static ModifierKeys wasmModifiers (int flags)      // Bits: 1 Umschalt, 2 Strg, 4 Alt, 8 Cmd, 16 links, 32 rechts, 64 Mitte
{
    int f = 0;
    if (flags & 1)  f |= ModifierKeys::shiftModifier;
    if (flags & 2)  f |= ModifierKeys::ctrlModifier;
    if (flags & 4)  f |= ModifierKeys::altModifier;
    if (flags & 8)  f |= ModifierKeys::commandModifier;    // "Cmd" am Mac wirkt wie Strg
    if (flags & 16) f |= ModifierKeys::leftButtonModifier;
    if (flags & 32) f |= ModifierKeys::rightButtonModifier;
    if (flags & 64) f |= ModifierKeys::middleButtonModifier;
    return ModifierKeys (f);
}

void juce_wasmMouse (int window, float x, float y, int flags, int touch);
void juce_wasmMouse (int window, float x, float y, int flags, int touch)      // touch: -1 Maus, sonst Nummer des Fingers
{
    auto* peer = WasmComponentPeer::find (window);
    if (peer == nullptr) return;
    const auto mods = wasmModifiers (flags);
    if (mods.isAnyMouseButtonDown() && ! peer->isFocused() && (peer->getStyleFlags() & ComponentPeer::windowIgnoresKeyPresses) == 0) peer->grabFocus();
    ModifierKeys::currentModifiers = mods;
    if (touch < 0)
    {
        if (! mods.isAnyMouseButtonDown()) wasmState::mouseOffset = {};
        wasmState::mouse = Point<float> (x, y) + wasmState::mouseOffset;
    }
    const auto global = touch < 0 ? wasmState::mouse : Point<float> (x, y);
    peer->handleMouseEvent (touch < 0 ? MouseInputSource::InputSourceType::mouse : MouseInputSource::InputSourceType::touch, peer->globalToLocal (global),
                            mods, MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, Time::currentTimeMillis(), {}, jmax (0, touch));
}

void juce_wasmTouchEnd (int window, int touch);
void juce_wasmTouchEnd (int window, int touch)          // Finger weg: nichts bleibt "unter der Maus"
{
    if (auto* peer = WasmComponentPeer::find (window))
        peer->handleMouseEvent (MouseInputSource::InputSourceType::touch, MouseInputSource::offscreenMousePos, ModifierKeys::currentModifiers.withoutMouseButtons(),
                                MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, Time::currentTimeMillis(), {}, touch);
}

void juce_wasmWheel (int window, float x, float y, float dx, float dy, bool smooth);
void juce_wasmWheel (int window, float x, float y, float dx, float dy, bool smooth)
{
    if (auto* peer = WasmComponentPeer::find (window))
    {
        MouseWheelDetails wheel;
        wheel.deltaX = dx; wheel.deltaY = dy; wheel.isReversed = false; wheel.isSmooth = smooth; wheel.isInertial = false;
        peer->handleMouseWheel (MouseInputSource::InputSourceType::mouse, peer->globalToLocal (Point<float> (x, y)), Time::currentTimeMillis(), wheel);
    }
}

bool juce_wasmKey (bool down, int code, int character, int flags);
bool juce_wasmKey (bool down, int code, int character, int flags)
{
    auto* peer = WasmComponentPeer::getFocused();
    const auto before = ModifierKeys::currentModifiers;
    ModifierKeys::currentModifiers = wasmModifiers (flags).withFlags (before.withOnlyMouseButtons().getRawFlags());
    if (code != 0) { if (down) wasmState::keysDown.insert (code); else wasmState::keysDown.erase (code); }
    if (peer == nullptr) return false;
    if (before != ModifierKeys::currentModifiers) peer->handleModifierKeysChange();
    if (code == 0) return false;
    bool used = peer->handleKeyUpOrDown (down);
    if (down) used = peer->handleKeyPress (code, (juce_wchar) character) || used;
    return used;
}

void juce_wasmActive (bool active);
void juce_wasmActive (bool active)          // Seite bekommt oder verliert den Fokus
{
    wasmState::pageActive = active;
    if (active) return;
    const auto keys = std::exchange (wasmState::keysDown, {});
    ModifierKeys::currentModifiers = {};
    if (auto* peer = WasmComponentPeer::getFocused(); peer != nullptr && ! keys.empty()) peer->handleKeyUpOrDown (false);
}

bool juce_wasmTyping();
bool juce_wasmTyping()                      // steht der Cursor in einem Textfeld?
{
    auto* peer = WasmComponentPeer::getFocused();
    return peer != nullptr && peer->findCurrentTextInputTarget() != nullptr;
}

void juce_wasmClipboard (const String& text);
void juce_wasmClipboard (const String& text) { wasmState::clipboard = text; }

//==============================================================================
JUCE_API bool JUCE_CALLTYPE Process::isForegroundProcess()    { return wasmState::pageActive; }
JUCE_API void JUCE_CALLTYPE Process::makeForegroundProcess()  {}
JUCE_API void JUCE_CALLTYPE Process::hide()                   {}

void Desktop::setKioskComponent (Component*, bool, bool) {}

void Displays::findDisplays (float)
{
    Display d;
    d.isMain = true;
    d.totalArea = d.userArea = wasmState::screen;
    d.topLeftPhysical = {};
    d.scale = wasmState::renderScale;
    d.dpi = 96.0 * d.scale;
    d.verticalFrequencyHz = 60.0;
    displays.clear();
    displays.add (d);
}

bool Desktop::canUseSemiTransparentWindows() noexcept { return true; }

class Desktop::NativeDarkModeChangeDetectorImpl {};
std::unique_ptr<Desktop::NativeDarkModeChangeDetectorImpl> Desktop::createNativeDarkModeChangeDetectorImpl() { return std::make_unique<NativeDarkModeChangeDetectorImpl>(); }
bool Desktop::isDarkModeActive() const                              { return true; }
void Desktop::setScreenSaverEnabled (bool)                          {}
bool Desktop::isScreenSaverEnabled()                                { return true; }
double Desktop::getDefaultMasterScale()                             { return 1.0; }
Desktop::DisplayOrientation Desktop::getCurrentOrientation() const  { return upright; }
void Desktop::allowedOrientationsChanged()                          {}

bool detail::MouseInputSourceList::addSource()                      { return false; }
bool detail::MouseInputSourceList::canUseTouch() const              { return true; }
Point<float> MouseInputSource::getCurrentRawMousePosition()         { return wasmState::mouse; }
void MouseInputSource::setRawMousePosition (Point<float> p)         { wasmState::mouseOffset += p - wasmState::mouse; wasmState::mouse = p; }

//==============================================================================
class MouseCursor::PlatformSpecificHandle
{
public:
    explicit PlatformSpecificHandle (MouseCursor::StandardCursorType t) : name (cssName (t)) {}
    explicit PlatformSpecificHandle (const detail::CustomMouseCursorInfo&) {}
    static void showInWindow (PlatformSpecificHandle* handle, ComponentPeer*)
    {
        EM_ASM ({ Module.nfCursor (UTF8ToString ($0)); }, handle != nullptr ? handle->name : "default");
    }

private:
    static const char* cssName (MouseCursor::StandardCursorType t)
    {
        switch (t)
        {
            case NoCursor:                      return "none";
            case WaitCursor:                    return "wait";
            case IBeamCursor:                   return "text";
            case CrosshairCursor:               return "crosshair";
            case CopyingCursor:                 return "copy";
            case PointingHandCursor:            return "pointer";
            case DraggingHandCursor:            return "grab";
            case LeftRightResizeCursor:
            case LeftEdgeResizeCursor:
            case RightEdgeResizeCursor:         return "ew-resize";
            case UpDownResizeCursor:
            case TopEdgeResizeCursor:
            case BottomEdgeResizeCursor:        return "ns-resize";
            case UpDownLeftRightResizeCursor:   return "move";
            case TopLeftCornerResizeCursor:
            case BottomRightCornerResizeCursor: return "nwse-resize";
            case TopRightCornerResizeCursor:
            case BottomLeftCornerResizeCursor:  return "nesw-resize";
            case ParentCursor:
            case NormalCursor:
            case NumStandardCursorTypes:        break;
        }
        return "default";
    }
    const char* name = "default";
};

//==============================================================================
bool DragAndDropContainer::performExternalDragDropOfFiles (const StringArray&, bool, Component*, std::function<void()>) { return false; }
bool DragAndDropContainer::performExternalDragDropOfText (const String&, Component*, std::function<void()>)            { return false; }

void SystemClipboard::copyTextToClipboard (const String& text)
{
    wasmState::clipboard = text;
    EM_ASM ({ Module.nfCopy (UTF8ToString ($0)); }, text.toRawUTF8());
}
String SystemClipboard::getTextFromClipboard()   { return wasmState::clipboard; }

bool KeyPress::isKeyCurrentlyDown (int code)     { return wasmState::keysDown.count (code) > 0; }
void LookAndFeel::playAlertSound()               {}
Image detail::WindowingHelpers::createIconForFile (const File&) { return {}; }

bool FileChooser::isPlatformDialogAvailable()    { return false; }
std::shared_ptr<FileChooser::Pimpl> FileChooser::showPlatformDialog (FileChooser&, int, FilePreviewComponent*) { return {}; }

//==============================================================================
// Tastencodes: dieselben Zahlen wie unter Linux, app.js uebersetzt event.key in diese Werte
static constexpr int ext = 0x10000000;
const int KeyPress::spaceKey = 0x20,  KeyPress::returnKey = 0x0d, KeyPress::escapeKey = 0x1b, KeyPress::backspaceKey = 0x08, KeyPress::tabKey = 0x09;
const int KeyPress::leftKey = 0x51 | ext, KeyPress::upKey = 0x52 | ext, KeyPress::rightKey = 0x53 | ext, KeyPress::downKey = 0x54 | ext;
const int KeyPress::pageUpKey = 0x55 | ext, KeyPress::pageDownKey = 0x56 | ext, KeyPress::endKey = 0x57 | ext, KeyPress::homeKey = 0x50 | ext;
const int KeyPress::insertKey = 0x63 | ext, KeyPress::deleteKey = 0xff | ext;
#define NF_F(n) const int KeyPress::F##n##Key = (0xbd + n) | ext;
NF_F (1) NF_F (2) NF_F (3) NF_F (4) NF_F (5) NF_F (6) NF_F (7) NF_F (8) NF_F (9) NF_F (10) NF_F (11) NF_F (12)
NF_F (13) NF_F (14) NF_F (15) NF_F (16) NF_F (17) NF_F (18) NF_F (19) NF_F (20) NF_F (21) NF_F (22) NF_F (23) NF_F (24)
NF_F (25) NF_F (26) NF_F (27) NF_F (28) NF_F (29) NF_F (30) NF_F (31) NF_F (32) NF_F (33) NF_F (34) NF_F (35)
#undef NF_F
const int KeyPress::numberPad0 = 0xb0 | ext, KeyPress::numberPad1 = 0xb1 | ext, KeyPress::numberPad2 = 0xb2 | ext, KeyPress::numberPad3 = 0xb3 | ext;
const int KeyPress::numberPad4 = 0xb4 | ext, KeyPress::numberPad5 = 0xb5 | ext, KeyPress::numberPad6 = 0xb6 | ext, KeyPress::numberPad7 = 0xb7 | ext;
const int KeyPress::numberPad8 = 0xb8 | ext, KeyPress::numberPad9 = 0xb9 | ext, KeyPress::numberPadAdd = 0xab | ext, KeyPress::numberPadSubtract = 0xad | ext;
const int KeyPress::numberPadMultiply = 0xaa | ext, KeyPress::numberPadDivide = 0xaf | ext, KeyPress::numberPadSeparator = 0xac | ext;
const int KeyPress::numberPadDecimalPoint = 0xae | ext, KeyPress::numberPadEquals = 0xbd | ext, KeyPress::numberPadDelete = 0x9f | ext;
const int KeyPress::playKey = 0x1000 | ext, KeyPress::stopKey = 0x1001 | ext, KeyPress::fastForwardKey = 0x1002 | ext, KeyPress::rewindKey = 0x1003 | ext;

} // namespace juce
