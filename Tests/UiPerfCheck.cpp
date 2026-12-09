// Developer check (not part of the normal run): how long the editor spends on the message thread
// with a real vocal loaded. MOONTUNE_UI_WAV=<mono wav> [MOONTUNE_UI_MINUTES=3]. Prints the time of a
// full repaint, a playhead-strip repaint and one UI timer tick at a typical window size.
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdlib>

using namespace moontune;

namespace
{
    // Counts what a component asks to repaint (JUCE calls invalidate() on the cached image for
    // every repaint request), so repaint traffic can be measured without a window on screen.
    struct RepaintCounter final : juce::CachedComponentImage
    {
        int calls = 0; double area = 0.0; double fullArea = 1.0;
        void paint (juce::Graphics&) override {}
        bool invalidateAll() override { ++calls; area += fullArea; return false; }
        bool invalidate (const juce::Rectangle<int>& r) override { ++calls; area += (double) r.getWidth() * r.getHeight(); return false; }
        void releaseResources() override {}
    };

    // A DAW transport: time in samples, tempo 120, ppq with the tiny rounding jitter real hosts have.
    struct Head final : juce::AudioPlayHead
    {
        juce::int64 time = 0; bool playing = false; double sr = 48000.0; int n = 0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo i;
            i.setIsPlaying (playing);
            i.setTimeInSamples (time);
            i.setTimeInSeconds ((double) time / sr);
            i.setBpm (120.0);
            i.setPpqPosition ((double) time / sr * 2.0 + ((n & 1) ? 1.0e-10 : -1.0e-10));
            i.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
            return i;
        }
    };
}

class UiPerfCheck final : public juce::UnitTest
{
public:
    UiPerfCheck() : juce::UnitTest ("UI performance check", "MoonTune") {}

