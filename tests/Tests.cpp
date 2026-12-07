// BÜTTEN offline tests: every preset, dense images, state round trip, sync, GUI snapshots.
//   BuettenTests <outDir>        (run under xvfb-run for the snapshots)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <chrono>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

struct FakeHead : AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = false;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

struct PlayResult { float peak = 0; double rms = 0; bool bad = false; double rtf = 0; double hot = 0; };

static PlayResult play (bt::Processor& p, std::vector<int> notes, double seconds, double releaseSecs, AudioBuffer<float>* capture = nullptr,
                    FakeHead* head = nullptr)
{
    const double sr = 48000; const int bs = 256;
    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);
    AudioBuffer<float> buf (2, bs);
    const int total = (int) ((seconds + releaseSecs) * sr / bs), offAt = (int) (seconds * sr / bs);
    if (capture) capture->setSize (2, total * bs);
    PlayResult r; double acc = 0; long cnt = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < total; ++b)
    {
        MidiBuffer m;
        if (b == 0) for (auto n : notes) m.addEvent (MidiMessage::noteOn (1, n, 0.8f), 10);
        if (b == offAt) for (auto n : notes) m.addEvent (MidiMessage::noteOff (1, n), 0);
        if (head) { head->ppq += bs / sr * head->bpm / 60.0; }
        p.processBlock (buf, m);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < bs; ++i)
            {
                const float v = buf.getSample (ch, i);
                if (! std::isfinite (v)) { r.bad = true; continue; }
                r.peak = std::max (r.peak, std::abs (v)); acc += (double) v * v; ++cnt; if (std::abs (v) > 0.8f) r.hot += 1;
            }
        if (capture) for (int ch = 0; ch < 2; ++ch) capture->copyFrom (ch, b * bs, buf, ch, 0, bs);
    }
    const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    r.rms = std::sqrt (acc / std::max (1L, cnt));
    r.hot /= std::max (1L, cnt);
    r.rtf = el / (seconds + releaseSecs);
    return r;
}

