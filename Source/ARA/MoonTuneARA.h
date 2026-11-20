#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AraLog.h"

#if JucePlugin_Enable_ARA

namespace moontune
{

// ARA 2 document controller. MoonTune reads the vocal straight from the host's audio events
// (no REC pass) and plays the edited result in their place; see MoonTuneAudioProcessor::pollAra().
// The notes and edits are stored with the plugin instance's state, so nothing extra is archived
// in the ARA document.
class MoonTuneDocumentController final : public juce::ARADocumentControllerSpecialisation
{
public:
    MoonTuneDocumentController (const ARA::PlugIn::PlugInEntry* entry,
                                const ARA::ARADocumentControllerHostInstance* instance)
        : ARADocumentControllerSpecialisation (entry, instance)
    {
        AraLog::write ("document controller created");
    }

protected:
    // Logged so a host that never assigns a role (or the audio) can be seen in the ARA log.
    juce::ARAPlaybackRenderer* doCreatePlaybackRenderer() override
    {
        AraLog::write ("host created a playback renderer");
        return ARADocumentControllerSpecialisation::doCreatePlaybackRenderer();
    }
    juce::ARAEditorRenderer* doCreateEditorRenderer() override
    {
        AraLog::write ("host created an editor renderer");
        return ARADocumentControllerSpecialisation::doCreateEditorRenderer();
    }
    // Content queries from the host (logged once per kind): MoonTune declares note analysis, the
    // notes themselves are kept per plug-in instance, so nothing is offered as ARA content yet.
    bool doIsAudioSourceContentAvailable (const ARA::PlugIn::AudioSource*, ARA::ARAContentType type) override
    {
        logOnce ("host asked for audio source content type " + juce::String ((int) type));
        return false;
    }
    bool doIsPlaybackRegionContentAvailable (const ARA::PlugIn::PlaybackRegion*, ARA::ARAContentType type) override
    {
        logOnce ("host asked for playback region content type " + juce::String ((int) type));
        return false;
    }
    void logOnce (const juce::String& line)
    {
        if (! logged.contains (line)) { logged.add (line); AraLog::write (line); }
    }
    juce::StringArray logged;

    juce::ARAEditorView* doCreateEditorView() override
    {
        AraLog::write ("host created an editor view");
        return ARADocumentControllerSpecialisation::doCreateEditorView();
    }

    bool doRestoreObjectsFromStream (juce::ARAInputStream& input, const juce::ARARestoreObjectsFilter*) noexcept override
    {
        return ! input.failed();
    }

    bool doStoreObjectsToStream (juce::ARAOutputStream&, const juce::ARAStoreObjectsFilter*) noexcept override
    {
        return true;
    }
};

} // namespace moontune

#endif
