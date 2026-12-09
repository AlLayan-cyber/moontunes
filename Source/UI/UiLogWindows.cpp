// Raw Windows message log for UiLog (see UiLog.h). Compiled on every platform; empty elsewhere.
#include "UiLog.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>

namespace moontune
{
namespace
{
    HHOOK getMsgHook = nullptr, callWndHook = nullptr;
    int users = 0;

    bool isMoonTuneWindow (HWND h)
    {
        for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
            if (auto* c = juce::Desktop::getInstance().getComponent (i))
                if (auto* peer = c->getPeer())
                    if ((HWND) peer->getNativeHandle() == h)
                        return true;
        return false;
    }

    juce::String hwndInfo (HWND h)
    {
        if (h == nullptr) return "0";
        return juce::String::toHexString ((juce::pointer_sized_int) h) + (isMoonTuneWindow (h) ? " (MoonTune)" : "");
    }

    void logMessage (const char* what, HWND h, LPARAM lParam, bool withPoint)
    {
        if (! isMoonTuneWindow (h) && ! isMoonTuneWindow (GetFocus()))
            return;   // only messages for MoonTune's windows, or while MoonTune has the focus

        juce::String s = "WIN ";
        s << what << " hwnd " << hwndInfo (h);
        if (withPoint)
            s << " client (" << (int) (short) LOWORD (lParam) << ", " << (int) (short) HIWORD (lParam) << ")";
        s << "; focus " << hwndInfo (GetFocus()) << ", capture " << hwndInfo (GetCapture())
          << ", foreground " << hwndInfo (GetForegroundWindow())
          << ", extra 0x" << juce::String::toHexString ((juce::int64) (juce::uint32) GetMessageExtraInfo());
        UiLog::write (s);
    }

    juce::ComponentPeer* peerFor (HWND h)
    {
        for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
            if (auto* c = juce::Desktop::getInstance().getComponent (i))
                if (auto* peer = c->getPeer())
                    if ((HWND) peer->getNativeHandle() == h)
                        return peer;
        return nullptr;
    }

    // Before JUCE handles a button message: where JUCE would deliver it and the pointer state;
    // after it (posted, so it runs once the message is handled): the pointer state again.
    void logJuceState (const char* what, HWND h, LPARAM lParam)
    {
        if (auto* peer = peerFor (h))
        {
            RECT rc {};
            GetClientRect (h, &rc);
            UiLog::write (juce::String ("  before ") + what + ": "
                          + UiLog::peerHitState (*peer, { (int) (short) LOWORD (lParam), (int) (short) HIWORD (lParam) },
                                                 { (int) (rc.right - rc.left), (int) (rc.bottom - rc.top) })
                          + ";" + UiLog::mouseSourcesState());
            // Which window Windows reports at that point (JUCE checks this before delivering a click).
            POINT pt { (short) LOWORD (lParam), (short) HIWORD (lParam) };
            ClientToScreen (h, &pt);
            const HWND w = WindowFromPoint (pt);
            wchar_t cls[128] = {};
            GetClassNameW (w, cls, 127);
            DWORD pid = 0;
            GetWindowThreadProcessId (w, &pid);
            juce::String rel = w == h ? "this window" : IsChild (h, w) ? "child" : IsChild (w, h) ? "ANCESTOR" : "OTHER";
            UiLog::write (juce::String ("  window at point: ") + hwndInfo (w) + " class '" + juce::String (cls) + "' " + rel
                          + ", same process " + (pid == GetCurrentProcessId() ? "yes" : "no")
                          + ", visible " + (IsWindowVisible (w) ? "yes" : "no")
                          + ", exstyle 0x" + juce::String::toHexString ((int) GetWindowLongW (w, GWL_EXSTYLE)));
            juce::String tag (what);
            juce::MessageManager::callAsync ([tag] { UiLog::write ("  after " + tag + ":" + UiLog::mouseSourcesState()); });
        }
    }

    LRESULT CALLBACK getMsgProc (int code, WPARAM wParam, LPARAM lParam)
    {
        if (code == HC_ACTION && wParam == PM_REMOVE)
        {
            const auto* m = reinterpret_cast<const MSG*> (lParam);
            switch (m->message)
            {
                case WM_LBUTTONDOWN:   logMessage ("WM_LBUTTONDOWN", m->hwnd, m->lParam, true); logJuceState ("down", m->hwnd, m->lParam); break;
                case WM_LBUTTONUP:     logMessage ("WM_LBUTTONUP", m->hwnd, m->lParam, true); logJuceState ("up", m->hwnd, m->lParam); break;
                case WM_LBUTTONDBLCLK: logMessage ("WM_LBUTTONDBLCLK", m->hwnd, m->lParam, true); break;
                case WM_RBUTTONDOWN:   logMessage ("WM_RBUTTONDOWN", m->hwnd, m->lParam, true); break;
               #ifdef WM_POINTERDOWN
                case WM_POINTERDOWN:   logMessage ("WM_POINTERDOWN", m->hwnd, m->lParam, false); break;
                case WM_POINTERUP:     logMessage ("WM_POINTERUP", m->hwnd, m->lParam, false); break;
               #endif
                default: break;
            }
        }
        return CallNextHookEx (nullptr, code, wParam, lParam);
    }

    LRESULT CALLBACK callWndProc (int code, WPARAM wParam, LPARAM lParam)
    {
        if (code == HC_ACTION)
        {
            const auto* m = reinterpret_cast<const CWPSTRUCT*> (lParam);
            switch (m->message)
            {
                case WM_MOUSEACTIVATE:  logMessage ("WM_MOUSEACTIVATE", m->hwnd, m->lParam, false); break;
                case WM_SETFOCUS:       logMessage ("WM_SETFOCUS", m->hwnd, m->lParam, false); break;
                case WM_KILLFOCUS:      logMessage ("WM_KILLFOCUS", m->hwnd, m->lParam, false); break;
                case WM_CAPTURECHANGED: logMessage ("WM_CAPTURECHANGED", m->hwnd, m->lParam, false); break;
                case WM_CANCELMODE:     logMessage ("WM_CANCELMODE", m->hwnd, m->lParam, false); break;
                default: break;
            }
        }
        return CallNextHookEx (nullptr, code, wParam, lParam);
    }
}

void retainWindowsMessageLog()
{
    if (users++ == 0)
    {
        getMsgHook  = SetWindowsHookExW (WH_GETMESSAGE, getMsgProc, nullptr, GetCurrentThreadId());
        callWndHook = SetWindowsHookExW (WH_CALLWNDPROC, callWndProc, nullptr, GetCurrentThreadId());
    }
}

void releaseWindowsMessageLog()
{
    if (users > 0 && --users == 0)
    {
        if (getMsgHook != nullptr)  UnhookWindowsHookEx (getMsgHook);
        if (callWndHook != nullptr) UnhookWindowsHookEx (callWndHook);
        getMsgHook = callWndHook = nullptr;
    }
}

} // namespace moontune
#endif
