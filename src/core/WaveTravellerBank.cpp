#include "core/LynxBanks.h"
#include "core/WaveTraveller.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace lynx::banks
{
namespace
{
using Curve = std::vector<std::pair<float, float>>;

wavetrav::Patch makePatch (int family, int variation, const std::string& name)
{
    auto patch = wavetrav::defaultPatch();
    patch.name = name;
    patch.speedBeats = 0.5f + 0.5f * (float) ((variation + family) % 15);
    patch.absSpeed = 0.35f + 0.22f * (float) ((variation * 3 + family) % 16);
    patch.attackMs = 1.0f + 18.0f * (float) ((variation + family * 2) % 12);
    patch.releaseMs = 12.0f + 35.0f * (float) ((variation * 2 + family) % 18);
    patch.start = 0.02f * (float) (variation % 3);
    patch.end = 1.0f - 0.025f * (float) (variation % 4);
    patch.splineType = variation % 2;
    patch.wave.clear();
    patch.vol.clear();
    patch.mutes = { wavetrav::Mute {} };

    const float bend = ((float) variation / 62.0f - 0.5f) * 0.12f;
    Curve wave;
    switch (family)
    {
        case 0: wave = { { 0.0f, 0.0f }, { 1.0f, 1.0f } }; break; // forward scan
        case 1: wave = { { 0.0f, 1.0f }, { 1.0f, 0.0f } }; break; // reverse scan
        case 2: wave = { { 0.0f, 0.0f }, { 0.5f, 1.0f }, { 1.0f, 0.0f } }; break; // bounce
        case 3: wave = { { 0.0f, 1.0f }, { 0.5f, 0.0f }, { 1.0f, 1.0f } }; break; // reverse bounce
        case 4: wave = { { 0.0f, 0.0f }, { 0.28f, 0.82f }, { 0.66f, 0.32f }, { 1.0f, 1.0f } }; break;
        case 5: wave = { { 0.0f, 0.0f }, { 0.2f, 1.0f }, { 0.4f, 0.08f }, { 0.6f, 0.92f }, { 0.8f, 0.14f }, { 1.0f, 1.0f } }; break;
        case 6: wave = { { 0.0f, 0.0f }, { 0.68f, 0.18f }, { 1.0f, 1.0f } }; break;
        default: wave = { { 0.0f, 0.0f }, { 0.3f, 0.18f }, { 0.72f, 0.9f }, { 1.0f, 0.62f } }; break;
    }
    for (std::size_t i = 0; i < wave.size(); ++i)
    {
        auto y = std::clamp (wave[i].second + bend * (float) ((i % 2 == 0) ? 1 : -1), 0.0f, 1.0f);
        auto point = wavetrav::newPoint (wave[i].first, y);
        point.type = variation % 3 == 0 ? 2 : 1; // cosine or linear segments
        patch.wave.push_back (point);
    }

    Curve volume;
    switch ((family + variation / 3) % 4)
    {
        case 0: volume = { { 0.0f, 1.0f }, { 1.0f, 1.0f } }; break; // sustained
        case 1: volume = { { 0.0f, 1.0f }, { 0.32f, 0.72f }, { 1.0f, 0.0f } }; break; // falling
        case 2: volume = { { 0.0f, 0.0f }, { 0.42f, 0.95f }, { 1.0f, 0.76f } }; break; // swell
        default: volume = { { 0.0f, 1.0f }, { 0.08f, 0.75f }, { 1.0f, 0.0f } }; break; // pluck
    }
    for (std::size_t i = 0; i < volume.size(); ++i)
    {
        const auto y = std::clamp (volume[i].second * (1.0f - 0.015f * (float) (variation % 5)), 0.0f, 1.0f);
        auto point = wavetrav::newPoint (volume[i].first, y);
        point.type = variation % 4 == 0 ? 2 : 1;
        patch.vol.push_back (point);
    }

    if (family == 5)
        patch.mutes = { { true, 0.0f }, { false, 0.25f }, { true, 0.42f }, { false, 0.61f }, { true, 0.78f } };
    // writeState serializes the points, not the derived tables; the loader rebuilds them.
    return patch;
}

void copyPatchSettings (wavetrav::Patch& dest, const wavetrav::Patch& source)
{
    // The 4096-point tables are rebuilt by parseState after the preset is loaded. Copy only the compact curve data.
    dest.speedBeats = source.speedBeats;
    dest.absSpeed = source.absSpeed;
    dest.attackMs = source.attackMs;
    dest.releaseMs = source.releaseMs;
    dest.start = source.start;
    dest.end = source.end;
    dest.splineType = source.splineType;
    dest.name = source.name;
    dest.mutes = source.mutes;
    dest.wave = source.wave;
    dest.vol = source.vol;
}
} // namespace

std::vector<Preset> waveTravellerBank()
{
    std::vector<Preset> bank;
    auto state = wavetrav::defaultState();
    struct Family { const char* name; const char* category; const char* tag; };
    static constexpr Family families[] {
        { "Forward Sweep", "Scratch", "forward" },
        { "Reverse Sweep", "Reverse", "reverse" },
        { "Bounce Scratch", "Scratch", "bounce" },
        { "Reverse Bounce", "Reverse", "bounce" },
        { "Curve Dive", "Motion", "curve" },
        { "Micro Stutter", "Stutter", "stutter" },
        { "Slow Glide", "Texture", "slow" },
        { "Fast Chirp", "Motion", "fast" }
    };
    for (int f = 0; f < (int) std::size (families); ++f)
        for (int i = 0; i < 63; ++i)
        {
            const auto name = std::string (families[f].name) + " " + (i < 9 ? "00" : i < 99 ? "0" : "") + std::to_string (i + 1);
            auto patch = makePatch (f, i, name);
            for (auto& keyPatch : state.patches)
                copyPatchSettings (keyPatch, patch);
            auto bytes = wavetrav::writeState (state);
            bank.push_back ({ name, families[f].category,
                              { "factory", "sample", "wavetraveller", families[f].tag },
                              [bytes = std::move (bytes)] (ChannelDef& c) { c.pluginState = bytes; } });
        }
    return bank;
}
} // namespace lynx::banks
