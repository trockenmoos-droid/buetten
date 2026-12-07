// BÜTTEN — spectral image synth by trockenmoos
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "Sheets.h"
#include "Synth.h"

namespace bt
{
struct FactoryPreset
{
    juce::String name, sheet;
    std::vector<std::pair<juce::String, float>> values;   // real (unnormalised) values; choices/bools as index
};
const std::vector<FactoryPreset>& factoryPresets();

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BUETTEN"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override { loadFactoryPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- sheets ----------------------------------------------------------------
    bool loadImageFile (const juce::File& f);
    void selectSheet (const juce::String& id);
    juce::Image getSheetImage() const { const juce::ScopedLock sl (imageLock); return sheetImage; }
    juce::String getSheetName() const { const juce::ScopedLock sl (imageLock); return sheetName; }
    juce::String getSheetId() const { const juce::ScopedLock sl (imageLock); return sheetId; }
    std::atomic<int> sheetVersion { 0 };
    bool sheetLocked = false;     // keep the current sheet when changing presets

    // ---- presets ---------------------------------------------------------------
    void loadFactoryPreset (int index);
    juce::String getPresetName() const { return presetName; }
    std::atomic<int> presetVersion { 0 };

    juce::AudioProcessorValueTreeState apvts;
    Engine engine;

    // for the editor's pitch ruler
    float rowFrequency (int row) const { return settings.rowFreq[juce::jlimit (0, InkGrid::rows - 1, row)]; }

private:
    void timerCallback() override;
    void setSheet (const juce::Image& img, const juce::String& id, const juce::String& name, bool storeImage);
    void updateSettings();

    // grid handover to the audio thread: pointer swap, old grids freed later on the message thread
    std::atomic<InkGrid*> grid { nullptr };
    juce::CriticalSection gridLock;
    std::vector<std::unique_ptr<InkGrid>> gridOwner;
    std::vector<std::pair<std::unique_ptr<InkGrid>, juce::uint32>> retired;

    mutable juce::CriticalSection imageLock;
    juce::Image sheetImage;               // what the editor shows
    juce::String sheetId, sheetName;
    juce::MemoryBlock userImageData;      // own pictures travel inside the project (JPEG)

    EngineSettings settings;
    double sampleRate = 48000.0;
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::dsp::Reverb reverb;
    juce::SmoothedValue<float> cutoffSm, gainSm;
    int lastFilterType = -1;
    juce::String presetName { "Init" };
    int currentPreset = 0;

    struct Cache { int map = -1, scale = -1; float low = -1, range = -1, stereo = -1; } cache;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
}
