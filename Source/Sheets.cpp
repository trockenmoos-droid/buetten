// BÜTTEN — reading drawings, and drawing them in code
#include "Sheets.h"
#include "BinaryData.h"
#include <cmath>

namespace bt
{
//==============================================================================
// small noise toolkit (deterministic)
namespace
{
inline float hash2 (int x, int y, int seed) noexcept
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float) (h & 0xffffff) / (float) 0xffffff;
}

inline float smooth (float t) noexcept { return t * t * (3.0f - 2.0f * t); }

float valueNoise (float x, float y, int seed) noexcept
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = smooth (x - (float) xi), fy = smooth (y - (float) yi);
    const float a = hash2 (xi, yi, seed), b = hash2 (xi + 1, yi, seed);
    const float c = hash2 (xi, yi + 1, seed), d = hash2 (xi + 1, yi + 1, seed);
    return juce::jmap (fy, juce::jmap (fx, a, b), juce::jmap (fx, c, d));
}

float fbm (float x, float y, int seed, int oct = 4) noexcept
{
    float s = 0, a = 0.5f, n = 0;
    for (int o = 0; o < oct; ++o) { s += a * valueNoise (x, y, seed + o * 31); n += a; x *= 2.03f; y *= 2.03f; a *= 0.5f; }
    return s / n;
}

