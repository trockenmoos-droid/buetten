#include "Params.h"

namespace bt
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR  = juce::NormalisableRange<float>;

const juce::StringArray& barChoices()
{
    static const juce::StringArray c { "1/4", "1/2", "1", "2", "4", "8", "16", "32", "64" };
    return c;
}

double barsForIndex (int i)
{
    static const double b[] = { 0.25, 0.5, 1, 2, 4, 8, 16, 32, 64 };
    return b[juce::jlimit (0, 8, i)];
}

const juce::StringArray& scaleChoices()
{
    static const juce::StringArray c { "Chromatisch", "Dur", "Moll", "Dorisch", "Pentatonik",
                                       "Moll-Pentatonik", "Ganzton", "Quinten" };
    return c;
}

const std::vector<int>& scaleSteps (int i)
{
    static const std::vector<int> s[] = {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
        { 0, 2, 4, 5, 7, 9, 11 },
        { 0, 2, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 9, 10 },
        { 0, 2, 4, 7, 9 },
        { 0, 3, 5, 7, 10 },
        { 0, 2, 4, 6, 8, 10 },
        { 0, 7 } };
    return s[juce::jlimit (0, 7, i)];
}

juce::String noteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 2);
}

static NR skewed (float lo, float hi, float centre)
{
    NR r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

static juce::String secs (float v, int)
{
    if (v < 1.0f) return juce::String (juce::roundToInt (v * 1000.0f)) + " ms";
    if (v < 10.0f) return juce::String (v, 2) + " s";
    return juce::String (v, 1) + " s";
}

static juce::String pct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto attrS = juce::AudioParameterFloatAttributes().withStringFromValueFunction (secs).withLabel ("s");
    auto attrP = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);

    // Lesekopf -----------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::rate, 1 }, "Lauf", skewed (0.25f, 120.0f, 12.0f), 16.0f, attrS));
    l.add (std::make_unique<APC> (juce::ParameterID { pid::bars, 1 }, "Takte", barChoices(), 5));
    l.add (std::make_unique<APB> (juce::ParameterID { pid::sync, 1 }, "Sync", false));
    l.add (std::make_unique<APC> (juce::ParameterID { pid::dir, 1 }, "Richtung", juce::StringArray { "vor", U ("zurück"), "Pendel" }, 0));
    l.add (std::make_unique<APB> (juce::ParameterID { pid::retrig, 1 }, "Neustart", false));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::width, 1 }, "Breite", NR (0.0f, 1.0f), 0.12f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::start, 1 }, "Anfang", NR (0.0f, 1.0f), 0.0f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::end, 1 }, "Ende", NR (0.0f, 1.0f), 1.0f, attrP));

    // Tonhoehe -----------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::low, 1 }, "Basis", NR (12.0f, 84.0f, 1.0f), 36.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return noteName (juce::roundToInt (v)); })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::range, 1 }, "Umfang", NR (0.5f, 9.0f), 5.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " Okt"; })));
    l.add (std::make_unique<APC> (juce::ParameterID { pid::map, 1 }, "Abbildung", juce::StringArray { "linear", "logarithmisch", "Skala" }, 1));
    l.add (std::make_unique<APC> (juce::ParameterID { pid::scale, 1 }, "Skala", scaleChoices(), 4));

    // Tusche -------------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::contrast, 1 }, "Kontrast", NR (0.0f, 1.0f), 0.5f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::thresh, 1 }, "Schwelle", NR (0.0f, 1.0f), 0.12f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::wash, 1 }, "Lavierung", NR (0.0f, 1.0f), 0.6f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::stereo, 1 }, "Stereo", NR (0.0f, 1.0f), 0.6f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::dyn, 1 }, "Dynamik", NR (0.0f, 1.0f), 0.4f, attrP));

    l.add (std::make_unique<APB> (juce::ParameterID { pid::negative, 1 }, "Negativ", false));

    // Huellkurve ---------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::att, 1 }, "Attack", skewed (0.001f, 10.0f, 0.5f), 0.3f, attrS));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::dec, 1 }, "Decay", skewed (0.005f, 10.0f, 1.0f), 1.0f, attrS));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::sus, 1 }, "Sustain", NR (0.0f, 1.0f), 0.8f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::rel, 1 }, "Release", skewed (0.01f, 15.0f, 1.5f), 2.5f, attrS));

    // Filter -------------------------------------------------------------------
    l.add (std::make_unique<APC> (juce::ParameterID { pid::ftype, 1 }, "Filtertyp", juce::StringArray { "Tiefpass", "Bandpass", "Hochpass" }, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::cutoff, 1 }, "Frequenz", skewed (20.0f, 20000.0f, 1000.0f), 14000.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, 1) + " kHz"; })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::reso, 1 }, "Resonanz", NR (0.0f, 1.0f), 0.1f, attrP));

    // Hall ---------------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::room, 1 }, "Raum", NR (0.0f, 1.0f), 0.6f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::damp, 1 }, U ("Dämpfung"), NR (0.0f, 1.0f), 0.4f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::mix, 1 }, "Hallanteil", NR (0.0f, 1.0f), 0.3f, attrP));

    l.add (std::make_unique<APF> (juce::ParameterID { pid::gain, 1 }, "Pegel", NR (-36.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    return l;
}
}
