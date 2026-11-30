#include "core/FlVoiceProcessor.h"
#include "core/LynxBanks.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace lynx::banks
{
namespace
{
using OscParams = std::array<std::int32_t, 21>;

std::vector<std::uint8_t> makeState (const OscParams& p, const std::array<std::uint8_t, 3>& invert = {},
                                     bool am = false)
{
    constexpr std::size_t headerBytes = 0x60;
    std::vector<std::uint8_t> state (headerBytes + (std::size_t) flvp::snapshotSize, 0);
    const std::int32_t version = 14;
    std::memcpy (state.data(), &version, sizeof (version));
    std::memcpy (state.data() + 4, p.data(), p.size() * sizeof (p[0]));
    for (std::size_t i = 0; i < invert.size(); ++i)
        state[0x58 + i] = invert[i] != 0 ? 1 : 0;
    state[0x5b] = am ? 1 : 0;
    state[0x5c] = 0; // keep the mobile-friendly, non-HQ oscillator path
    const auto snapshot = flvp::defaultSnapshot();
    std::copy (snapshot.begin(), snapshot.end(), state.begin() + (std::ptrdiff_t) headerBytes);
    return state;
}

Preset preset (std::string name, std::string category, std::vector<std::string> tags, const OscParams& p,
               const std::array<std::uint8_t, 3>& invert = {}, bool am = false)
{
    auto state = makeState (p, invert, am);
    return { std::move (name), std::move (category), std::move (tags),
             [state = std::move (state)] (ChannelDef& c) { c.pluginState = state; } };
}
} // namespace

std::vector<Preset> threeOscBank()
{
    std::vector<Preset> bank;
    OscParams init {};
    init[1] = 3; // saw
    bank.push_back (preset ("Init Saw", "Init", { "factory", "init", "saw" }, init));

    struct Family
    {
        const char* name;
        const char* category;
        std::array<int, 3> shapes;
        std::array<int, 3> coarse;
        int mix2, mix3;
        bool am;
        const char* tag;
    };
    static constexpr Family families[] {
        { "Deep Sine Sub", "Bass", { 0, 0, 0 }, { 0, -12, 0 }, 64, 0, false, "sub" },
        { "Round Triangle Bass", "Bass", { 1, 1, 0 }, { 0, -12, 12 }, 48, 12, false, "triangle" },
        { "Reese Saw Bass", "Bass", { 3, 3, 2 }, { 0, 0, 0 }, 72, 32, false, "reese" },
        { "Hollow Square Lead", "Lead", { 2, 2, 3 }, { 0, 12, 0 }, 60, 24, false, "square" },
        { "Bright Saw Lead", "Lead", { 3, 4, 3 }, { 0, 0, 12 }, 76, 28, false, "lead" },
        { "Warm Analog Pad", "Pad", { 1, 3, 0 }, { 0, 0, 12 }, 62, 34, false, "pad" },
        { "Glass Bell Keys", "Keys", { 0, 1, 0 }, { 0, 12, 19 }, 36, 22, false, "bell" },
        { "Soft Organ Keys", "Keys", { 2, 2, 1 }, { 0, 0, 12 }, 42, 18, false, "organ" },
        { "Digital Motion FX", "FX", { 5, 3, 4 }, { 0, 7, -12 }, 54, 38, true, "texture" },
        { "Plucked Pulse", "Pluck", { 2, 1, 0 }, { 0, 12, 24 }, 44, 16, false, "pluck" }
    };

    for (std::size_t f = 0; f < std::size (families); ++f)
    {
        const auto& family = families[f];
        for (int i = 0; i < 10; ++i)
        {
            OscParams p {};
            p[0] = (i % 5 - 2) * 9;
            p[1] = family.shapes[0];
            p[2] = family.coarse[0] + (i % 3 - 1) * 2;
            p[3] = (i % 7 - 3) * 12;
            p[4] = (i % 5 - 2) * 8;
            p[5] = (i % 5 - 2) * 5;
            p[6] = std::clamp (family.mix2 + (i % 5 - 2) * 10, 0, 128);

            p[7] = (2 - i % 5) * 8;
            p[8] = family.shapes[1];
            p[9] = family.coarse[1] + (i % 3 - 1) * 3;
            p[10] = (i % 5 - 2) * 10;
            p[11] = (i % 5 - 2) * 6;
            p[12] = (i % 7 - 3) * 6;
            p[13] = std::clamp (family.mix3 + (i % 5 - 2) * 7, 0, 128);

            p[14] = (i % 5 - 2) * 10;
            p[15] = family.shapes[2];
            p[16] = family.coarse[2] + (i % 3 - 1) * 4;
            p[17] = (i % 7 - 3) * 9;
            p[18] = (i % 5 - 2) * 7;
            p[19] = (i % 5 - 2) * 5;
            p[20] = (i * 7 + (int) f * 3) % 65;

            const std::array<std::uint8_t, 3> invert {
                (std::uint8_t) ((i + (int) f) % 7 == 0),
                (std::uint8_t) ((i + (int) f * 2) % 9 == 0),
                (std::uint8_t) ((i + (int) f * 3) % 11 == 0)
            };
            auto tags = std::vector<std::string> { "factory", "3x-osc", family.tag };
            if (family.category == std::string ("Bass"))
                tags.emplace_back ("bass");
            if (family.category == std::string ("Lead"))
                tags.emplace_back ("lead");
            const auto name = std::string (family.name) + " " + (i < 9 ? "0" : "") + std::to_string (i + 1);
            bank.push_back (preset (name, family.category, std::move (tags), p, invert, family.am));
        }
    }
    return bank;
}
} // namespace lynx::banks