inline float smoothstep (float a, float b, float x) noexcept
{
    const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

//==============================================================================
// An ink canvas: density 0..1 per pixel, composited onto paper at the end.
struct Canvas
{
    int w, h;
    std::vector<float> d;
    juce::Random rng;

    Canvas (int ww, int hh, int seed) : w (ww), h (hh), d ((size_t) ww * hh, 0.0f), rng (seed) {}

    void add (int x, int y, float a) noexcept
    {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0.0f) return;
        auto& v = d[(size_t) y * w + x];
        v += juce::jmin (1.0f, a) * (1.0f - v);
    }

    // soft-edged disc
    void dot (float cx, float cy, float r, float a) noexcept
    {
        const int x0 = (int) std::floor (cx - r - 1), x1 = (int) std::ceil (cx + r + 1);
        const int y0 = (int) std::floor (cy - r - 1), y1 = (int) std::ceil (cy + r + 1);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
            {
                const float dist = std::hypot ((float) x - cx, (float) y - cy);
                const float cov = juce::jlimit (0.0f, 1.0f, r + 0.5f - dist);
                if (cov > 0) add (x, y, a * cov);
            }
    }

    // Brush along a path. width(t) and ink(t) are sampled per step.
    // dryness > 0 lets single bristles run out of ink -> broken, textured strokes.
    template <typename WidthFn>
    void brush (const juce::Path& path, WidthFn widthAt, float ink, float dryness, int bristles = 0)
    {
        const float len = path.getLength();
        if (len <= 0) return;
        const float maxW = 40.0f;
        const int nb = bristles > 0 ? bristles : 9;
        std::vector<float> load ((size_t) nb), offs ((size_t) nb), wob ((size_t) nb);
        for (int i = 0; i < nb; ++i)
        {
            load[(size_t) i] = 0.8f + 0.4f * rng.nextFloat();
            offs[(size_t) i] = nb == 1 ? 0.0f : ((float) i / (float) (nb - 1)) * 2.0f - 1.0f;
            wob[(size_t) i] = rng.nextFloat() * 100.0f;
        }
        const float step = 0.7f;
        for (float s = 0; s <= len; s += step)
        {
            const float t = s / len;
            const auto p = path.getPointAlongPath (s);
            const auto p2 = path.getPointAlongPath (juce::jmin (len, s + 1.0f));
            auto dir = p2 - p;
            const float dl = std::hypot (dir.x, dir.y);
            if (dl < 1.0e-4f) dir = { 1, 0 }; else dir /= dl;
            const juce::Point<float> nrm { -dir.y, dir.x };
            const float wdt = juce::jlimit (0.6f, maxW, widthAt (t));
            const float br = juce::jmax (0.6f, wdt / (float) nb * 0.9f + 0.35f);
            for (int i = 0; i < nb; ++i)
            {
                auto& L = load[(size_t) i];
                L -= dryness * (0.0015f + 0.004f * rng.nextFloat()) * step;
                if (L < 0.35f && rng.nextFloat() < 0.04f) L += 0.25f;   // bristle catches ink again
                const float live = smoothstep (0.15f, 0.45f, L + 0.15f * (valueNoise (s * 0.08f, wob[(size_t) i], 3) - 0.5f));
                if (live <= 0.01f) continue;
                const float off = offs[(size_t) i] * (wdt * 0.5f - br * 0.5f) + (valueNoise (s * 0.05f, wob[(size_t) i], 9) - 0.5f) * 0.8f;
                dot (p.x + nrm.x * off, p.y + nrm.y * off, br, ink * live * 0.55f);
            }
        }
    }

    // fine pen line with slight pressure variation
    void pen (const juce::Path& path, float width, float ink)
    {
        const float len = path.getLength();
        const int seed = rng.nextInt (10000);
        for (float s = 0; s <= len; s += 0.5f)
        {
            const auto p = path.getPointAlongPath (s);
            const float pr = 0.75f + 0.5f * valueNoise (s * 0.03f, 0.5f, seed);
            const float taper = smoothstep (0.0f, 6.0f, s) * smoothstep (0.0f, 6.0f, len - s);
            dot (p.x, p.y, juce::jmax (0.45f, width * 0.5f * pr * (0.5f + 0.5f * taper)), ink * 0.6f);
        }
    }

    // watercolour wash: irregular blob with pigment granulation and darker edges
    void wash (float cx, float cy, float rx, float ry, float ink, int seed, float edge = 0.35f)
    {
        const int x0 = (int) (cx - rx * 1.4f), x1 = (int) (cx + rx * 1.4f);
        const int y0 = (int) (cy - ry * 1.4f), y1 = (int) (cy + ry * 1.4f);
        for (int y = juce::jmax (0, y0); y <= juce::jmin (h - 1, y1); ++y)
            for (int x = juce::jmax (0, x0); x <= juce::jmin (w - 1, x1); ++x)
            {
                const float dx = ((float) x - cx) / rx, dy = ((float) y - cy) / ry;
                const float r = std::sqrt (dx * dx + dy * dy);
                const float wobble = (fbm ((float) x * 0.012f, (float) y * 0.012f, seed, 4) - 0.5f) * 0.7f;
                const float inside = 1.0f - r + wobble;
                if (inside <= 0) continue;
                const float body = smoothstep (0.0f, 0.05f, inside);
                const float rim = std::exp (-inside * 14.0f) * edge;
                const float gran = 0.75f + 0.5f * hash2 (x / 2, y / 2, seed + 77);
                const float bloom = 0.8f + 0.4f * fbm ((float) x * 0.03f, (float) y * 0.03f, seed + 5, 3);
                add (x, y, ink * body * (bloom + rim) * gran);
            }
    }

    // horizontal soft band (fog, horizon)
    void band (float y, float thick, float ink, int seed, float x0 = 0, float x1 = -1)
    {
        if (x1 < 0) x1 = (float) w;
        for (int yy = juce::jmax (0, (int) (y - thick * 2)); yy < juce::jmin (h, (int) (y + thick * 2)); ++yy)
            for (int x = (int) x0; x < (int) x1; ++x)
            {
                const float off = (fbm ((float) x * 0.004f, 0.3f, seed, 3) - 0.5f) * thick * 1.6f;
                const float dist = std::abs ((float) yy - y - off) / thick;
                const float fade = smoothstep (x0, x0 + 80, (float) x) * smoothstep (x1, x1 - 80, (float) x);
                const float a = ink * std::exp (-dist * dist * 1.6f) * fade * (0.8f + 0.4f * fbm ((float) x * 0.02f, (float) yy * 0.05f, seed + 1, 3));
                add (x, yy, a);
            }
    }
};

juce::Path polyline (const std::vector<juce::Point<float>>& pts)
{
    juce::Path p;
    if (pts.empty()) return p;
    p.startNewSubPath (pts[0]);
    for (size_t i = 1; i + 1 < pts.size(); ++i)
        p.quadraticTo (pts[i], (pts[i] + pts[i + 1]) * 0.5f);
    if (pts.size() > 1) p.lineTo (pts.back());
    return p;
}

auto taper (float base, float in = 0.12f, float out = 0.2f)
{
    return [=] (float t) { return base * (0.25f + 0.75f * smoothstep (0.0f, in, t) * smoothstep (1.0f, 1.0f - out, t)); };
}