    void runTest() override
    {
        beginTest ("Editor message-thread cost with a real vocal (developer check)");
        const char* wav = std::getenv ("MOONTUNE_UI_WAV");
        if (wav == nullptr) { expect (true); return; }
        const double minutes = std::getenv ("MOONTUNE_UI_MINUTES") != nullptr ? std::atof (std::getenv ("MOONTUNE_UI_MINUTES")) : 3.0;

        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File (wav)));
        expect (reader != nullptr);
        if (reader == nullptr) return;
        juce::AudioBuffer<float> buf (1, (int) reader->lengthInSamples);
        reader->read (&buf, 0, buf.getNumSamples(), 0, true, false);
        const double sr = reader->sampleRate;

        MoonTuneAudioProcessor p;
        p.getAnalysis().setStorageDirectory (juce::File::createTempFile ("mtui"));
        p.prepareToPlay (sr, 512);
        auto take = std::make_shared<TakeAudio> (sr);
        const juce::int64 total = (juce::int64) (minutes * 60.0 * sr);
        for (juce::int64 pos = 0; pos < total; pos += buf.getNumSamples())
            take->write (pos, buf.getReadPointer (0), (int) std::min<juce::int64> (buf.getNumSamples(), total - pos));
        p.getCapture().setTake (take);
        p.getAnalysis().analyseImported (take, {}, true);
        const auto deadline = juce::Time::getMillisecondCounter() + 120000;
        while ((p.getNoteModel().size() == 0 || p.getAnalysis().getStatus() != AnalysisManager::Status::ready)
               && juce::Time::getMillisecondCounter() < deadline)
            juce::Thread::sleep (20);
        logMessage ("notes: " + juce::String (p.getNoteModel().size()));

        // Snapshot (developer check): MOONTUNE_UI_SNAPSHOT=<png> [MOONTUNE_UI_AT=<s>] [MOONTUNE_UI_SECONDS=<visible s>]
        // [MOONTUNE_UI_SHIFT=<cents for every second note>] [MOONTUNE_UI_TRANSITION=<ms for every note>].
        if (const char* shot = std::getenv ("MOONTUNE_UI_SNAPSHOT"))
        {
            auto env = [] (const char* k, double d) { const char* v = std::getenv (k); return v != nullptr ? std::atof (v) : d; };
            auto ns = p.getNoteModel().getSnapshot();
            int idx = 0;
            for (auto& n : ns)
                if (n.isNote())
                {
                    if ((idx++ % 2) == 1) n.pitchShiftCents = (float) env ("MOONTUNE_UI_SHIFT", 0.0);
                    if (std::getenv ("MOONTUNE_UI_TRANSITION") != nullptr) n.transitionMs = (float) env ("MOONTUNE_UI_TRANSITION", 45.0);
                }
            p.getNoteModel().replaceAll (ns);
            auto snap = std::make_unique<MoonTuneAudioProcessorEditor> (p);
            snap->setSize (1600, 900);
            ((juce::Timer&) *snap).timerCallback();
            std::function<NoteGridView* (juce::Component&)> findGrid = [&] (juce::Component& c) -> NoteGridView*
            {
                if (auto* gv = dynamic_cast<NoteGridView*> (&c)) return gv;
                for (auto* ch : c.getChildren()) if (auto* r = findGrid (*ch)) return r;
                return nullptr;
            };
            if (auto* gv = findGrid (*snap))
            {
                auto v = gv->getView();
                v.startSeconds = env ("MOONTUNE_UI_AT", 0.0);
                v.pixelsPerSecond = gv->getWidth() / env ("MOONTUNE_UI_SECONDS", 3.0);
                std::vector<float> ps;
                for (const auto& n : ns)
                    if (n.isNote() && n.outEnd() > v.startSeconds && n.outStart() < v.startSeconds + env ("MOONTUNE_UI_SECONDS", 3.0))
                        ps.push_back (n.editedPitch());
                if (! ps.empty())
                {
                    std::sort (ps.begin(), ps.end());
                    v.pixelsPerSemitone = 18.0f;
                    v.topPitch = ps[ps.size() / 2] + 0.5f * (float) gv->getHeight() / v.pixelsPerSemitone;
                }
                gv->setView (v);
            }
            ((juce::Timer&) *snap).timerCallback();
            juce::Image im (juce::Image::ARGB, snap->getWidth(), snap->getHeight(), true);
            { juce::Graphics g (im); snap->paintEntireComponent (g, true); }
            juce::File out (shot);
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (im, os);
            logMessage ("snapshot written: " + out.getFullPathName());
            expect (true);
            return;
        }

        auto ed = std::make_unique<MoonTuneAudioProcessorEditor> (p);
        ed->setSize (1600, 900);
        auto& timer = (juce::Timer&) *ed;   // C-style cast reaches the private base (test only)
        timer.timerCallback();
        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);

        auto timeIt = [] (int n, auto&& fn)
        {
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < n; ++i) fn (i);
            return (juce::Time::getMillisecondCounterHiRes() - t0) / n;
        };
        const double full = timeIt (10, [&] (int) { juce::Graphics g (img); ed->paintEntireComponent (g, true); });
        const double strip = timeIt (30, [&] (int i)
        {
            juce::Graphics g (img);
            g.reduceClipRegion (400 + i * 3, 0, 5, ed->getHeight());
            ed->paintEntireComponent (g, true);
        });
        const double tick = timeIt (60, [&] (int) { timer.timerCallback(); });
        logMessage ("full repaint " + juce::String (full, 2) + " ms, playhead strip " + juce::String (strip, 2)
                    + " ms, timer tick " + juce::String (tick, 3) + " ms");
        // Repaint traffic per idle tick (DAW stopped) and while the DAW plays with a jittering ppq.
        std::vector<std::pair<juce::String, RepaintCounter*>> counters;
        for (auto* c : ed->getChildren())
        {
            auto* rc = new RepaintCounter();
            rc->fullArea = (double) c->getWidth() * c->getHeight();
            c->setCachedComponentImage (rc);
            counters.emplace_back (juce::String (typeid (*c).name()).fromLastOccurrenceOf ("::", false, false) + " " + c->getName() + c->getTitle(), rc);
        }
        for (int i = 0; i < 90; ++i) timer.timerCallback();
        for (auto& [name, rc] : counters)
            if (rc->calls > 0)
                logMessage ("  idle 90 ticks: " + name + " repaint calls " + juce::String (rc->calls) + ", screen areas "
                            + juce::String (rc->area / rc->fullArea, 2));
        // Playing: one UI tick per 1600 samples (30 Hz at 48 kHz), blocks of 512.
        Head head; head.sr = sr; head.playing = true;
        p.setPlayHead (&head);
        for (auto& [name, rc] : counters) { rc->calls = 0; rc->area = 0.0; }
        juce::AudioBuffer<float> blk (2, 512); juce::MidiBuffer midi;
        double paintMs = 0.0;
        for (int tick = 0; tick < 90; ++tick)
        {
            for (int q = 0; q < 3; ++q) { blk.clear(); p.processBlock (blk, midi); head.time += 512; ++head.n; }
            timer.timerCallback();
        }
        for (auto& [name, rc] : counters)
            if (rc->calls > 0)
                logMessage ("  playing 90 ticks: " + name + " repaint calls " + juce::String (rc->calls) + ", screen areas "
                            + juce::String (rc->area / rc->fullArea, 2));
        juce::ignoreUnused (paintMs);
        p.setPlayHead (nullptr);
        for (auto* c : ed->getChildren()) c->setCachedComponentImage (nullptr);
        ed.reset();
        expect (true);
    }
};

static UiPerfCheck uiPerfCheck;
