// BÜTTEN — the spectral engine: one oscillator per image row, per voice.
// Ink density at the read head sets each row's level; dense black strokes sound
// as pure partials, diluted washes as narrow noise bands around the row's pitch.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "Sheets.h"
#include "Params.h"
#include <array>
#include <atomic>

namespace bt
{
struct EngineSettings
{
    // read head
    double passesPerSecond = 1.0 / 16.0;
    int direction = 0;               // 0 vor, 1 zurueck, 2 Pendel
    bool retrigger = false;
    float widthCols = 1.0f;
    float start = 0.0f, end = 1.0f;
    // pitch
    float rowFreq[InkGrid::rows] {}; // frequency of each row at MIDI note 60
    // ink
    float thresh = 0.12f, gamma = 1.0f, wash = 0.6f, dyn = 0.4f;
    bool negative = false;
    float panL[InkGrid::rows] {}, panR[InkGrid::rows] {};
    // envelope
    juce::ADSR::Parameters adsr;
};

class Engine
{
public:
    static constexpr int maxVoices = 8;
    static constexpr int rows = InkGrid::rows;
    static constexpr int ctrl = 32;     // control block: amplitudes ramp over 32 samples

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& v : voices) { v.adsr.setSampleRate (sr); v.reset(); }
        globalPhase = 0.0;
    }

    void allNotesOff() { for (auto& v : voices) v.reset(); }

    // ---- head phase, shared by all voices unless "Neustart" is on -------------
    void setGlobalPhase (double p) { globalPhase = p; hostLocked = true; }
    void releaseHostLock() { hostLocked = false; }

    static float headPosition (double phase, const EngineSettings& s)
    {
        double u;
        if (s.direction == 2) { const double p = std::fmod (phase, 2.0); u = p < 1.0 ? p : 2.0 - p; }
        else { u = phase - std::floor (phase); if (s.direction == 1) u = 1.0 - u; }
        return (float) (s.start + u * (s.end - s.start));
    }

    // main render: adds into out (cleared by caller)
    void render (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi, const InkGrid* grid, const EngineSettings& s)
    {
        const int n = out.getNumSamples();
        int pos = 0;
        auto it = midi.begin();
        while (pos < n)
        {
            // handle MIDI that falls at or before this point
            while (it != midi.end() && (*it).samplePosition <= pos) { handleMidi ((*it).getMessage(), s); ++it; }
            int len = juce::jmin (ctrl, n - pos);
            if (it != midi.end()) len = juce::jmin (len, juce::jmax (1, (*it).samplePosition - pos));
            renderChunk (out, pos, len, grid, s);
            pos += len;
        }
        while (it != midi.end()) { handleMidi ((*it).getMessage(), s); ++it; }
    }

    // ---- read-outs for the editor ---------------------------------------------
    std::atomic<float> guiGlobalHead { 0.0f };
    std::array<std::atomic<float>, maxVoices> guiVoiceHead {};
    std::array<std::atomic<float>, rows> guiRowLevel {};
    double getGlobalPhase() const { return globalPhase; }
    int activeVoices() const { int c = 0; for (auto& v : voices) c += v.active ? 1 : 0; return c; }