juce::Image composite (const Canvas& c, int seed)
{
    auto img = makePaper (c.w, c.h, seed, false);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
    const juce::Colour ink (0xff17150f);
    for (int y = 0; y < c.h; ++y)
        for (int x = 0; x < c.w; ++x)
        {
            const float v = juce::jlimit (0.0f, 1.0f, c.d[(size_t) y * c.w + x]);
            if (v <= 0.002f) continue;
            const auto p = bd.getPixelColour (x, y);
            // dilute ink leans warm grey, dense ink deep black
            const auto mid = ink.interpolatedWith (juce::Colour (0xff4a463c), 1.0f - v);
            bd.setPixelColour (x, y, p.interpolatedWith (mid, juce::jmin (1.0f, v * 1.08f)));
        }
    return img;
}

// pitch helper for the default mapping (Basis C1 = 36, 5 octaves, logarithmic)
float yForNote (float note, int h) { return (float) h * (1.0f - (note - 36.0f) / 60.0f); }

//==============================================================================
// The drawings
constexpr int SW = 1600, SH = 560;

juce::Image drawSeeufer()
{
    Canvas c (SW, SH, 11);
    // far hills
    for (int i = 0; i < 5; ++i)
        c.wash (180.0f + i * 330.0f, 330.0f + c.rng.nextFloat() * 30, 260, 40, 0.16f, 100 + i, 0.5f);
    // horizon and reflections
    c.band (392, 7, 0.55f, 3);
    c.band (430, 12, 0.28f, 4, 60, 1500);
    c.band (478, 16, 0.2f, 5, 200, 1400);
    // ripples: fine pen lines with gaps -> small melodic gestures
    for (int k = 0; k < 9; ++k)
    {
        const float y = 200.0f + k * 22.0f + c.rng.nextFloat() * 10;
        float x = 30 + c.rng.nextFloat() * 120;
        while (x < SW - 60)
        {
            const float len = 70 + c.rng.nextFloat() * 220;
            std::vector<juce::Point<float>> pts;
            const float amp = 3 + c.rng.nextFloat() * 10, ph = c.rng.nextFloat() * 6;
            for (float t = 0; t <= 1.0f; t += 0.05f)
                pts.push_back ({ x + t * len, y + std::sin (ph + t * 6.0f) * amp - t * (k % 2 ? 10 : -6) });
            c.pen (polyline (pts), 1.6f + c.rng.nextFloat(), 0.95f);
            x += len + 40 + c.rng.nextFloat() * 200;
        }
    }
    // reeds on the right: vertical brush strokes -> cluster swells when the head passes
    for (int i = 0; i < 15; ++i)
    {
        const float x = 980 + i * 34 + c.rng.nextFloat() * 20;
        const float top = 170 + c.rng.nextFloat() * 160;
        const float bend = (c.rng.nextFloat() - 0.3f) * 40;
        juce::Path p; p.startNewSubPath (x, 548); p.quadraticTo (x + bend * 0.3f, (548 + top) * 0.5f, x + bend, top);
        c.brush (p, taper (5.0f + c.rng.nextFloat() * 4, 0.02f, 0.5f), 1.0f, 0.4f, 5);
        if (i % 3 == 0) c.wash (x + bend, top + 14, 5, 16, 0.9f, 300 + i, 0.2f);   // seed head
    }
    // birds high up -> short chirps
    for (int b = 0; b < 4; ++b)
    {
        const float bx = 300 + b * 140 + c.rng.nextFloat() * 60, by = 60 + c.rng.nextFloat() * 50;
        juce::Path p; p.startNewSubPath (bx - 12, by - 4); p.quadraticTo (bx - 5, by - 7, bx, by + 2); p.quadraticTo (bx + 5, by - 8, bx + 14, by - 5);
        c.pen (p, 2.0f, 1.0f);
    }
    return composite (c, 11);
}

