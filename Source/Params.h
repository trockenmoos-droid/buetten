// BÜTTEN — parameter IDs and layout
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace bt
{
// string literals with umlauts are UTF-8 in the source files
inline juce::String U (const char* utf8) { return juce::String::fromUTF8 (utf8); }

namespace pid
{
    // Lesekopf
    inline constexpr auto rate   = "rate";    // seconds per pass (free)
    inline constexpr auto bars   = "bars";    // bars per pass (sync)
    inline constexpr auto sync   = "sync";
    inline constexpr auto dir    = "dir";     // vor / zurueck / Pendel
    inline constexpr auto retrig = "retrig";  // every note starts its own head
    inline constexpr auto width  = "width";
    inline constexpr auto start  = "start";
    inline constexpr auto end    = "end";
    // Tonhoehe
    inline constexpr auto low    = "low";     // MIDI note of the lowest image row
    inline constexpr auto range  = "range";   // octaves covered by the image height
    inline constexpr auto map    = "map";     // linear / log / scale
    inline constexpr auto scale  = "scale";
    // Tusche
    inline constexpr auto contrast = "contrast";
    inline constexpr auto thresh   = "thresh";
    inline constexpr auto wash     = "wash";
    inline constexpr auto stereo   = "stereo";
    inline constexpr auto dyn      = "dyn";
    inline constexpr auto negative = "negative";
    // Huellkurve
    inline constexpr auto att = "att";
    inline constexpr auto dec = "dec";
    inline constexpr auto sus = "sus";
    inline constexpr auto rel = "rel";
    // Filter
    inline constexpr auto ftype  = "ftype";
    inline constexpr auto cutoff = "cutoff";
    inline constexpr auto reso   = "reso";
    // Hall
    inline constexpr auto room = "room";
    inline constexpr auto damp = "damp";
    inline constexpr auto mix  = "mix";
    // Ausgang
    inline constexpr auto gain = "gain";
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

const juce::StringArray& barChoices();
double barsForIndex (int index);
const juce::StringArray& scaleChoices();
const std::vector<int>& scaleSteps (int index);   // semitone set within an octave
juce::String noteName (int midiNote);             // Ableton naming: 60 = C3
}
