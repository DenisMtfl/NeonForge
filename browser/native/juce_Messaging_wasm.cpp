// Nachrichtenschleife im Browser: JavaScript ruft in jedem Bild juce_wasmPump() auf.
#include <deque>

namespace juce
{

static std::deque<MessageManager::MessageBase::Ptr>& wasmQueue()
{
    static std::deque<MessageManager::MessageBase::Ptr> queue;
    return queue;
}

void MessageManager::doPlatformSpecificInitialisation() {}
void MessageManager::doPlatformSpecificShutdown()       { wasmQueue().clear(); }
void MessageManager::broadcastMessage (const String&)   {}

bool MessageManager::postMessageToSystemQueue (MessageManager::MessageBase* const message)
{
    wasmQueue().push_back (message);
    return true;
}

void juce_wasmPump();
void juce_wasmPump()
{
    Timer::callPendingTimersSynchronously();

    for (auto n = wasmQueue().size(); n > 0 && ! wasmQueue().empty(); --n)     // neue Nachrichten kommen im naechsten Bild dran
    {
        const auto message = wasmQueue().front();
        wasmQueue().pop_front();
        message->messageCallback();
    }
}

namespace detail
{
bool dispatchNextMessageOnSystemQueue (bool)
{
    if (wasmQueue().empty()) return false;
    const auto message = wasmQueue().front();
    wasmQueue().pop_front();
    message->messageCallback();
    return true;
}
} // namespace detail

void LinuxEventLoop::registerFdCallback (int, std::function<void (int)>, short) {}
void LinuxEventLoop::unregisterFdCallback (int) {}

} // namespace juce