juce::Image drawGrat()
{
    Canvas c (SW, SH, 23);
    // distant ridge as wash
    std::vector<juce::Point<float>> far;
    for (int x = -20; x <= SW + 20; x += 40)
        far.push_back ({ (float) x, 150.0f + 60.0f * fbm ((float) x * 0.004f, 1.0f, 9, 3) + 30.0f * std::sin ((float) x * 0.006f) });
    for (size_t i = 0; i < far.size(); ++i)
        c.wash (far[i].x, far[i].y + 50, 42, 55, 0.13f, 400 + (int) i, 0.25f);
    // main ridge: a heavy brush stroke with peaks
    std::vector<juce::Point<float>> ridge;
    for (int x = 10; x <= SW - 10; x += 22)
    {
        const float t = (float) x / SW;
        float y = 300.0f - 150.0f * std::pow (std::sin (t * 3.14159f * 2.2f + 0.4f) * 0.5f + 0.5f, 2.0f) - 70.0f * fbm (t * 6.0f, 2.0f, 5, 4);
        ridge.push_back ({ (float) x, y + (c.rng.nextFloat() - 0.5f) * 10.0f });
    }
    c.brush (polyline (ridge), [] (float t) { return 9.0f + 12.0f * std::sin (t * 9.0f) * std::sin (t * 9.0f) + 6.0f * t; }, 1.0f, 0.55f, 11);
    // slopes below the ridge: washes (noise under the tone)
    for (size_t i = 0; i < ridge.size(); i += 2)
        c.wash (ridge[i].x, ridge[i].y + 70, 36, 60, 0.2f, 500 + (int) i, 0.3f);
    // rocks and snow: dry dabs
    for (int i = 0; i < 26; ++i)
    {
        const auto& r = ridge[(size_t) c.rng.nextInt ((int) ridge.size())];
        juce::Path p; const float y = r.y + 30 + c.rng.nextFloat() * 160;
        p.startNewSubPath (r.x, y); p.lineTo (r.x + 10 + c.rng.nextFloat() * 25, y + 6 + c.rng.nextFloat() * 10);
        c.brush (p, taper (4.0f), 0.9f, 1.4f, 4);
    }
    return composite (c, 23);
}

juce::Image drawRegen()
{
    Canvas c (SW, SH, 37);
    struct Cl { float x, y, r; };
    std::vector<Cl> clouds;
    for (int i = 0; i < 9; ++i) clouds.push_back ({ 80.0f + i * 180.0f + c.rng.nextFloat() * 60, 80.0f + c.rng.nextFloat() * 380, 70.0f + c.rng.nextFloat() * 90 });
    for (int i = 0; i < 260; ++i)
    {
        const auto& cl = clouds[(size_t) c.rng.nextInt ((int) clouds.size())];
        const float a = c.rng.nextFloat() * 6.283f, rr = std::sqrt (c.rng.nextFloat()) * cl.r;
        const float x = cl.x + std::cos (a) * rr * 1.3f, y = cl.y + std::sin (a) * rr;
        const float len = 14 + c.rng.nextFloat() * 40;
        juce::Path p; p.startNewSubPath (x, y); p.lineTo (x + len * 0.32f, y + len);
        c.pen (p, 1.3f + c.rng.nextFloat() * 1.4f, 0.75f + 0.25f * c.rng.nextFloat());
    }
    // puddles at the bottom
    for (int i = 0; i < 6; ++i)
        c.wash (150.0f + i * 260.0f + c.rng.nextFloat() * 80, 520, 70 + c.rng.nextFloat() * 50, 14, 0.3f, 700 + i, 0.6f);
    return composite (c, 37);
}

juce::Image drawNebel()
{
    Canvas c (SW, SH, 41);
    for (int i = 0; i < 11; ++i)
        c.wash (c.rng.nextFloat() * SW, 120.0f + c.rng.nextFloat() * 360, 160 + c.rng.nextFloat() * 260, 50 + c.rng.nextFloat() * 70,
                0.1f + 0.14f * c.rng.nextFloat(), 800 + i, 0.15f);
    c.band (300, 26, 0.16f, 12, 0, SW);
    c.band (420, 18, 0.22f, 13, 300, 1450);
    // faint trees in the fog
    for (int i = 0; i < 7; ++i)
    {
        const float x = 160.0f + i * 205.0f + c.rng.nextFloat() * 60, top = 160 + c.rng.nextFloat() * 120;
        juce::Path p; p.startNewSubPath (x, 470); p.lineTo (x + (c.rng.nextFloat() - 0.5f) * 12, top);
        c.brush (p, taper (5.0f, 0.05f, 0.4f), 0.32f, 0.8f, 5);
    }
    return composite (c, 41);
}

