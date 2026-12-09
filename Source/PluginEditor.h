#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "UI/MoonLookAndFeel.h"
#include "UI/NoteGridView.h"
#include "UI/UiLog.h"
#include "UI/NoteInspector.h"
#include "UI/LevelMeter.h"
#include "UI/ScaleToolbar.h"
#include "UI/OverviewBar.h"
#include "Music/ScaleCorrector.h"

namespace moontune
{

class MoonTuneAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit MoonTuneAudioProcessorEditor (MoonTuneAudioProcessor&);
    ~MoonTuneAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    // Embedded into (or moved between) host windows: paint everything once, the host may show stale pixels.
    void parentHierarchyChanged() override;
    void useGdiRendererOnWindows();

    static constexpr int defaultWidth = 1280, defaultHeight = 760;
    static constexpr int minWidth = 1200, minHeight = 560, maxWidth = 3840, maxHeight = 2160;

    NoteGridView& getGridView() noexcept { return grid; }
    NoteInspector& getInspector() noexcept { return inspector; }
    juce::String getStatusText() const { return statusLabel.getText(); }

    // Exposed for tests: one UI refresh tick (normally run by the timer).
    void refreshFromProcessor() { timerCallback(); }
    void applyCorrectionForTesting (const ScaleCorrector::Settings&, bool selectedOnly);

    // Live Correct Pitch session (also used by tests): begin, preview any number of times, end.
    void beginCorrectionPreview();
    void previewCorrection (const ScaleCorrector::Settings&, bool selectedOnly);
    void endCorrectionPreview (bool keep);
    OverviewBar& getOverview() noexcept { return overview; }

private:
    void timerCallback() override;
    void restoreView();
    void storeView (const NoteGridView::View&);
    void analyseKey();
    void showCorrectPitch();
    void applyCorrection (const ScaleCorrector::Settings&, bool selectedOnly);
    void removeCorrection (bool selectedOnly);
    void updateUndoButtons();
    void updateFollow();
    void updateEngineButtons (int engine);

    MoonTuneAudioProcessor& processor;
    MoonLookAndFeel lookAndFeel;

    // Logic Pro on recent macOS can stop delivering mouse clicks to a plug-in view after the window
    // is moved, until the view paints again (seen even with Apple's own AUs; JUCE forum "macOS Tahoe /
    // Logic X: Mouse not respond after moving Window"). A one-pixel transparent component repainted
    // on every UI tick keeps the view painting, so clicks keep arriving.
    struct KeepAlive final : juce::Component
    {
        KeepAlive() { setInterceptsMouseClicks (false, false); setOpaque (false); }
        void paint (juce::Graphics& g) override { g.setColour (juce::Colours::transparentBlack); g.fillRect (0, 0, 1, 1); }
    } keepAlive;

    // Windows: JUCE 8 (8.0.10 - 8.0.15) turns repaint() requests into WM_PAINT only from its vblank thread. In a
    // host's plug-in window (Fender Studio Pro) those vblank callbacks do not arrive, so clicks were
    // handled (the host saw the parameter change) but the window kept showing the old picture until
    // the next mouse event or until it was minimised. This pump hands pending repaints to Windows
    // itself, 60 times a second; when vblank works it finds nothing to do.
    struct RepaintPump final : juce::Timer
    {
        juce::Component& owner;
        explicit RepaintPump (juce::Component& c) : owner (c) {}
        void timerCallback() override
        {
            if (auto* peer = owner.getPeer())
                peer->performAnyPendingRepaintsNow();
        }
    } repaintPump { *this };

    UiEventLogger uiLogger { *this };
    // Hover hints for the buttons and knobs (without a tooltip window JUCE never shows them); a
    // child of the editor so it lives inside the plug-in window in every host.
    juce::TooltipWindow tooltipWindow { this, 600 };   // MoonTune-UI.log: clicks and focus (see UiLog.h)

    juce::TextButton recButton { "REC" }, clearButton { "CLEAR" }, undoButton { "UNDO" }, redoButton { "REDO" },
                     keyButton { "ANALYZE KEY" }, correctButton { "CORRECT PITCH" };
    juce::ToggleButton bypassButton { "A/B" };
    juce::Slider outputGainSlider;
    juce::Label outputGainLabel;
    LevelMeter meter;
    juce::Label statusLabel;
    ScaleToolbar scaleToolbar;
    NoteGridView grid;
    NoteInspector inspector;

    // Navigation / engine bar
    juce::Label engineLabel, gridLabel;
    juce::TextButton cleanButton { "HARMONY CLEAN" }, trueVoiceButton { "TRUE VOICE" }, hybridButton { "HYBRID" };
    std::unique_ptr<juce::ParameterAttachment> engineAttachment;
    juce::ComboBox gridBox, refBox;
    juce::StringArray refNames;
    juce::uint64 refShownChanges = 0;
    void updateReference();
    juce::ToggleButton tripletButton { "3" }, followButton { "FOLLOW" }, auditionButton { "AUDITION" };
    juce::TextButton showAllButton { "SHOW ALL" };
    juce::TextButton editToolButton { "EDIT" }, splitToolButton { "SPLIT" }, gainToolButton { "GAIN" },
                     pencilToolButton { "PENCIL" };
    juce::ToggleButton waveButton { "WAVE" };
    juce::TextButton playButton { "PLAY" }, breathButton { "BREATH" };
    double locator = -1.0;          // play-from marker set by a ruler click (-1 = play from the DAW cursor)
    double locatorHostPos = -1.0;   // DAW cursor when the marker was set
    double playStartSeconds = -1.0; // where Space / PLAY last started the DAW (Stop goes back there)
    double lastPlayheadForLocator = -1.0;
    void playFrom (double seconds);
    void togglePlay();
    void playOnce (double seconds);
    void stopPlayOnce();
    void locate (double seconds);
    void setTool (NoteGridView::Tool);
    void updateWaveform();
    const void* waveTake = nullptr;
    juce::int64 waveEnd = -1;
    double waveBuiltAt = 0.0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> gridAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tripletAttachment, followAttachment, auditionAttachment;
    OverviewBar overview;
    static constexpr int navHeight = 30;

    // Playhead following
    bool followSuspended = false, wasPlaying = false, initialJumpDone = false;
    double lastPlayhead = -1.0;

    // Live correction session
    bool correctionLive = false;
    std::vector<Note> correctionOriginal;

    // Processing stages (each can be switched off to compare).
    struct StageButton { std::unique_ptr<juce::ToggleButton> button;
                         std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment; };
    std::vector<StageButton> stages;
    juce::Label stagesLabel;

    juce::AudioProcessorValueTreeState::ButtonAttachment bypassAttachment;
    juce::AudioProcessorValueTreeState::SliderAttachment outputGainAttachment;

    juce::uint32 seenNoteVersion = 0, seenResultVersion = 0;
    bool hadNotes = false, notesShownOnce = false;
    juce::String shownAraDiag;

    static constexpr int headerHeight = 48;
    bool constructed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MoonTuneAudioProcessorEditor)
};

} // namespace moontune