private:
    struct Voice
    {
        bool active = false;
        int note = 60;
        float velocity = 1.0f;
        uint64_t age = 0;
        double phase = 0.0;
        juce::ADSR adsr;
        float gain = 0.0f;
        alignas (16) float re[rows] {}, im[rows] {}, c[rows] {}, s[rows] {};
        alignas (16) float tone[rows] {}, noise[rows] {}, nz[rows] {}, nk[rows] {}, nscale[rows] {};
        uint32_t rng[rows] {};

        void reset()
        {
            active = false; adsr.reset(); gain = 0.0f;
            std::fill (std::begin (tone), std::end (tone), 0.0f);
            std::fill (std::begin (noise), std::end (noise), 0.0f);
        }
    };

    void handleMidi (const juce::MidiMessage& m, const EngineSettings& s)
    {
        if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity(), s);
        else if (m.isNoteOff()) { for (auto& v : voices) if (v.active && v.note == m.getNoteNumber() && v.adsr.isActive()) v.adsr.noteOff(); }
        else if (m.isPitchWheel()) bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& v : voices) v.adsr.noteOff();
    }

    void noteOn (int note, float vel, const EngineSettings& s)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (x.active && x.note == note) { v = &x; break; }       // same key: reuse
        if (! v) for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (! v)
        {
            v = &voices[0];                                                        // steal the oldest
            for (auto& x : voices) if (x.age < v->age) v = &x;
        }
        const bool fresh = ! v->active;
        v->active = true; v->note = note; v->velocity = vel; v->age = ++ageCounter;
        v->phase = 0.0;
        v->adsr.setParameters (s.adsr);
        v->adsr.noteOn();
        if (fresh)
        {
            juce::Random r ((juce::int64) ageCounter * 7919 + note);
            for (int i = 0; i < rows; ++i)
            {
                const float ph = r.nextFloat() * juce::MathConstants<float>::twoPi;
                v->re[i] = std::cos (ph); v->im[i] = std::sin (ph);
                v->tone[i] = v->noise[i] = v->nz[i] = 0.0f;
                v->rng[i] = (uint32_t) r.nextInt() | 1u;
            }
        }
    }

    void renderChunk (juce::AudioBuffer<float>& out, int start, int len, const InkGrid* grid, const EngineSettings& s)
    {
        const double dphase = s.passesPerSecond * (double) len / sr;
        if (! hostLocked) globalPhase += dphase;
        const float gHead = headPosition (globalPhase, s);
        guiGlobalHead.store (gHead, std::memory_order_relaxed);
        hostLocked = false;

        float levels[rows] {};
        for (int vi = 0; vi < maxVoices; ++vi)
        {
            auto& v = voices[(size_t) vi];
            if (! v.active) { guiVoiceHead[(size_t) vi].store (-1.0f, std::memory_order_relaxed); continue; }
            v.adsr.setParameters (s.adsr);
            v.phase += dphase;
            const float head = s.retrigger ? headPosition (v.phase, s) : gHead;
            guiVoiceHead[(size_t) vi].store (s.retrigger ? head : -1.0f, std::memory_order_relaxed);
            renderVoice (v, out, start, len, grid, s, head, levels);
            if (! v.adsr.isActive()) v.reset();
        }
        for (int r = 0; r < rows; ++r)
        {
            const float old = guiRowLevel[(size_t) r].load (std::memory_order_relaxed);
            guiRowLevel[(size_t) r].store (juce::jmax (levels[r], old * 0.995f), std::memory_order_relaxed);
        }
    }

    void renderVoice (Voice& v, juce::AudioBuffer<float>& out, int start, int len, const InkGrid* grid,
                      const EngineSettings& s, float head, float* levels)
    {
        const float ratio = std::pow (2.0f, ((float) v.note - 60.0f + bend) / 12.0f);
        const float nyq = (float) sr * 0.45f;
        const float x = head * (float) InkGrid::cols;
        const float a = x - s.widthCols * 0.5f, b = x + s.widthCols * 0.5f;
        const float inv = 1.0f / (float) len;

        // targets for this chunk
        float tT[rows], tN[rows];
        float energy = 0.0f;
        const float thr = s.thresh, thrScale = 1.0f / juce::jmax (0.02f, 1.0f - thr);
        for (int r = 0; r < rows; ++r)
        {
            float tone = 0, noise = 0;
            const float f = s.rowFreq[r] * ratio;
            if (grid != nullptr && f > 15.0f && f < nyq)
            {
                const float mean = InkGrid::window (grid->meanRow (r, s.negative), a, b);
                const float peak = InkGrid::window (grid->peakRow (r, s.negative), a, b);
                const float m = juce::jmax (0.0f, (mean - thr) * thrScale);
                const float p = juce::jmax (0.0f, (peak - thr) * thrScale);
                if (m > 0.0f)
                {
                    float amp = std::pow (std::sqrt (m * p), s.gamma);
                    amp *= juce::jmin (1.0f, (nyq - f) / (0.1f * nyq));          // fade out near Nyquist
                    // black strokes are tones, diluted ink is breath
                    const float t = peak < 0.45f ? 0.0f : (peak > 0.82f ? 1.0f : (peak - 0.45f) / 0.37f);
                    const float share = s.wash * (1.0f - t * t * (3.0f - 2.0f * t));
                    tone = amp * (1.0f - share);
                    noise = amp * share * 1.3f;
                }
            }
            tT[r] = tone; tN[r] = noise;
            energy += tone * tone + noise * noise;
        }
        // density compensation: a single line and a black field end up in the same ballpark
        const float norm = 0.09f * std::pow (juce::jmax (1.0f, std::sqrt (energy)), -(1.0f - 0.75f * s.dyn));
        const float gTarget = norm * (0.25f + 0.75f * v.velocity);
        const float g0 = v.gain, dg = (gTarget - g0) * inv;
        v.gain = gTarget;

        // pack active rows
        int idx[rows]; int na = 0;
        for (int r = 0; r < rows; ++r)
            if (tT[r] + tN[r] + v.tone[r] + v.noise[r] > 1.0e-5f) idx[na++] = r;
            else { v.tone[r] = v.noise[r] = 0.0f; }

        for (int k = 0; k < na; ++k)
        {
            const int r = idx[k];
            const float f = s.rowFreq[r] * ratio;
            const float w = juce::MathConstants<float>::twoPi * f / (float) sr;
            v.c[r] = std::cos (w); v.s[r] = std::sin (w);
            const float bw = juce::jlimit (6.0f, 700.0f, f * 0.06f);
            const float kk = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * bw / (float) sr);
            v.nk[r] = kk;
            v.nscale[r] = std::sqrt ((2.0f - kk) / kk) * 1.73f * 0.7071f;
            const float lv = (tT[r] + tN[r]) * gTarget;
            levels[r] = juce::jmax (levels[r], lv * 3.0f);
        }

        float* L = scratchL; float* R = scratchR;
        std::fill (L, L + len, 0.0f); std::fill (R, R + len, 0.0f);
        for (int k = 0; k < na; ++k)
        {
            const int r = idx[k];
            float re = v.re[r], im = v.im[r];
            const float cc = v.c[r], ss = v.s[r];
            float tone = v.tone[r], noise = v.noise[r];
            const float dT = (tT[r] - tone) * inv, dN = (tN[r] - noise) * inv;
            float nz = v.nz[r]; const float nk = v.nk[r], ns = v.nscale[r];
            uint32_t rg = v.rng[r];
            const float pl = s.panL[r], pr = s.panR[r];
            const bool noisy = (noise > 0.0f || tN[r] > 0.0f);
            for (int i = 0; i < len; ++i)
            {
                const float t = re * cc - im * ss;
                im = re * ss + im * cc; re = t;
                float amp = tone;
                if (noisy)
                {
                    rg = rg * 1664525u + 1013904223u;
                    const float wn = (float) (int32_t) rg * (1.0f / 2147483648.0f);
                    nz += nk * (wn - nz);
                    amp += noise * nz * ns;
                }
                const float o = re * amp;
                L[i] += o * pl; R[i] += o * pr;
                tone += dT; noise += dN;
            }
            // keep the rotation on the unit circle
            const float mag = 1.5f - 0.5f * (re * re + im * im);
            v.re[r] = re * mag; v.im[r] = im * mag;
            v.tone[r] = tT[r]; v.noise[r] = tN[r]; v.nz[r] = nz; v.rng[r] = rg;
        }

        float* oL = out.getWritePointer (0, start);
        float* oR = out.getWritePointer (out.getNumChannels() > 1 ? 1 : 0, start);
        for (int i = 0; i < len; ++i)
        {
            const float e = v.adsr.getNextSample() * (g0 + dg * (float) i);
            oL[i] += L[i] * e;
            if (oR != oL) oR[i] += R[i] * e; else oL[i] += R[i] * e;
        }
    }

    double sr = 48000.0;
    std::array<Voice, maxVoices> voices;
    uint64_t ageCounter = 0;
    double globalPhase = 0.0;
    bool hostLocked = false;
    float bend = 0.0f;
    float scratchL[ctrl] {}, scratchR[ctrl] {};
};
}