juce::Image drawChoral()
{
    Canvas c (SW, SH, 53);
    // C - a - F - G : held brush strokes on the pitches of the default mapping
    const int chords[4][4] = { { 48, 55, 64, 72 }, { 45, 57, 64, 69 }, { 41, 53, 60, 69 }, { 43, 55, 62, 71 } };
    for (int k = 0; k < 4; ++k)
    {
        const float x0 = 30.0f + k * 395.0f, x1 = x0 + 380.0f;
        c.wash ((x0 + x1) * 0.5f, yForNote (60, SH), 190, 150, 0.07f, 900 + k, 0.1f);   // breath
        for (int v = 0; v < 4; ++v)
        {
            const float y = yForNote ((float) chords[k][v], SH);
            std::vector<juce::Point<float>> pts;
            const float s = x0 + c.rng.nextFloat() * 20, e = x1 - c.rng.nextFloat() * 20;
            for (float t = 0; t <= 1.0001f; t += 0.05f)
                pts.push_back ({ s + t * (e - s), y + std::sin (t * 23.0f + v) * 0.6f });
            c.brush (polyline (pts), taper (5.2f, 0.06f, 0.15f), 1.0f, 0.18f, 6);
        }
    }
    return composite (c, 53);
}

juce::Image drawFlechte()
{
    Canvas c (SW, SH, 67);
    for (int k = 0; k < 34; ++k)
    {
        const float cx = 40 + c.rng.nextFloat() * (SW - 80), cy = 40 + c.rng.nextFloat() * (SH - 80);
        const int n = 4 + c.rng.nextInt (20);
        c.wash (cx, cy, 30 + c.rng.nextFloat() * 30, 22 + c.rng.nextFloat() * 20, 0.12f, 1000 + k, 0.5f);
        for (int i = 0; i < n; ++i)
        {
            const float x = cx + (c.rng.nextFloat() - 0.5f) * 70, y = cy + (c.rng.nextFloat() - 0.5f) * 50;
            const float r = 1.5f + c.rng.nextFloat() * 6;
            if (c.rng.nextFloat() < 0.4f)
            {
                juce::Path p; p.addEllipse (x - r, y - r, r * 2, r * 2);
                c.pen (p, 1.5f, 0.9f);
            }
            else c.dot (x, y, r * 0.6f, 0.9f);
        }
    }
    return composite (c, 67);
}

juce::Image drawSpuren()
{
    Canvas c (SW, SH, 79);
    const int melody[16] = { 60, 63, 67, 70, 72, 70, 67, 63, 58, 60, 63, 67, 65, 63, 60, 55 };
    std::vector<juce::Point<float>> trail;
    for (int i = 0; i < 16; ++i)
    {
        const float x = (i + 0.5f) / 16.0f * SW, y = yForNote ((float) melody[i], SH);
        trail.push_back ({ x, y + 40 });
        juce::Path p; p.startNewSubPath (x - 20, y); p.lineTo (x + 22, y + 0.5f);
        c.brush (p, taper (9.0f, 0.15f, 0.35f), 1.0f, 0.25f, 6);
        if (i % 4 == 0) c.dot (x - 26, y + 26, 3.0f, 0.9f);   // a small accent below each beat
    }
    c.brush (polyline (trail), [] (float) { return 30.0f; }, 0.09f, 0.0f, 3);   // faint drag trail
    return composite (c, 79);
}

juce::Image drawMoos()
{
    Canvas c (SW, SH, 97);
    c.band (380, 40, 0.12f, 20);
    for (int i = 0; i < 1800; ++i)
    {
        const float x = c.rng.nextFloat() * SW, y = 420 + std::pow (c.rng.nextFloat(), 0.7f) * 130;
        const float a = (c.rng.nextFloat() - 0.5f) * 2.4f - 1.5708f, len = 5 + c.rng.nextFloat() * 14;
        juce::Path p; p.startNewSubPath (x, y); p.lineTo (x + std::cos (a) * len, y + std::sin (a) * len);
        c.pen (p, 1.1f + c.rng.nextFloat(), 0.7f);
    }
    for (int i = 0; i < 12; ++i)
        c.wash (60.0f + i * 135.0f, 480, 70, 40, 0.3f, 1200 + i, 0.4f);
    // sporophytes: thin stalks with a capsule on top
    for (int i = 0; i < 17; ++i)
    {
        const float x = 60 + c.rng.nextFloat() * (SW - 120), top = 170 + c.rng.nextFloat() * 220;
        juce::Path p; p.startNewSubPath (x, 440); p.quadraticTo (x + 6, (440 + top) * 0.5f, x + (c.rng.nextFloat() - 0.5f) * 20, top);
        c.pen (p, 1.4f, 0.9f);
        const auto e = p.getCurrentPosition();
        c.wash (e.x, e.y - 6, 4, 8, 1.0f, 1300 + i, 0.1f);
    }
    return composite (c, 97);
}

