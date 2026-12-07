#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace bt
{
Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BUETTEN", createLayout())
{
    selectSheet (defaultSheetId());
    updateSettings();
    startTimer (500);
}

Processor::~Processor() { stopTimer(); }

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void Processor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    engine.prepare (sr);
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, block), 2 };
    filter.prepare (spec); filter.reset();
    reverb.prepare (spec); reverb.reset();
    cutoffSm.reset (sr, 0.03); gainSm.reset (sr, 0.03);
    cutoffSm.setCurrentAndTargetValue (apvts.getRawParameterValue (pid::cutoff)->load());
    gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    lastFilterType = -1;
}

//==============================================================================
void Processor::updateSettings()
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto& s = settings;

    // read head speed
    const bool sync = P (pid::sync) > 0.5f;
    double bpm = 120.0, beatsPerBar = 4.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 400.0, *b);
            if (auto ts = pos->getTimeSignature()) beatsPerBar = ts->numerator * 4.0 / juce::jmax (1, ts->denominator);
        }
    if (sync) s.passesPerSecond = (bpm / 60.0) / (barsForIndex ((int) P (pid::bars)) * beatsPerBar);
    else s.passesPerSecond = 1.0 / juce::jmax (0.05, (double) P (pid::rate));

    s.direction = (int) P (pid::dir);
    s.retrigger = P (pid::retrig) > 0.5f;
    const float w = P (pid::width);
    s.widthCols = 1.0f + w * w * 0.3f * (float) InkGrid::cols;
    s.start = P (pid::start); s.end = P (pid::end);

    // pitch map: only rebuilt when it changes
    const int map = (int) P (pid::map), scale = (int) P (pid::scale);
    const float low = P (pid::low), range = P (pid::range), stereo = P (pid::stereo);
    if (map != cache.map || scale != cache.scale || ! juce::exactlyEqual (low, cache.low) || ! juce::exactlyEqual (range, cache.range))
    {
        const float fLow = (float) juce::MidiMessage::getMidiNoteInHertz (0) * std::pow (2.0f, low / 12.0f);
        const float fHigh = fLow * std::pow (2.0f, range);
        const auto& steps = scaleSteps (scale);
        for (int r = 0; r < InkGrid::rows; ++r)
        {
            const float y = 1.0f - ((float) r + 0.5f) / (float) InkGrid::rows;   // 0 bottom .. 1 top
            float f;
            if (map == 0) f = fLow + (fHigh - fLow) * y;
            else
            {
                float note = low + y * range * 12.0f;
                if (map == 2)
                {
                    // snap to the nearest scale tone (root C, transposed by the played key)
                    const int oct = (int) std::floor (note / 12.0f);
                    float best = note, bestD = 1.0e9f;
                    for (int o = oct - 1; o <= oct + 1; ++o)
                        for (int st : steps)
                        {
                            const float cand = (float) (o * 12 + st);
                            if (std::abs (cand - note) < bestD) { bestD = std::abs (cand - note); best = cand; }
                        }
                    note = best;
                }
                f = 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f);
            }
            s.rowFreq[r] = f;
        }
        cache.map = map; cache.scale = scale; cache.low = low; cache.range = range;
    }
    if (! juce::exactlyEqual (stereo, cache.stereo))
    {
        for (int r = 0; r < InkGrid::rows; ++r)
        {
            // neighbouring rows alternate sides, with a gentle drift, so bands spread wide
            const float base = ((r % 2) ? 1.0f : -1.0f) * (0.55f + 0.45f * std::sin ((float) r * 2.39996f));
            const float pan = juce::jlimit (-1.0f, 1.0f, base * stereo);
            const float ang = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            s.panL[r] = std::cos (ang); s.panR[r] = std::sin (ang);
        }
        cache.stereo = stereo;
    }

    const float c = P (pid::contrast);
    s.gamma = std::pow (3.0f, (c - 0.5f) * 2.0f);
    s.thresh = P (pid::thresh) * 0.6f;
    s.wash = P (pid::wash);
    s.dyn = P (pid::dyn);
    s.negative = P (pid::negative) > 0.5f;
    s.adsr = { P (pid::att), P (pid::dec), P (pid::sus), P (pid::rel) };
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buffer.clear();
    updateSettings();

    // tempo-synced and the host is rolling: lock the head to the song position
    if (apvts.getRawParameterValue (pid::sync)->load() > 0.5f)
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (pos->getIsPlaying())
                    if (auto ppq = pos->getPpqPosition())
                    {
                        const double beatsPerPass = (1.0 / settings.passesPerSecond) * (pos->getBpm().orFallback (120.0) / 60.0);
                        engine.setGlobalPhase (*ppq / juce::jmax (1.0e-6, beatsPerPass));
                    }

    engine.render (buffer, midi, grid.load (std::memory_order_acquire), settings);

    // filter
    const int ft = (int) apvts.getRawParameterValue (pid::ftype)->load();
    if (ft != lastFilterType)
    {
        using T = juce::dsp::StateVariableTPTFilterType;
        filter.setType (ft == 0 ? T::lowpass : ft == 1 ? T::bandpass : T::highpass);
        lastFilterType = ft;
    }
    cutoffSm.setTargetValue (apvts.getRawParameterValue (pid::cutoff)->load());
    filter.setResonance (0.5f + std::pow (apvts.getRawParameterValue (pid::reso)->load(), 2.0f) * 11.5f);
    const int n = buffer.getNumSamples(), nch = buffer.getNumChannels();
    for (int i = 0; i < n; i += 16)
    {
        const int len = juce::jmin (16, n - i);
        cutoffSm.skip (len);
        filter.setCutoffFrequency (juce::jlimit (20.0f, (float) sampleRate * 0.45f, cutoffSm.getCurrentValue()));
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = buffer.getWritePointer (ch, i);
            for (int k = 0; k < len; ++k) d[k] = filter.processSample (ch, d[k]);
        }
    }

    // hall
    juce::dsp::Reverb::Parameters rp;
    const float mix = apvts.getRawParameterValue (pid::mix)->load();
    rp.roomSize = 0.3f + 0.69f * apvts.getRawParameterValue (pid::room)->load();
    rp.damping = apvts.getRawParameterValue (pid::damp)->load();
    rp.wetLevel = mix * 0.8f;
    rp.dryLevel = 1.0f - mix * 0.6f;
    rp.width = 1.0f;
    reverb.setParameters (rp);
    if (nch >= 2)
    {
        juce::dsp::AudioBlock<float> blk (buffer);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (blk));
    }

    // level and a gentle safety saturation
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = gainSm.getNextValue();
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            const float x = d[i] * g;
            d[i] = std::abs (x) < 0.7f ? x : std::copysign (0.7f + 0.3f * std::tanh ((std::abs (x) - 0.7f) / 0.3f), x);
        }
    }
}

