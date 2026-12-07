#include "PluginEditor.h"
#include "BinaryData.h"

namespace bt
{
using namespace ui;

static constexpr int W = 1080, H = 724;

static juce::Image loadUiPaper()
{
    for (int i = 0; i < BuettenAssets::namedResourceListSize; ++i)
    {
        const juce::String f (BuettenAssets::originalFilenames[i]);
        if (f.startsWithIgnoreCase ("paper."))
        {
            int size = 0;
            if (auto* d = BuettenAssets::getNamedResource (BuettenAssets::namedResourceList[i], size))
                return juce::ImageFileFormat::loadFrom (d, (size_t) size);
        }
    }
    return {};
}

static juce::Image loadUiAsset (const juce::String& name)
{
    for (int i = 0; i < BuettenAssets::namedResourceListSize; ++i)
        if (name == BuettenAssets::originalFilenames[i])
        {
            int size = 0;
            if (auto* d = BuettenAssets::getNamedResource (BuettenAssets::namedResourceList[i], size))
                return juce::ImageFileFormat::loadFrom (d, (size_t) size);
        }
    return {};
}

static juce::Image makeBackdrop()
{
    juce::Image img (juce::Image::RGB, W, H, true);
    juce::Graphics g (img);
    // moss around the sheet
    g.setGradientFill (juce::ColourGradient (col::moss, 0, 0, col::mossDeep, (float) W, (float) H, false));
    g.fillAll();
    juce::Random r (3);
    for (int i = 0; i < 900; ++i)
    {
        g.setColour ((r.nextBool() ? col::lichen : juce::Colour (0xff3d5233)).withAlpha (0.05f + 0.08f * r.nextFloat()));
        const float s = 1.0f + r.nextFloat() * 2.5f;
        g.fillEllipse (r.nextFloat() * W, r.nextFloat() * H, s, s);
    }
    // the deckle-edged sheet of handmade paper
    const auto sheet = juce::Rectangle<float> (9, 9, W - 18, H - 18);
    juce::Path deckle;
    auto edge = [&] (juce::Point<float> a, juce::Point<float> b, int seed)
    {
        const float len = a.getDistanceFrom (b);
        const auto n = (b - a) / len; const juce::Point<float> nrm { -n.y, n.x };
        for (float t = 0; t < len; t += 3.0f)
        {
            const float j = (jitter ((int) t, seed) - 0.5f) * 3.4f + (jitter ((int) (t / 17), seed + 9) - 0.5f) * 3.0f;
            deckle.lineTo (a + n * t + nrm * j);
        }
    };
    deckle.startNewSubPath (sheet.getTopLeft());
    edge (sheet.getTopLeft(), sheet.getTopRight(), 1);
    edge (sheet.getTopRight(), sheet.getBottomRight(), 2);
    edge (sheet.getBottomRight(), sheet.getBottomLeft(), 3);
    edge (sheet.getBottomLeft(), sheet.getTopLeft(), 4);
    deckle.closeSubPath();
    for (int i = 8; i > 0; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.fillPath (deckle, juce::AffineTransform::translation (1.0f, (float) i * 0.6f));
    }
    auto paper = loadUiPaper();
    if (! paper.isValid()) paper = makePaper (W, H, 5, true);
    g.saveState();
    g.reduceClipRegion (deckle);
    g.setOpacity (1.0f);
    g.drawImage (paper, img.getBounds().toFloat(), juce::RectanglePlacement::fillDestination);
    // traces from Christoph's own ink drawings, very faint, like a page used before
    if (auto ih = loadUiAsset ("ink_header.png"); ih.isValid())
    {
        g.setOpacity (0.09f);
        g.drawImage (ih, juce::Rectangle<float> (20, 8, (float) W - 40, 74), juce::RectanglePlacement::stretchToFit);
    }
    if (auto ic = loadUiAsset ("ink_corner.png"); ic.isValid())
    {
        g.setOpacity (0.16f);
        g.drawImage (ic, juce::Rectangle<float> ((float) W - 250, (float) H - 215, 240, 205), juce::RectanglePlacement::centred);
    }
    g.setOpacity (1.0f);
    // thinner, slightly translucent paper at the torn edge
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (col::paperDk.withAlpha (0.06f));
        g.strokePath (deckle, juce::PathStrokeType (14.0f - i * 2.0f));
    }
    g.restoreState();
    return img;
}