struct GenSheet { const char* name; juce::Image (*draw)(); };
const GenSheet genSheets[] = { { "Seeufer", drawSeeufer }, { "Grat", drawGrat }, { "Regen", drawRegen }, { "Nebel", drawNebel },
                               { "Choral", drawChoral }, { "Flechte", drawFlechte }, { "Spuren", drawSpuren }, { "Moos", drawMoos } };

bool isUiAsset (const juce::String& file)
{
    return file.startsWithIgnoreCase ("paper.") || file.startsWithIgnoreCase ("ink_") || file.equalsIgnoreCase ("README.md");
}
} // namespace

//==============================================================================
juce::Image makePaper (int w, int h, int seed, bool forBackground)
{
    juce::Image img (juce::Image::RGB, w, h, false);
    const juce::Colour base = forBackground ? juce::Colour (0xffece5d5) : juce::Colour (0xfff0ebdf);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float mott = (fbm ((float) x * 0.006f, (float) y * 0.006f, seed, 4) - 0.5f) * 0.07f;
                const float cloud = (fbm ((float) x * 0.03f, (float) y * 0.03f, seed + 9, 3) - 0.5f) * 0.035f;
                const float grain = (hash2 (x, y, seed + 3) - 0.5f) * 0.035f;
                const float v = 1.0f + mott + cloud + grain;
                bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (base.getFloatRed() * v, base.getFloatGreen() * v,
                                                                       base.getFloatBlue() * (v - 0.004f), 1.0f));
            }
    }
    // fibres: short, curly, slightly darker or lighter than the sheet
    juce::Graphics g (img);
    juce::Random r (seed + 1);
    const int nf = (w * h) / 1400;
    for (int i = 0; i < nf; ++i)
    {
        juce::Path p;
        float x = r.nextFloat() * w, y = r.nextFloat() * h, a = r.nextFloat() * 6.283f;
        p.startNewSubPath (x, y);
        const int seg = 2 + r.nextInt (4);
        for (int k = 0; k < seg; ++k)
        {
            a += (r.nextFloat() - 0.5f) * 1.4f;
            const float l = 3 + r.nextFloat() * 9;
            x += std::cos (a) * l; y += std::sin (a) * l;
            p.lineTo (x, y);
        }
        const bool dark = r.nextFloat() < 0.6f;
        g.setColour ((dark ? juce::Colour (0xff8f8676) : juce::Colours::white).withAlpha (dark ? 0.10f + 0.1f * r.nextFloat() : 0.25f));
        g.strokePath (p, juce::PathStrokeType (0.5f + r.nextFloat() * 0.6f));
    }
    // a few inclusions (pressed plant bits), as in handmade paper
    for (int i = 0; i < nf / 60; ++i)
    {
        g.setColour (juce::Colour (0xff7c7258).withAlpha (0.12f + 0.12f * r.nextFloat()));
        const float s = 0.8f + r.nextFloat() * 1.6f;
        g.fillEllipse (r.nextFloat() * w, r.nextFloat() * h, s, s * (0.6f + r.nextFloat()));
    }
    return img;
}