//==============================================================================
void Processor::setSheet (const juce::Image& img, const juce::String& id, const juce::String& name, bool storeImage)
{
    auto g = analyseImage (img);
    if (! g) return;
    auto disp = makeDisplayImage (img);
    {
        const juce::ScopedLock sl (imageLock);
        sheetImage = disp; sheetId = id; sheetName = name;
        userImageData.reset();
        if (storeImage)
        {
            juce::JPEGImageFormat jpg; jpg.setQuality (0.9f);
            juce::MemoryOutputStream mo (userImageData, false);
            jpg.writeImageToStream (disp, mo);
        }
    }
    {
        const juce::ScopedLock sl (gridLock);
        auto* raw = g.get();
        gridOwner.push_back (std::move (g));
        auto* old = grid.exchange (raw, std::memory_order_acq_rel);
        for (auto it = gridOwner.begin(); it != gridOwner.end(); ++it)
            if (it->get() == old) { retired.emplace_back (std::move (*it), juce::Time::getMillisecondCounter()); gridOwner.erase (it); break; }
    }
    ++sheetVersion;
}

void Processor::timerCallback()
{
    const juce::ScopedLock sl (gridLock);
    const auto now = juce::Time::getMillisecondCounter();
    retired.erase (std::remove_if (retired.begin(), retired.end(), [now] (auto& p) { return now - p.second > 3000; }), retired.end());
}

bool Processor::loadImageFile (const juce::File& f)
{
    auto img = juce::ImageFileFormat::loadFrom (f);
    if (! img.isValid()) return false;
    setSheet (img, "user", f.getFileNameWithoutExtension(), true);
    return true;
}

void Processor::selectSheet (const juce::String& id)
{
    auto img = renderSheet (id);
    if (! img.isValid()) return;
    for (auto& s : sheetLibrary())
        if (s.id == id) { setSheet (img, id, s.name, false); return; }
}

//==============================================================================
const juce::String Processor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (i, (int) p.size()) ? p[(size_t) i].name : juce::String();
}

void Processor::loadFactoryPreset (int index)
{
    const auto& all = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) all.size())) return;
    const auto& p = all[(size_t) index];
    // start from defaults so presets do not inherit stray settings
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, v] : p.values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
    if (! sheetLocked && p.sheet.isNotEmpty() && p.sheet != getSheetId()) selectSheet (p.sheet);
    presetName = p.name; currentPreset = index;
    ++presetVersion;
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (imageLock);
        state.setProperty ("sheet", sheetId, nullptr);
        state.setProperty ("sheetName", sheetName, nullptr);
        if (sheetId == "user" && userImageData.getSize() > 0)
            state.setProperty ("image", userImageData.toBase64Encoding(), nullptr);
        else
            state.removeProperty ("image", nullptr);
    }
    state.setProperty ("preset", presetName, nullptr);
    state.setProperty ("presetIndex", currentPreset, nullptr);
    state.setProperty ("lock", sheetLocked, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    const juce::String id = state.getProperty ("sheet", defaultSheetId());
    const juce::String name = state.getProperty ("sheetName", "");
    const juce::String img64 = state.getProperty ("image", "");
    presetName = state.getProperty ("preset", "Init").toString();
    currentPreset = state.getProperty ("presetIndex", 0);
    sheetLocked = state.getProperty ("lock", false);
    for (auto key : { "sheet", "sheetName", "image", "preset", "presetIndex", "lock", "version" })
        state.removeProperty (key, nullptr);
    apvts.replaceState (state);

    if (id == "user" && img64.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (img64))
        {
            auto img = juce::ImageFileFormat::loadFrom (mb.getData(), mb.getSize());
            if (img.isValid()) { setSheet (img, "user", name, true); ++presetVersion; return; }
        }
    }
    selectSheet (id == "user" ? defaultSheetId() : id);
    if (getSheetId() != id && id != "user") selectSheet (defaultSheetId());   // e.g. a scan that is no longer compiled in
    ++presetVersion;
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new bt::Processor(); }
