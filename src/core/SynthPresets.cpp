#include "core/SynthPresets.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace lynx
{
std::vector<std::pair<std::string, SynthSettings>> synthPresets()
{
    using W = Waveform;
    auto make = [] (std::array<SynthOscillator, 3> osc, float a, float d, float s, float r, float cutoff, float res) {
        SynthSettings p;
        p.osc = osc;
        p.attack = a;
        p.decay = d;
        p.sustain = s;
        p.release = r;
        p.cutoff = cutoff;
        p.resonance = res;
        return p;
    };

    std::vector<std::pair<std::string, SynthSettings>> bank = {
        { "Default", SynthSettings {} },
        { "808 Bass", make ({ SynthOscillator { W::sine, -1, 0, 1.0f }, { W::triangle, 0, 0, 0.15f }, {} }, 0.002f, 1.2f, 0.0f, 0.3f, 4000.0f, 0.0f) },
        { "Reese Bass", make ({ SynthOscillator { W::saw, -1, -12, 0.7f }, { W::saw, -1, 12, 0.7f }, { W::square, -2, 0, 0.3f } }, 0.005f, 0.3f, 1.0f, 0.15f, 900.0f, 0.3f) },
        { "Lead", make ({ SynthOscillator { W::saw, 0, -7, 0.6f }, { W::saw, 0, 7, 0.6f }, { W::square, 1, 0, 0.2f } }, 0.01f, 0.2f, 0.8f, 0.2f, 6000.0f, 0.2f) },
        { "Supersaw", make ({ SynthOscillator { W::saw, 0, -18, 0.6f }, { W::saw, 0, 0, 0.6f }, { W::saw, 0, 18, 0.6f } }, 0.02f, 0.4f, 0.8f, 0.4f, 9000.0f, 0.1f) },
        { "Pad", make ({ SynthOscillator { W::saw, 0, -9, 0.5f }, { W::triangle, 1, 9, 0.5f }, { W::sine, -1, 0, 0.4f } }, 0.8f, 1.0f, 0.7f, 1.5f, 2200.0f, 0.15f) },
        { "Pluck", make ({ SynthOscillator { W::square, 0, 0, 0.7f }, { W::saw, 1, 5, 0.3f }, {} }, 0.001f, 0.25f, 0.0f, 0.2f, 3500.0f, 0.35f) },
        { "Bell", make ({ SynthOscillator { W::sine, 0, 0, 0.8f }, { W::sine, 2, 0, 0.35f }, { W::sine, 3, 3, 0.15f } }, 0.001f, 1.5f, 0.0f, 1.2f, 20000.0f, 0.0f) },
        { "Noise (risers)", make ({ SynthOscillator { W::noise, 0, 0, 0.8f }, {}, {} }, 0.5f, 0.5f, 0.8f, 0.6f, 3000.0f, 0.5f) },
    };
    for (int i = 0; i < 10; ++i)
    {
        const float x = (float) i / 9.0f;
        bank.push_back ({ std::string ("Factory Sub Bass ") + std::to_string (i + 1), make ({ SynthOscillator { W::sine, -1, 0, 0.75f + 0.015f * x }, { W::triangle, 0, 0, 0.12f + 0.025f * x }, { W::sine, -2, 0, 0.12f } }, 0.001f, 0.35f + 0.04f * x, 0.5f + 0.025f * x, 0.12f, 2200.0f + 420.0f * (float) i, 0.05f) });
        bank.push_back ({ std::string ("Factory Reese Bass ") + std::to_string (i + 1), make ({ SynthOscillator { W::saw, -1, -8.0f - (float) i, 0.46f }, { W::saw, -1, 8.0f + (float) i, 0.46f }, { W::square, -2, 0, 0.18f } }, 0.004f, 0.28f + 0.025f * x, 0.82f, 0.18f, 650.0f + 125.0f * (float) i, 0.18f + 0.025f * x) });
        bank.push_back ({ std::string ("Factory Analog Lead ") + std::to_string (i + 1), make ({ SynthOscillator { W::saw, 0, -5.0f - (float) i, 0.55f }, { W::square, 0, 5.0f + (float) i, 0.32f }, { W::triangle, 1, 0, 0.18f } }, 0.006f, 0.24f + 0.03f * x, 0.76f, 0.18f, 3200.0f + 850.0f * (float) i, 0.12f + 0.025f * x) });
        bank.push_back ({ std::string ("Factory Wide Pad ") + std::to_string (i + 1), make ({ SynthOscillator { W::saw, 0, -9.0f - (float) i, 0.48f }, { W::triangle, 1, 9.0f + (float) i, 0.42f }, { W::sine, -1, 0, 0.18f } }, 0.48f + 0.075f * x, 0.8f + 0.08f * x, 0.72f, 0.65f + 0.08f * x, 1400.0f + 420.0f * i, 0.12f) });
        bank.push_back ({ std::string ("Factory Tine Pluck ") + std::to_string (i + 1), make ({ SynthOscillator { W::sine, 0, 0, 0.72f }, { W::sine, 2 + (i % 2), 2.0f + (float) i, 0.28f }, { W::triangle, 1, -2, 0.12f } }, 0.001f, 0.18f + 0.06f * x, 0.04f, 0.2f, 4800.0f + 1000.0f * x, 0.16f + 0.035f * x) });
    }
    return bank;
}


SynthSettings presetForChannelName (const std::string& channelName)
{
    std::string name = channelName;
    std::transform (name.begin(), name.end(), name.begin(), [] (unsigned char c) { return (char) std::tolower (c); });
    auto has = [&name] (const char* word) { return name.find (word) != std::string::npos; };
    auto preset = [] (const char* wanted) {
        for (const auto& [n, s] : synthPresets())
            if (n == wanted)
                return s;
        return SynthSettings {};
    };

    if (has ("808") || has ("sub"))
        return preset ("808 Bass");
    if (has ("reese") || has ("bass") || has ("baixo"))
        return preset ("Reese Bass");
    if (has ("pad") || has ("string") || has ("choir") || has ("atmos") || has ("ambient"))
        return preset ("Pad");
    if (has ("pluck") || has ("arp") || has ("stab"))
        return preset ("Pluck");
    if (has ("bell") || has ("key") || has ("piano") || has ("chord") || has ("rhodes"))
        return preset ("Bell");
    if (has ("supersaw") || has ("saw") || has ("trance"))
        return preset ("Supersaw");
    if (has ("lead") || has ("synth"))
        return preset ("Lead");
    if (has ("riser") || has ("sweep") || has ("noise") || has ("fx") || has ("uplifter") || has ("downlifter"))
        return preset ("Noise (risers)");

    return SynthSettings {};
}
} // namespace lynx
