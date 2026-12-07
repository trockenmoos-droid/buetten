// BÜTTEN — the score: the drawing, the read head, the sounding rows
#pragma once
#include "Look.h"
#include "../PluginProcessor.h"

namespace bt::ui
{
class SheetView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    std::function<void()> onLoadRequest;

    explicit SheetView (Processor& p) : proc (p)
    {
        setRepaintsOnMouseActivity (true);
        refreshImage();
    }

    void refreshImage()
    {
        image = proc.getSheetImage();
        name = proc.getSheetName();
        cachedVersion = proc.sheetVersion.load();
        repaint();
    }

    void tick()
    {
        if (proc.sheetVersion.load() != cachedVersion) refreshImage();
        repaint (imageArea.expanded (6).getUnion (meterArea.expanded (2)).toNearestInt());
    }

    juce::Rectangle<float> getImageArea() const { return imageArea; }

    void resized() override
    {
        auto b = getLocalBounds().toFloat();
        rulerArea = b.removeFromLeft (34);
        meterArea = b.removeFromRight (30);
        b.removeFromRight (8);
        captionArea = b.removeFromBottom (18);
        frameArea = b.reduced (2);
        updateImageArea();
    }

    void paint (juce::Graphics& g) override
    {
        if (image.getWidth() != lastImgW || image.getHeight() != lastImgH) updateImageArea();
        // the sheet lies on the paper with a soft shadow
        for (int i = 6; i > 0; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.025f * (7 - i)));
            g.fillRect (imageArea.translated (1.5f, 2.5f).expanded ((float) i * 0.8f));
        }
        g.setOpacity (1.0f);
        if (image.isValid())
            g.drawImage (image, imageArea, juce::RectanglePlacement::stretchToFit);

        const float x0 = imageArea.getX(), w = imageArea.getWidth();
        auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        const float s = P (pid::start), e = P (pid::end);
        // veil outside the reading range
        const float lo = juce::jmin (s, e), hi = juce::jmax (s, e);
        g.setColour (col::paper.withAlpha (0.62f));
        g.fillRect (imageArea.withWidth (w * lo));
        g.fillRect (imageArea.withLeft (x0 + w * hi));
        if (lo > 0.001f || hi < 0.999f)
        {
            g.setColour (col::green.withAlpha (0.7f));
            for (float v : { lo, hi })
                g.fillRect (juce::Rectangle<float> (x0 + w * v - 0.75f, imageArea.getY(), 1.5f, imageArea.getHeight()));
        }

        // read head(s)
        const float width = P (pid::width);
        const float bandW = juce::jmax (2.0f, w * (1.0f + width * width * 0.3f * InkGrid::cols) / InkGrid::cols);
        const bool retrig = P (pid::retrig) > 0.5f;
        auto drawHead = [&] (float pos, float alpha, bool main)
        {
            const float x = x0 + w * pos;
            auto band = juce::Rectangle<float> (x - bandW * 0.5f, imageArea.getY(), bandW, imageArea.getHeight()).getIntersection (imageArea);
            juce::ColourGradient cg (col::lichen.withAlpha (0.0f), band.getX(), 0, col::lichen.withAlpha (0.0f), band.getRight(), 0, false);
            cg.addColour (0.5, col::lichen.withAlpha (0.42f * alpha));
            g.setGradientFill (cg);
            g.fillRect (band);
            g.setColour (col::green.withAlpha (alpha));
            g.fillRect (juce::Rectangle<float> (x - (main ? 1.0f : 0.6f), imageArea.getY() - 5, main ? 2.0f : 1.2f, imageArea.getHeight() + 10));
            if (main)
            {
                juce::Path tri; const float ty = imageArea.getY() - 6;
                tri.addTriangle (x - 6, ty - 6, x + 6, ty - 6, x, ty + 1);
                g.fillPath (tri);
            }
        };
        if (retrig)
        {
            bool any = false;
            for (auto& vh : proc.engine.guiVoiceHead)
            {
                const float v = vh.load();
                if (v >= 0.0f) { drawHead (v, 0.85f, true); any = true; }
            }
            if (! any) drawHead (s, 0.35f, true);
        }
        else drawHead (proc.engine.guiGlobalHead.load(), 1.0f, true);

        // row levels: what is sounding right now
        g.setColour (col::paperDk.withAlpha (0.7f));
        g.fillRect (meterArea.withY (imageArea.getY()).withHeight (imageArea.getHeight()));
        const float rh = imageArea.getHeight() / InkGrid::rows;
        for (int r = 0; r < InkGrid::rows; ++r)
        {
            const float lv = juce::jlimit (0.0f, 1.0f, proc.engine.guiRowLevel[(size_t) r].load() * 1.6f);
            if (lv < 0.01f) continue;
            g.setColour (col::green.withAlpha (0.35f + 0.65f * lv));
            g.fillRect (meterArea.getX() + 2, imageArea.getY() + r * rh, (meterArea.getWidth() - 4) * std::sqrt (lv), juce::jmax (1.0f, rh));
        }

        // pitch ruler: octave marks as Ableton names them (MIDI 60 = C3)
        g.setFont (font (10.5f));
        int lastY = -100;
        for (int r = InkGrid::rows - 1; r > 0; --r)
        {
            const float f0 = proc.rowFrequency (r), f1 = proc.rowFrequency (r - 1);
            const int n0 = (int) std::floor (12.0f * std::log2 (f0 / 8.1757989f));
            const int n1 = (int) std::floor (12.0f * std::log2 (f1 / 8.1757989f));
            for (int n = n0 + 1; n <= n1; ++n)
                if (n % 12 == 0)
                {
                    const int y = (int) (imageArea.getY() + (r + 0.0f) * rh);
                    if (std::abs (y - lastY) < 13) continue;
                    lastY = y;
                    g.setColour (col::inkSoft);
                    g.drawText (noteName (n), rulerArea.withY ((float) y - 7).withHeight (14).withTrimmedRight (6), juce::Justification::centredRight);
                    g.setColour (col::inkFaint.withAlpha (0.8f));
                    g.fillRect (rulerArea.getRight() - 4, (float) y, 4.0f, 1.0f);
                }
        }

        // caption
        g.setColour (col::inkSoft);
        g.setFont (font (12.5f, false, 0.04f));
        g.drawText ("Blatt: " + name, captionArea.withTrimmedLeft (2), juce::Justification::centredLeft);
        g.setColour (col::inkFaint);
        g.setFont (font (11.5f));
        g.drawText (dragOver ? "loslassen zum Laden" : U ("Bild hierher ziehen  ·  Doppelklick: Bild laden  ·  ziehen: Lesebereich"),
                    captionArea, juce::Justification::centredRight);
        if (dragOver)
        {
            g.setColour (col::green.withAlpha (0.8f));
            g.drawRect (imageArea.expanded (3), 2.0f);
        }
    }

    // ---- interaction -----------------------------------------------------------
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onLoadRequest) onLoadRequest(); }

    void mouseDown (const juce::MouseEvent& e) override { dragStart = toPos (e.position.x); dragging = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 4) return;
        dragging = true;
        const float p = toPos (e.position.x);
        setParam (pid::start, juce::jmin (dragStart, p));
        setParam (pid::end, juce::jmax (dragStart, p));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! dragging && e.mods.isAltDown()) { setParam (pid::start, 0.0f); setParam (pid::end, 1.0f); }
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (juce::File (f).hasFileExtension ("png;jpg;jpeg;gif")) return true;
        return false;
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dragOver = false;
        for (auto& f : files)
            if (proc.loadImageFile (juce::File (f))) break;
        refreshImage();
    }

private:
    float toPos (float x) const { return juce::jlimit (0.0f, 1.0f, (x - imageArea.getX()) / imageArea.getWidth()); }
    void setParam (const char* id, float v)
    {
        if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
    void updateImageArea()
    {
        lastImgW = image.getWidth(); lastImgH = image.getHeight();
        imageArea = frameArea.reduced (2, 8);
        // the drawing fills the whole score area: exactly the way the read head sees it
        // (full width = one pass, full height = the pitch range)
    }

    Processor& proc;
    juce::Image image;
    juce::String name;
    int cachedVersion = -1, lastImgW = 0, lastImgH = 0;
    juce::Rectangle<float> rulerArea, meterArea, captionArea, frameArea, imageArea;
    float dragStart = 0;
    bool dragging = false, dragOver = false;
};
}
