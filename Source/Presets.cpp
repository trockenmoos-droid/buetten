// BÜTTEN — factory presets "by trockenmoos"
#include "PluginProcessor.h"

namespace bt
{
const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace pid;
    // map: 0 linear, 1 log, 2 Skala   scale: 0 chrom, 1 Dur, 2 Moll, 3 Dorisch, 4 Penta, 5 Moll-Penta, 6 Ganzton, 7 Quinten
    // bars: 0 1/4, 1 1/2, 2 1, 3 2, 4 4, 5 8, 6 16 ...   dir: 0 vor, 1 zurueck, 2 Pendel   ftype: 0 TP, 1 BP, 2 HP
    static const std::vector<FactoryPreset> p = {
        { "Seeufer", "gen:Seeufer", { { rate, 24 }, { width, 0.12f }, { wash, 0.6f }, { att, 0.4f }, { rel, 3.0f }, { mix, 0.35f } } },
        { "Seeufer Pendel", "gen:Seeufer", { { dir, 2 }, { retrig, 1 }, { rate, 10 }, { map, 2 }, { scale, 4 }, { width, 0.06f },
                                             { att, 0.05f }, { dec, 2.0f }, { sus, 0.5f }, { rel, 2.0f }, { mix, 0.4f }, { room, 0.75f } } },
        { "Grat Drone", "gen:Grat", { { rate, 48 }, { width, 0.35f }, { low, 28 }, { range, 4 }, { wash, 0.5f }, { att, 2.5f },
                                      { rel, 6.0f }, { cutoff, 5000 }, { mix, 0.45f }, { room, 0.85f } } },
        { "Grat Linie", "gen:Grat", { { rate, 9 }, { width, 0.03f }, { map, 2 }, { scale, 1 }, { low, 40 }, { range, 3 }, { wash, 0.25f },
                                      { contrast, 0.75f }, { att, 0.01f }, { sus, 0.9f }, { rel, 1.2f }, { mix, 0.3f } } },
        { "Regen Arp", "gen:Regen", { { sync, 1 }, { bars, 3 }, { width, 0.0f }, { map, 2 }, { scale, 4 }, { low, 48 }, { range, 3 },
                                      { contrast, 0.7f }, { wash, 0.3f }, { att, 0.005f }, { dec, 0.6f }, { sus, 0.6f }, { rel, 1.5f },
                                      { mix, 0.35f } } },
        { "Regen Glas", "gen:Regen", { { rate, 14 }, { width, 0.02f }, { map, 0 }, { low, 64 }, { range, 3 }, { wash, 0.2f },
                                       { att, 0.01f }, { rel, 3.0f }, { mix, 0.55f }, { room, 0.9f }, { damp, 0.2f } } },
        { U ("Nebel Fläche"), "gen:Nebel", { { rate, 60 }, { width, 0.5f }, { wash, 1.0f }, { thresh, 0.05f }, { contrast, 0.4f },
                                          { att, 2.0f }, { rel, 6.0f }, { mix, 0.55f }, { room, 0.9f } } },
        { "Nebel Wind", "gen:Nebel", { { rate, 30 }, { width, 0.25f }, { wash, 1.0f }, { thresh, 0.04f }, { ftype, 1 }, { cutoff, 1600 },
                                       { reso, 0.45f }, { att, 1.0f }, { rel, 4.0f }, { mix, 0.45f }, { gain, 3.0f } } },
        { "Choral", "gen:Choral", { { sync, 1 }, { bars, 5 }, { width, 0.06f }, { wash, 0.25f }, { contrast, 0.6f }, { att, 0.6f },
                                    { rel, 3.5f }, { mix, 0.4f }, { room, 0.8f } } },
        { "Choral Orgel", "gen:Choral", { { sync, 1 }, { bars, 5 }, { width, 0.01f }, { map, 2 }, { scale, 0 }, { wash, 0.0f },
                                          { contrast, 0.7f }, { att, 0.04f }, { sus, 1.0f }, { rel, 0.8f }, { cutoff, 6000 }, { mix, 0.3f } } },
        { "Flechte Funken", "gen:Flechte", { { sync, 1 }, { bars, 2 }, { width, 0.0f }, { map, 2 }, { scale, 3 }, { low, 48 },
                                             { range, 4 }, { contrast, 0.65f }, { wash, 0.4f }, { att, 0.003f }, { dec, 0.4f },
                                             { sus, 0.4f }, { rel, 1.0f }, { mix, 0.4f } } },
        { "Flechte Staub", "gen:Flechte", { { rate, 20 }, { width, 0.04f }, { map, 0 }, { low, 30 }, { range, 6 }, { wash, 0.9f },
                                            { thresh, 0.05f }, { att, 0.5f }, { rel, 3.0f }, { ftype, 2 }, { cutoff, 300 }, { mix, 0.5f } } },
        { "Spuren Sequenz", "gen:Spuren", { { sync, 1 }, { bars, 2 }, { retrig, 1 }, { width, 0.0f }, { map, 2 }, { scale, 5 },
                                            { wash, 0.15f }, { contrast, 0.7f }, { att, 0.003f }, { dec, 0.3f }, { sus, 0.8f },
                                            { rel, 0.6f }, { mix, 0.25f } } },
        { U ("Spuren zurück"), "gen:Spuren", { { sync, 1 }, { bars, 3 }, { dir, 1 }, { width, 0.02f }, { map, 2 }, { scale, 3 },
                                           { wash, 0.3f }, { att, 0.02f }, { rel, 1.5f }, { ftype, 0 }, { cutoff, 3500 }, { reso, 0.3f },
                                           { mix, 0.4f } } },
        { "Moos Grund", "gen:Moos", { { rate, 30 }, { width, 0.3f }, { low, 24 }, { range, 3 }, { wash, 0.7f }, { att, 1.5f },
                                      { rel, 5.0f }, { cutoff, 2500 }, { mix, 0.4f } } },
        { "Papier singt", "gen:Nebel", { { rate, 40 }, { width, 0.15f }, { thresh, 0.0f }, { contrast, 0.15f }, { wash, 0.85f },
                                         { map, 2 }, { scale, 7 }, { low, 36 }, { range, 5 }, { att, 1.5f }, { rel, 5.0f },
                                         { mix, 0.6f }, { room, 0.95f }, { gain, -4.0f } } },
        // ---- on Christoph's ink drawings ----
        { "Kreise", "asset:01_Kreise.jpg", { { rate, 16 }, { width, 0.05f }, { map, 0 }, { low, 36 }, { range, 5 }, { wash, 0.5f },
                                             { att, 0.2f }, { rel, 2.5f }, { mix, 0.35f } } },
        { "Notizen", "asset:02_Notizen.jpg", { { sync, 1 }, { bars, 4 }, { width, 0.02f }, { map, 2 }, { scale, 1 }, { contrast, 0.7f },
                                               { wash, 0.35f }, { att, 0.01f }, { dec, 0.8f }, { sus, 0.7f }, { rel, 1.5f }, { mix, 0.3f } } },
        { "Nachtblatt negativ", "asset:04_Nachtblatt.jpg", { { negative, 1 }, { rate, 24 }, { width, 0.08f }, { contrast, 0.6f },
                                                             { thresh, 0.2f }, { wash, 0.6f }, { att, 0.8f }, { rel, 4.0f }, { mix, 0.5f },
                                                             { room, 0.85f } } },
        { "Tropfen", "asset:05_Tropfen.jpg", { { sync, 1 }, { bars, 2 }, { retrig, 1 }, { width, 0.0f }, { map, 2 }, { scale, 3 },
                                               { contrast, 0.75f }, { thresh, 0.25f }, { wash, 0.5f }, { att, 0.003f }, { dec, 0.5f },
                                               { sus, 0.5f }, { rel, 1.2f }, { mix, 0.4f } } },
        { "Wirbel", "asset:07_Wirbel.jpg", { { rate, 30 }, { width, 0.1f }, { wash, 0.85f }, { contrast, 0.55f }, { att, 1.0f },
                                             { rel, 4.0f }, { mix, 0.5f }, { room, 0.8f } } },
        { "Fenster", "asset:08_Fenster.jpg", { { rate, 40 }, { width, 0.2f }, { low, 30 }, { range, 4 }, { wash, 0.7f }, { att, 1.5f },
                                               { rel, 5.0f }, { cutoff, 4000 }, { mix, 0.45f } } },
        { "Geflecht Arp", "asset:09_Geflecht.jpg", { { sync, 1 }, { bars, 3 }, { width, 0.0f }, { map, 2 }, { scale, 4 }, { low, 43 },
                                                      { range, 4 }, { contrast, 0.7f }, { wash, 0.3f }, { att, 0.004f }, { dec, 0.5f },
                                                      { sus, 0.6f }, { rel, 1.2f }, { mix, 0.35f } } },
        { "Nest", "asset:10_Nest.jpg", { { rate, 20 }, { width, 0.05f }, { map, 2 }, { scale, 5 }, { wash, 0.6f }, { att, 0.3f },
                                         { rel, 3.0f }, { ftype, 0 }, { cutoff, 6000 }, { mix, 0.4f } } },
    };
    return p;
}
}
