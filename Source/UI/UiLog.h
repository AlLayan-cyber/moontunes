#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <typeinfo>

namespace moontune
{

// Diagnostic log of clicks and keyboard focus in the editor window, to find out why some clicks
// do not reach MoonTune's buttons inside a host (seen in Fender Studio Pro on Windows: a click on
// a tool button or a note sometimes does nothing, the next click on the same spot works).
// It records, with milliseconds:
//   - Windows messages for the plug-in window: mouse button down / up, mouse-activate, set / kill
//     focus (Windows only, from a hook on the UI thread, before JUCE sees them);
//   - what JUCE delivered: mouse down / up and the component under the mouse;
//   - what the editor did with it (tool button clicked, tool changed).
// One small text file next to the ARA log:
//   macOS:   ~/Library/Logs/MoonTune/MoonTune-UI.log
//   Windows: %APPDATA%\MoonTune\MoonTune-UI.log
// Only clicks and focus changes are written (no mouse moves), and the file is kept under 1 MB.
// Windows: thread hooks on the UI thread that log the raw Windows messages (UiLogWindows.cpp).
void retainWindowsMessageLog();
void releaseWindowsMessageLog();

struct UiLog
{
    static juce::File file()
    {
       #if JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                   .getChildFile ("Library/Logs/MoonTune/MoonTune-UI.log");
       #else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("MoonTune/MoonTune-UI.log");
       #endif
    }

    static void write (const juce::String& line)
    {
        static juce::CriticalSection lock;
        const juce::ScopedLock sl (lock);
        auto f = file();
        f.getParentDirectory().createDirectory();
        if (f.getSize() > 1024 * 1024)
            f.deleteFile();
        const auto now = juce::Time::getCurrentTime();
        f.appendText (now.formatted ("%Y-%m-%d %H:%M:%S.") + juce::String (now.getMilliseconds()).paddedLeft ('0', 3)
                          + " " + line + "\n", false, false, "\n");
    }

    // JUCE's view of the mouse: what each pointer source thinks is pressed and under it, and modal state.
    static juce::String mouseSourcesState()
    {
        juce::String s;
        for (auto& ms : juce::Desktop::getInstance().getMouseSources())
        {
            const auto type = ms.getType() == juce::MouseInputSource::InputSourceType::mouse ? "mouse"
                            : ms.getType() == juce::MouseInputSource::InputSourceType::touch ? "touch" : "pen";
            s << " [" << type << ms.getIndex() << (ms.isDragging() ? " DRAGGING" : " up")
              << " at " << ms.getScreenPosition().toString() << " over " << describe (ms.getComponentUnderMouse()) << "]";
        }
        s << " modal " << juce::Component::getNumCurrentlyModalComponents();
        if (auto* m = juce::Component::getCurrentlyModalComponent())
            s << " (" << describe (m) << ")";
        s << ", mods down " << (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() ? "yes" : "no");
        return s;
    }

    // Where JUCE would deliver a click at a point given in the peer's client area (physical pixels).
    static juce::String peerHitState (juce::ComponentPeer& peer, juce::Point<int> clientPhysical, juce::Point<int> clientSizePhysical)
    {
        auto& comp = peer.getComponent();
        const auto scale = peer.getPlatformScaleFactor();
        const auto local = clientPhysical.toFloat() / (float) scale;
        juce::String s;
        s << "peer comp " << describe (&comp) << " bounds " << comp.getBounds().toString()
          << ", peer bounds " << peer.getBounds().toString()
          << ", client " << clientSizePhysical.toString() << " px, platform scale " << scale
          << ", desktop scale " << juce::Desktop::getInstance().getGlobalScaleFactor()
          << ", transform " << (comp.getTransform().isIdentity() ? "none" : "yes")
          << "; click local " << local.toString()
          << (comp.contains (local) ? " inside" : " OUTSIDE")
          << ", component there " << describe (comp.getComponentAt (local));
        if (comp.getNumChildComponents() > 0)
        {
            auto* first = comp.getChildComponent (0);
            s << ", child0 " << describe (first) << " bounds " << first->getBounds().toString()
              << (first->getTransform().isIdentity() ? "" : " transformed");
        }
        return s;
    }

    static juce::String describe (const juce::Component* c)
    {
        if (c == nullptr)
            return "(none)";
        auto name = c->getName();
        if (name.isEmpty())
            if (auto* b = dynamic_cast<const juce::Button*> (c))
                name = b->getButtonText();
        if (name.isEmpty())
            name = c->getComponentID();
        auto type = juce::String (typeid (*c).name()).fromLastOccurrenceOf (" ", false, false)
                                                     .fromLastOccurrenceOf (":", false, false);
        return type + (name.isNotEmpty() ? " '" + name + "'" : juce::String());
    }
};

// Logs every mouse down / up JUCE delivers anywhere in the process's JUCE windows, and keyboard
// focus changes, while an editor is open.
class UiEventLogger final : private juce::MouseListener,
                            private juce::FocusChangeListener
{
public:
    explicit UiEventLogger (juce::Component& ownerToWatch) : owner (ownerToWatch)
    {
        juce::Desktop::getInstance().addGlobalMouseListener (this);
        juce::Desktop::getInstance().addFocusChangeListener (this);
       #if JUCE_WINDOWS
        retainWindowsMessageLog();
       #endif
        UiLog::write ("editor opened");
    }

    ~UiEventLogger() override
    {
        juce::Desktop::getInstance().removeGlobalMouseListener (this);
        juce::Desktop::getInstance().removeFocusChangeListener (this);
       #if JUCE_WINDOWS
        releaseWindowsMessageLog();
       #endif
        UiLog::write ("editor closed");
    }

private:
    juce::Component& owner;

    juce::String where (const juce::MouseEvent& e) const
    {
        const auto p = e.getScreenPosition();
        auto* under = e.eventComponent != nullptr ? e.eventComponent->getComponentAt (e.eventComponent->getLocalPoint (nullptr, p))
                                                  : nullptr;
        juce::String s = "at " + p.toString() + " to " + UiLog::describe (e.eventComponent);
        if (under != nullptr && under != e.eventComponent)
            s << " (under mouse: " << UiLog::describe (under) << ")";
        s << (owner.isParentOf (e.eventComponent) || e.eventComponent == &owner ? "" : " [outside MoonTune editor]");
        return s;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        UiLog::write ("JUCE mouse down " + where (e) + ", clicks " + juce::String (e.getNumberOfClicks())
                      + (e.mods.isRightButtonDown() ? ", right" : ""));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        UiLog::write ("JUCE mouse up " + where (e) + (e.mouseWasDraggedSinceMouseDown() ? ", dragged" : ""));
    }

    void globalFocusChanged (juce::Component* c) override
    {
        UiLog::write ("JUCE keyboard focus -> " + UiLog::describe (c));
    }

    JUCE_DECLARE_NON_COPYABLE (UiEventLogger)
};

} // namespace moontune