//==============================================================================
std::unique_ptr<InkGrid> analyseImage (const juce::Image& src)
{
    if (! src.isValid()) return {};
    constexpr int sx = 2, sy = 4;
    const int W = InkGrid::cols * sx, H = InkGrid::rows * sy;
    auto img = src.convertedToFormat (juce::Image::ARGB).rescaled (W, H, juce::Graphics::highResamplingQuality);

    std::vector<float> lum ((size_t) W * H);
    int hist[256] = {};
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const auto c = bd.getPixelColour (x, y);
                const float a = c.getFloatAlpha();
                const float l = (0.2126f * c.getFloatRed() + 0.7152f * c.getFloatGreen() + 0.0722f * c.getFloatBlue()) * a + (1.0f - a);
                lum[(size_t) y * W + x] = l;
                ++hist[juce::jlimit (0, 255, (int) (l * 255.0f))];
            }
    }
    auto percentile = [&] (double q)
    {
        const double target = q * (double) W * H;
        double acc = 0;
        for (int i = 0; i < 256; ++i) { acc += hist[i]; if (acc >= target) return (float) i / 255.0f; }
        return 1.0f;
    };
    const float paper = percentile (0.92);
    float black = percentile (0.005);
    if (paper - black < 0.3f) black = paper - 0.3f;
    const float span = juce::jmax (0.05f, paper - black);

    auto grid = std::make_unique<InkGrid>();
    for (int r = 0; r < InkGrid::rows; ++r)
    {
        float* mc = grid->meanCum.data() + (size_t) r * (InkGrid::cols + 1);
        float* pc = grid->peakCum.data() + (size_t) r * (InkGrid::cols + 1);
        float* nmc = grid->negMeanCum.data() + (size_t) r * (InkGrid::cols + 1);
        float* npc = grid->negPeakCum.data() + (size_t) r * (InkGrid::cols + 1);
        mc[0] = pc[0] = nmc[0] = npc[0] = 0.0f;
        for (int c = 0; c < InkGrid::cols; ++c)
        {
            float sum = 0, peak = 0, low = 1;
            for (int y = r * sy; y < (r + 1) * sy; ++y)
                for (int x = c * sx; x < (c + 1) * sx; ++x)
                {
                    const float ink = juce::jlimit (0.0f, 1.0f, (paper - lum[(size_t) y * W + x]) / span);
                    sum += ink;
                    // peak of a 2-pixel vertical average, so lone specks do not count as strokes
                    const float below = y + 1 < H ? juce::jlimit (0.0f, 1.0f, (paper - lum[(size_t) (y + 1) * W + x]) / span) : ink;
                    peak = juce::jmax (peak, 0.5f * (ink + below));
                    low = juce::jmin (low, 0.5f * (ink + below));
                }
            mc[c + 1] = mc[c] + sum / (float) (sx * sy);
            pc[c + 1] = pc[c] + peak;
            nmc[c + 1] = nmc[c] + (1.0f - sum / (float) (sx * sy));
            npc[c + 1] = npc[c] + (1.0f - low);
        }
    }
    return grid;
}

juce::Image makeDisplayImage (const juce::Image& img, int maxW, int maxH)
{
    if (! img.isValid()) return {};
    const double s = juce::jmin (1.0, (double) maxW / img.getWidth(), (double) maxH / img.getHeight());
    auto rgb = img.convertedToFormat (juce::Image::RGB);
    if (s >= 1.0) return rgb;
    return rgb.rescaled (juce::jmax (1, (int) (img.getWidth() * s)), juce::jmax (1, (int) (img.getHeight() * s)),
                         juce::Graphics::highResamplingQuality);
}

const std::vector<SheetInfo>& sheetLibrary()
{
    static const std::vector<SheetInfo> lib = []
    {
        std::vector<SheetInfo> v;
        for (auto& s : genSheets) v.push_back ({ juce::String ("gen:") + s.name, s.name });
        for (int i = 0; i < BuettenAssets::namedResourceListSize; ++i)
        {
            const juce::String file (BuettenAssets::originalFilenames[i]);
            if (isUiAsset (file)) continue;
            auto nm = file.upToLastOccurrenceOf (".", false, false);
            if (nm.length() > 3 && juce::CharacterFunctions::isDigit (nm[0]) && juce::CharacterFunctions::isDigit (nm[1]) && nm[2] == '_')
                nm = nm.substring (3);
            v.push_back ({ "asset:" + file, nm.replaceCharacter ('_', ' ') });
        }
        return v;
    }();
    return lib;
}

juce::String defaultSheetId() { return "gen:Seeufer"; }

juce::Image renderSheet (const juce::String& id)
{
    if (id.startsWith ("gen:"))
    {
        const auto name = id.fromFirstOccurrenceOf ("gen:", false, false);
        for (auto& s : genSheets)
            if (name == s.name) return s.draw();
    }
    else if (id.startsWith ("asset:"))
    {
        const auto file = id.fromFirstOccurrenceOf ("asset:", false, false);
        for (int i = 0; i < BuettenAssets::namedResourceListSize; ++i)
            if (file == BuettenAssets::originalFilenames[i])
            {
                int size = 0;
                if (auto* data = BuettenAssets::getNamedResource (BuettenAssets::namedResourceList[i], size))
                    return juce::ImageFileFormat::loadFrom (data, (size_t) size);
            }
    }
    return {};
}
}
