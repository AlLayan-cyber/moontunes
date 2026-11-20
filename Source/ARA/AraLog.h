#pragma once

#include <juce_core/juce_core.h>

namespace moontune
{

// Diagnostic log of what the host does with MoonTune's ARA side (factory requested, document
// controller and roles created, regions and sample access). One small text file:
//   macOS:   ~/Library/Logs/MoonTune/MoonTune-ARA.log
//   Windows: %APPDATA%\MoonTune\MoonTune-ARA.log
// Safe from any thread; kept under ~1 MB.
struct AraLog
{
    static juce::File file()
    {
       #if JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                   .getChildFile ("Library/Logs/MoonTune/MoonTune-ARA.log");
       #else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("MoonTune/MoonTune-ARA.log");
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
        f.appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S ") + line + "\n", false, false, "\n");
    }
};

} // namespace moontune