static void writeWav (const AudioBuffer<float>& b, const File& f)
{
    f.deleteFile();
    WavAudioFormat wav;
    if (auto os = std::unique_ptr<OutputStream> (f.createOutputStream()))
        if (auto w = std::unique_ptr<AudioFormatWriter> (wav.createWriterFor (os.get(), 48000, 2, 24, {}, 0)))
        { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File out (argc > 1 ? argv[1] : "/tmp/buetten");
    out.createDirectory();

    std::unique_ptr<AudioProcessor> ap (createPluginFilter());
    auto& p = *dynamic_cast<bt::Processor*> (ap.get());

    // 1. every preset: sound, no NaN, no clipping, CPU
    std::cout << "== presets\n";
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        p.loadFactoryPreset (i);
        AudioBuffer<float> cap;
        auto r = play (p, { 48, 55, 60, 64 }, 6.0, 3.0, &cap);
        std::cout << "  " << p.getProgramName (i) << "  peak " << r.peak << "  rms " << r.rms << "  rtf " << r.rtf << "  hot " << r.hot << "\n";
        CHECK (! r.bad, "NaN in " << p.getProgramName (i));
        CHECK (r.hot < 0.002, "limiter working too hard in " << p.getProgramName (i));
        CHECK (r.rms > 0.004, "too quiet " << p.getProgramName (i));
        writeWav (cap, out.getChildFile ("preset_" + String (i).paddedLeft ('0', 2) + ".wav"));
    }

    // 2. single note, slow, for spectrogram comparison with the drawing
    std::cout << "== score readings\n";
    for (auto [preset, name] : { std::pair<int, const char*> { 0, "read_seeufer.wav" }, { 8, "read_choral.wav" }, { 12, "read_spuren.wav" } })
    {
        p.loadFactoryPreset (preset);
        for (auto id : { bt::pid::mix, bt::pid::att, bt::pid::rel })
            if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (id == bt::pid::att ? 0.01f : 0.0f));
        if (auto* q = p.apvts.getParameter (bt::pid::sync)) q->setValueNotifyingHost (0.0f);
        if (auto* q = p.apvts.getParameter (bt::pid::retrig)) q->setValueNotifyingHost (1.0f);
        if (auto* q = p.apvts.getParameter (bt::pid::rate)) q->setValueNotifyingHost (q->convertTo0to1 (12.0f));
        if (auto* q = p.apvts.getParameter (bt::pid::sus)) q->setValueNotifyingHost (1.0f);
        AudioBuffer<float> cap;
        play (p, { 60 }, 12.0, 0.2, &cap);
        writeWav (cap, out.getChildFile (name));
    }

    // 3. dense images: a black field and noise, all 8 voices
    std::cout << "== stress\n";
    {
        Image black (Image::RGB, 800, 300, true);
        { Graphics g (black); g.fillAll (Colours::white); g.setColour (Colours::black); g.fillRect (100, 0, 600, 300); }
        Image noise (Image::RGB, 800, 300, false);
        { Random rr (1); for (int y = 0; y < 300; ++y) for (int x = 0; x < 800; ++x) { auto v = (uint8) rr.nextInt (256); noise.setPixelAt (x, y, Colour (v, v, v)); } }
        auto fb = File::createTempFile (".png"), fn = File::createTempFile (".png");
        PNGImageFormat png;
        { auto os = fb.createOutputStream(); png.writeImageToStream (black, *os); }
        { auto os = fn.createOutputStream(); png.writeImageToStream (noise, *os); }
        for (auto& f : { fb, fn })
        {
            p.loadFactoryPreset (0);
            CHECK (p.loadImageFile (f), "load image");
            for (float w : { 0.0f, 1.0f })
            {
                if (auto* q = p.apvts.getParameter (bt::pid::width)) q->setValueNotifyingHost (w);
                if (auto* q = p.apvts.getParameter (bt::pid::thresh)) q->setValueNotifyingHost (0.0f);
                if (auto* q = p.apvts.getParameter (bt::pid::contrast)) q->setValueNotifyingHost (0.0f);
                auto r = play (p, { 36, 43, 48, 55, 60, 64, 67, 72 }, 4.0, 1.0);
                std::cout << "  " << (f == fb ? "black" : "noise") << " width " << w << "  peak " << r.peak << "  rms " << r.rms << "  rtf " << r.rtf << "  hot " << r.hot << "\n";
                CHECK (! r.bad && r.peak <= 1.0f, "stress output");
                CHECK (r.rtf < 0.6, "too slow (realtime factor " << r.rtf << ")");
            }
        }
        // high notes: rows above Nyquist must vanish, not alias into noise
        p.loadFactoryPreset (0);
        auto r = play (p, { 120, 127 }, 2.0, 0.5);
        CHECK (! r.bad && r.peak < 1.0f, "high notes");
        fb.deleteFile(); fn.deleteFile();
    }

    // 4. state round trip with an own picture
    std::cout << "== state\n";
    {
        Image img (Image::RGB, 900, 300, true);
        { Graphics g (img); g.fillAll (Colour (0xfff0ebe0)); g.setColour (Colours::black); g.drawLine (0, 250, 900, 40, 3.0f); g.fillEllipse (400, 100, 80, 60); }
        auto f = File::createTempFile (".jpg");
        { JPEGImageFormat jpg; auto os = f.createOutputStream(); jpg.writeImageToStream (img, *os); }
        p.loadFactoryPreset (4);
        CHECK (p.loadImageFile (f), "load jpg");
        if (auto* q = p.apvts.getParameter (bt::pid::wash)) q->setValueNotifyingHost (0.77f);
        MemoryBlock mb; p.getStateInformation (mb);
        f.deleteFile();   // the project must not depend on the original file
        std::unique_ptr<AudioProcessor> ap2 (createPluginFilter());
        auto& p2 = *dynamic_cast<bt::Processor*> (ap2.get());
        p2.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (p2.getSheetId() == "user", "sheet id restored");
        CHECK (p2.getSheetImage().isValid(), "image restored");
        CHECK (std::abs (p2.apvts.getRawParameterValue (bt::pid::wash)->load() - 0.77f) < 0.01f, "param restored");
        for (auto* pp : { &p, &p2 }) if (auto* q = pp->apvts.getParameter (bt::pid::retrig)) q->setValueNotifyingHost (1.0f);   // same head start
        AudioBuffer<float> c1, c2;
        play (p, { 60 }, 1.0, 0.1, &c1); play (p2, { 60 }, 1.0, 0.1, &c2);
        const double r1 = c1.getRMSLevel (0, 0, c1.getNumSamples()), r2 = c2.getRMSLevel (0, 0, c2.getNumSamples());
        std::cout << "  restored, rms " << r1 << " vs " << r2 << "  state size " << mb.getSize() / 1024 << " kB\n";
        CHECK (std::abs (r1 - r2) < 0.2 * r1 && r1 > 0.001, "restored sound matches");
        // built-in sheet round trip
        p.selectSheet ("gen:Moos"); p.getStateInformation (mb);
        p2.setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (p2.getSheetId() == "gen:Moos", "builtin sheet restored");
    }

    // 5. tempo sync follows the song position
    std::cout << "== sync\n";
    {
        FakeHead head; head.playing = true; head.ppq = 6.0; head.bpm = 120;
        p.setPlayHead (&head);
        p.loadFactoryPreset (8);       // Choral: 8 bars per pass
        play (p, { 60 }, 0.5, 0.0, nullptr, &head);
        const double expected = std::fmod (head.ppq / 32.0, 1.0);
        const double got = p.engine.guiGlobalHead.load();
        std::cout << "  ppq " << head.ppq << "  head " << got << "  expected ~" << expected << "\n";
        CHECK (std::abs (got - expected) < 0.01, "head locked to song position");
        p.setPlayHead (nullptr);
    }

    // 6. GUI snapshots while audio flows
    std::cout << "== gui\n";
    {
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditorIfNeeded());
        if (SystemStats::getEnvironmentVariable ("BT_DEBUG", "").isNotEmpty())
            for (auto* c : ed->getChildren())
                std::cout << "  child " << typeid (*c).name() << " " << c->getBounds().toString() << " vis " << (int) c->isVisible() << " alpha " << c->getAlpha() << "\n";
        const double sr = 48000; const int bs = 256;
        p.prepareToPlay (sr, bs);
        AudioBuffer<float> buf (2, bs);
        std::vector<std::function<void()>> tasks;
        auto pump = [&] (int n, std::vector<int> notes) {
            for (int k = 0; k < n; ++k) tasks.push_back ([&, k, notes] {
                MidiBuffer m; if (k == 0) for (auto nn : notes) m.addEvent (MidiMessage::noteOn (1, nn, 0.8f), 0);
                for (int j = 0; j < 4; ++j) { p.processBlock (buf, m); m.clear(); } });
        };
        auto shot = [&] (String name) { tasks.push_back ([&, name] {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            PNGImageFormat png; auto f = out.getChildFile (name); f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os); }); };
        struct S { int preset; const char* file; bool sync; };
        for (auto s : { S { 0, "gui_seeufer.png", false }, S { 8, "gui_choral.png", true }, S { 1, "gui_pendel_retrig.png", false }, S { 6, "gui_nebel.png", false }, S { 20, "gui_wirbel.png", false }, S { 18, "gui_nachtblatt_neg.png", false }, S { 22, "gui_geflecht.png", true } })
        {
            tasks.push_back ([&, s] { p.loadFactoryPreset (s.preset); for (int v = 0; v < 5; ++v) { MidiBuffer m; m.addEvent (MidiMessage::allNotesOff (1), 0); p.processBlock (buf, m); } });
            pump (150, { 48, 60, 67 });
            shot (s.file);
        }
        tasks.push_back ([&] {
            if (auto* q = p.apvts.getParameter (bt::pid::start)) q->setValueNotifyingHost (0.3f);
            if (auto* q = p.apvts.getParameter (bt::pid::end)) q->setValueNotifyingHost (0.7f);
            p.selectSheet ("gen:Grat"); });
        pump (100, { 50, 57 });
        shot ("gui_grat_range.png");
        tasks.push_back ([&] { MessageManager::getInstance()->stopDispatchLoop(); });
        struct Driver : Timer
        {
            std::vector<std::function<void()>>& q; size_t i = 0;
            explicit Driver (std::vector<std::function<void()>>& qq) : q (qq) { startTimer (5); }
            void timerCallback() override { if (i < q.size()) q[i++](); }
        } driver (tasks);
        MessageManager::getInstance()->runDispatchLoop();
        ed.reset();
    }

    // sheets as images, for checking the drawings
    for (auto& s : bt::sheetLibrary())
    {
        auto img = bt::renderSheet (s.id);
        PNGImageFormat png; auto f = out.getChildFile ("sheet_" + s.name + ".png"); f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED\n" : "FAILURES: " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}