//==============================================================================
Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), sheet (p)
{
    setLookAndFeel (&look);
    backdrop = makeBackdrop();
    addAndMakeVisible (sheet);
    sheet.onLoadRequest = [this] { openImageChooser(); };

    auto& s = proc.apvts;
    auto knob = [&] (const char* id, const juce::String& n) { auto* k = knobs.add (new Knob (s, id, n)); addAndMakeVisible (k); return k; };
    auto choice = [&] (const char* id, const juce::String& n) { auto* c = choices.add (new Choice (s, id, n)); addAndMakeVisible (c); return c; };
    auto toggle = [&] (const char* id, const juce::String& n) { auto* t = toggles.add (new Toggle (s, id, n)); addAndMakeVisible (t); return t; };

    rateKnob = knob (pid::rate, "Lauf");
    barsChoice = choice (pid::bars, "Takte");
    knob (pid::width, "Breite"); knob (pid::start, "Anfang"); knob (pid::end, "Ende");
    choice (pid::dir, "Richtung");
    toggle (pid::sync, "SYNC")->setTooltip ("Lesekopf im Songtempo, an die Songposition gekoppelt");
    toggle (pid::retrig, "NEUSTART")->setTooltip ("Jede Note startet ihren eigenen Lesekopf am Anfang");
    knob (pid::low, "Basis"); knob (pid::range, "Umfang");
    choice (pid::map, "Abbildung");
    scaleChoice = choice (pid::scale, "Skala");
    knob (pid::contrast, "Kontrast"); knob (pid::thresh, "Schwelle"); knob (pid::wash, "Lavierung");
    knob (pid::stereo, "Stereo"); knob (pid::dyn, "Dynamik");
    toggle (pid::negative, "NEGATIV")->setTooltip (U ("Papier statt Tusche lesen: die ausgesparten hellen Stellen klingen (für dunkle Blätter)"));
    knob (pid::att, "Attack"); knob (pid::dec, "Decay"); knob (pid::sus, "Sustain"); knob (pid::rel, "Release");
    choice (pid::ftype, "Filter");
    knob (pid::cutoff, "Frequenz"); knob (pid::reso, "Resonanz");
    knob (pid::room, "Raum"); knob (pid::damp, U ("Dämpfung")); knob (pid::mix, "Anteil");
    knob (pid::gain, "Pegel");

    for (auto* k : knobs)
    {
        const juce::String id = k->slider.getName();
        if (id == pid::thresh) k->slider.setTooltip (U ("Wie viel vom Papier mitklingt: niedrig = Fasern und Körnung rauschen mit"));
        else if (id == pid::wash) k->slider.setTooltip (U ("Wie stark verdünnte Tusche (Lavierung) zu Rauschen wird; satte Striche bleiben Töne"));
        else if (id == pid::contrast) k->slider.setTooltip (U ("Trennt satte Tusche von Grautönen"));
        else if (id == pid::dyn) k->slider.setTooltip (U ("0 = dichte und leere Stellen gleich laut, 1 = Tuschemenge bestimmt die Lautstärke"));
        else if (id == pid::width) k->slider.setTooltip ("Breite des Lesekopfs: schmal = scharfe Konturen, breit = verwischt");
        else if (id == pid::low) k->slider.setTooltip (U ("Tonhöhe der untersten Bildzeile (bei gespieltem C3)"));
    }

    for (auto* b : { &prevBtn, &nextBtn, &presetBtn, &sheetBtn, &loadBtn, &lockBtn }) addAndMakeVisible (b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    sheetBtn.onClick = [this] { showSheetMenu(); };
    loadBtn.onClick = [this] { openImageChooser(); };
    lockBtn.setClickingTogglesState (true);
    lockBtn.setToggleState (proc.sheetLocked, juce::dontSendNotification);
    lockBtn.onClick = [this] { proc.sheetLocked = lockBtn.getToggleState(); };
    lockBtn.setTooltip ("Blatt fixieren: Presets wechseln nur den Klang, nicht das Bild");
    loadBtn.setTooltip ("Eigene Zeichnung laden (PNG/JPG) - sie wird im Projekt mitgespeichert");

    setSize (W, H);
    updateVisibility();
    startTimerHz (30);
}

Editor::~Editor() { stopTimer(); setLookAndFeel (nullptr); }

void Editor::paint (juce::Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImageAt (backdrop, 0, 0);

    // title
    g.setColour (col::ink);
    g.setFont (font (36.0f, true, 0.14f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("B\xc3\x9c" "TTEN")), 30, 18, 200, 44, juce::Justification::centredLeft);
    brushStroke (g, 32, 196, 60, 3.2f, col::green, 7);
    g.setColour (col::inkSoft);
    g.setFont (font (12.5f, false, 0.05f));
    g.drawText ("spektraler Bild-Synth", 212, 22, 200, 18, juce::Justification::centredLeft);
    g.setColour (col::inkFaint);
    g.drawText (U ("by trockenmoos  \xc2\xb7  v") + juce::String (JucePlugin_VersionString), 212, 40, 220, 18, juce::Justification::centredLeft);

    for (auto& gr : groups)
    {
        g.setColour (col::ink);
        g.setFont (font (11.5f, true, 0.18f));
        g.drawText (gr.title, gr.area.getX(), gr.area.getY(), gr.area.getWidth(), 16, juce::Justification::centredLeft);
        const float tw = juce::GlyphArrangement::getStringWidth (font (11.5f, true, 0.18f), gr.title);
        brushStroke (g, (float) gr.area.getX() + tw + 10, (float) gr.area.getRight() - 4, (float) gr.area.getY() + 9, 1.3f,
                     col::inkFaint, gr.title.hashCode() & 0xff);
    }

    // seal: a small moss-green stamp, as on a print
    const auto seal = juce::Rectangle<float> ((float) W - 96, (float) H - 104, 60, 60);
    g.setColour (col::green.withAlpha (0.85f));
    g.drawRoundedRectangle (seal, 7.0f, 3.0f);
    g.drawRoundedRectangle (seal.reduced (5), 4.0f, 1.0f);
    g.setFont (font (9.5f, true, 0.06f));
    g.drawText ("TROCKEN", seal.withTrimmedBottom (28).withTrimmedTop (10), juce::Justification::centred);
    g.drawText ("MOOS", seal.withTrimmedTop (28).withTrimmedBottom (10), juce::Justification::centred);
}

void Editor::resized()
{
    // header
    const int hy = 24, hh = 28;
    auto hdr = juce::Rectangle<int> (W - 26 - 600, hy, 600, hh);
    lockBtn.setBounds (hdr.removeFromRight (44)); hdr.removeFromRight (6);
    loadBtn.setBounds (hdr.removeFromRight (100)); hdr.removeFromRight (6);
    sheetBtn.setBounds (hdr.removeFromRight (168)); hdr.removeFromRight (18);
    nextBtn.setBounds (hdr.removeFromRight (28)); hdr.removeFromRight (4);
    presetBtn.setBounds (hdr.removeFromRight (196)); hdr.removeFromRight (4);
    prevBtn.setBounds (hdr.removeFromRight (28));

    sheet.setBounds (22, 76, W - 44, 334);

    // controls
    groups.clear();
    const int kw = 66, kh = 96, gap = 18;
    int ki = 0, ci = 0, ti = 0;
    auto nextKnob = [&] { return knobs[ki++]; };
    auto nextChoice = [&] { return choices[ci++]; };
    auto nextToggle = [&] { return toggles[ti++]; };

    auto row = [&] (int y, std::initializer_list<std::pair<const char*, std::function<int (int, int)>>> spec)
    {
        int x = 30;
        for (auto& [title, place] : spec)
        {
            const int w = place (x, y + 22);
            groups.push_back ({ U (title), { x, y, w, 20 } });
            x += w + gap;
        }
    };
    auto knobsAt = [&] (int x, int y, int n) { for (int i = 0; i < n; ++i) nextKnob()->setBounds (x + i * kw, y, kw, kh); return n * kw; };

    row (424, {
        { "LESEKOPF", [&] (int x, int y) {
            auto* rk = nextKnob(); rk->setBounds (x, y, kw, kh);
            auto* bc = nextChoice(); bc->setBounds (x + 4, y + 24, kw - 8, 40);
            int w = kw + knobsAt (x + kw, y, 3);
            auto col = juce::Rectangle<int> (x + w + 8, y, 104, kh);
            nextChoice()->setBounds (col.removeFromTop (40)); col.removeFromTop (8);
            nextToggle()->setBounds (col.removeFromTop (22)); col.removeFromTop (6);
            nextToggle()->setBounds (col.removeFromTop (22));
            return w + 112; } },
        { "TONH\xc3\x96HE", [&] (int x, int y) {
            int w = knobsAt (x, y, 2);
            auto col = juce::Rectangle<int> (x + w + 8, y, 118, kh);
            nextChoice()->setBounds (col.removeFromTop (40)); col.removeFromTop (8);
            nextChoice()->setBounds (col.removeFromTop (40));
            return w + 126; } },
        { "TUSCHE", [&] (int x, int y) { return knobsAt (x, y, 5); } } });

    row (570, {
        { "H\xc3\x9cLLKURVE", [&] (int x, int y) { return knobsAt (x, y, 4); } },
        { "FILTER", [&] (int x, int y) {
            nextChoice()->setBounds (x, y + 8, 100, 40);
            return 108 + knobsAt (x + 108, y, 2); } },
        { "HALL", [&] (int x, int y) { return knobsAt (x, y, 3); } },
        { "BLATT", [&] (int x, int y) { nextToggle()->setBounds (x, y + 30, 92, 22); return 92; } },
        { "AUSGANG", [&] (int x, int y) { knobsAt (x + 8, y, 1); return 88; } } });

}

void Editor::updateVisibility()
{
    const bool sync = proc.apvts.getRawParameterValue (pid::sync)->load() > 0.5f;
    rateKnob->setVisible (! sync);
    barsChoice->setVisible (sync);
    scaleChoice->setEnabled ((int) proc.apvts.getRawParameterValue (pid::map)->load() == 2);
    scaleChoice->setAlpha (scaleChoice->isEnabled() ? 1.0f : 0.45f);
}

void Editor::timerCallback()
{
    sheet.tick();
    updateVisibility();
    if (proc.presetVersion.load() != presetSeen)
    {
        presetSeen = proc.presetVersion.load();
        presetBtn.setButtonText (proc.getPresetName());
        lockBtn.setToggleState (proc.sheetLocked, juce::dontSendNotification);
    }
    if (proc.sheetVersion.load() != sheetSeen)
    {
        sheetSeen = proc.sheetVersion.load();
        sheetBtn.setButtonText ("Blatt: " + proc.getSheetName());
    }
}

void Editor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.loadFactoryPreset ((proc.getCurrentProgram() + d + n) % n);
}

