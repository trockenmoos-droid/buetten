// BÜTTEN — sheets: turning an ink drawing into a readable score
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace bt
{
// The score: ink density per cell. Row 0 is the top of the image (highest pitch).
// Columns are stored as running sums so the read head can average any window in O(1).
struct InkGrid
{
    static constexpr int rows = 192;
    static constexpr int cols = 1024;

    std::vector<float> meanCum;   // rows * (cols + 1): running sum of mean ink density
    std::vector<float> peakCum;   // rows * (cols + 1): running sum of peak ink density (fine black strokes)
    std::vector<float> negMeanCum, negPeakCum;   // the same for the negative: bare paper sounds

    InkGrid() : meanCum ((size_t) rows * (cols + 1), 0.0f), peakCum ((size_t) rows * (cols + 1), 0.0f),
                negMeanCum ((size_t) rows * (cols + 1), 0.0f), negPeakCum ((size_t) rows * (cols + 1), 0.0f) {}

    // average of a row between column positions a..b (fractional, clamped)
    static float window (const float* cum, float a, float b) noexcept
    {
        a = juce::jlimit (0.0f, (float) cols, a);
        b = juce::jlimit (0.0f, (float) cols, b);
        if (b - a < 1.0e-3f) { b = juce::jmin ((float) cols, a + 1.0f); a = b - 1.0f; }
        auto at = [cum] (float x) noexcept
        {
            const int i = juce::jmin (cols - 1, (int) x);
            const float f = x - (float) i;
            return cum[i] + f * (cum[i + 1] - cum[i]);
        };
        return (at (b) - at (a)) / (b - a);
    }
    const float* meanRow (int r, bool neg = false) const noexcept { return (neg ? negMeanCum : meanCum).data() + (size_t) r * (cols + 1); }
    const float* peakRow (int r, bool neg = false) const noexcept { return (neg ? negPeakCum : peakCum).data() + (size_t) r * (cols + 1); }
};

// Reads any picture: auto-levels paper vs. ink, colour → ink density.
std::unique_ptr<InkGrid> analyseImage (const juce::Image& img);

// Downscaled copy used for display and for storing inside a project.
juce::Image makeDisplayImage (const juce::Image& img, int maxW = 1800, int maxH = 700);

// ---------------------------------------------------------------------------
// The sheet library: drawings generated in code ("gen:Name") plus any scans
// compiled in from assets/sheets ("asset:file.jpg").
struct SheetInfo { juce::String id, name; };
const std::vector<SheetInfo>& sheetLibrary();
juce::Image renderSheet (const juce::String& id);          // invalid image if unknown
juce::String defaultSheetId();

// handmade paper (used for the editor background and under generated drawings)
juce::Image makePaper (int w, int h, int seed, bool forBackground);
}