void Editor::showPresetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Presets by trockenmoos");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        m.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram() && proc.getPresetName() == proc.getProgramName (i));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn), [this] (int r) { if (r > 0) proc.loadFactoryPreset (r - 1); });
}

void Editor::showSheetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (juce::String (juce::CharPointer_UTF8 ("Bl\xc3\xa4tter")));
    const auto& lib = sheetLibrary();
    const auto cur = proc.getSheetId();
    for (size_t i = 0; i < lib.size(); ++i)
        m.addItem ((int) i + 1, lib[i].name, true, lib[i].id == cur);
    m.addSeparator();
    if (cur == "user") m.addItem (900, "Eigenes Bild: " + proc.getSheetName(), false, true);
    m.addItem (901, juce::String (juce::CharPointer_UTF8 ("Eigenes Bild laden\xe2\x80\xa6")));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sheetBtn), [this] (int r)
    {
        const auto& l = sheetLibrary();
        if (r == 901) openImageChooser();
        else if (r > 0 && r <= (int) l.size()) proc.selectSheet (l[(size_t) r - 1].id);
    });
}

void Editor::openImageChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Tuschezeichnung laden", juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                   "*.png;*.jpg;*.jpeg;*.gif");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f.existsAsFile() && ! proc.loadImageFile (f))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "BUETTEN",
                                                    "Das Bild konnte nicht gelesen werden (PNG, JPG oder GIF).");
    });
}
}
