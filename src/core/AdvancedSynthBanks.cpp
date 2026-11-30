#include "core/LynxBanks.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/FlKeys.h"
#include "core/ModelParams.h"

namespace lynx::banks
{
namespace
{
struct VoiceFamily
{
    const char* name;
    const char* category;
    float attack, decay, sustain, release, cutoff, resonance;
};

constexpr VoiceFamily families[] {
    { "Deep Sub", "Bass", 0.005f, 0.34f, 0.38f, 0.10f, 0.40f, 0.16f },
    { "Wide Reese", "Bass", 0.008f, 0.48f, 0.72f, 0.18f, 0.52f, 0.32f },
    { "Acid Pulse", "Bass", 0.002f, 0.26f, 0.42f, 0.09f, 0.72f, 0.68f },
    { "Analog Lead", "Lead", 0.008f, 0.28f, 0.66f, 0.16f, 0.78f, 0.38f },
    { "Glass Lead", "Lead", 0.001f, 0.52f, 0.08f, 0.42f, 0.92f, 0.12f },
    { "Warm Poly Pad", "Pad", 0.48f, 0.72f, 0.82f, 0.78f, 0.48f, 0.18f },
    { "Dark Atmosphere", "Pad", 0.66f, 0.86f, 0.76f, 0.90f, 0.26f, 0.24f },
    { "Tine Pluck", "Keys", 0.001f, 0.20f, 0.04f, 0.24f, 0.82f, 0.14f }
};

std::string lower (std::string s)
{
    std::transform (s.begin(), s.end(), s.begin(), [] (unsigned char c) { return (char) std::tolower (c); });
    return s;
}

std::optional<float> targetFor (const std::string& rawName, int family, int variation)
{
    const auto name = lower (rawName);
    const auto& f = families[family];
    const float wiggle = ((variation % 6) - 2.5f) * 0.035f;
    if (name.find ("attack") != std::string::npos) return std::clamp (f.attack + wiggle, 0.001f, 0.95f);
    if (name.find ("decay") != std::string::npos) return std::clamp (f.decay + wiggle, 0.02f, 0.98f);
    if (name.find ("sustain") != std::string::npos) return std::clamp (f.sustain + wiggle, 0.0f, 1.0f);
    if (name.find ("release") != std::string::npos) return std::clamp (f.release + wiggle, 0.01f, 0.98f);
    if (name.find ("cutoff") != std::string::npos || name.find ("filter frequency") != std::string::npos)
        return std::clamp (f.cutoff + wiggle * 2.0f, 0.02f, 0.98f);
    if (name.find ("resonance") != std::string::npos)
        return std::clamp (f.resonance + wiggle, 0.0f, 0.9f);
    if (name.find ("pan") != std::string::npos)
        return std::clamp (0.5f + wiggle * 0.5f, 0.35f, 0.65f);
    if (name.find ("stereo") != std::string::npos || name.find ("width") != std::string::npos)
        return std::clamp (0.35f + 0.08f * (float) variation + 0.05f * (float) (family % 3), 0.0f, 1.0f);
    if (name.find ("wave") != std::string::npos || name.find ("shape") != std::string::npos
        || name.find ("kind") != std::string::npos || name.find ("mode") != std::string::npos
        || name.find ("destination") != std::string::npos || name.find ("source") != std::string::npos
        || name.find ("type") != std::string::npos)
        return (float) ((family + variation) % 6) / 5.0f;
    if (name.find ("pitch") != std::string::npos || name.find ("transpose") != std::string::npos
        || name.find ("octave") != std::string::npos || name.find ("tune") != std::string::npos)
        return std::clamp (0.5f + wiggle * 2.0f + (float) (family % 3 - 1) * 0.035f, 0.0f, 1.0f);
    if (name.find ("volume") != std::string::npos || name.find ("level") != std::string::npos)
        return 0.68f + 0.035f * (float) (variation % 5);
    if (name.find ("mix") != std::string::npos || name.find ("amount") != std::string::npos
        || name.find ("depth") != std::string::npos || name.find ("feedback") != std::string::npos)
        return std::clamp (0.18f + 0.09f * (float) ((family + variation) % 7), 0.0f, 0.85f);
    if (name.find ("detune") != std::string::npos)
        return 0.48f + wiggle;
    if (name.find ("rate") != std::string::npos || name.find ("speed") != std::string::npos
        || name.find ("time") != std::string::npos)
        return std::clamp (0.12f + 0.13f * (float) ((family + variation) % 7), 0.0f, 1.0f);
    if (name.find ("on") != std::string::npos || name.find ("enable") != std::string::npos)
        return (family == 5 || family == 6 || variation % 3 == 0) ? 1.0f : 0.0f;
    if (name.find ("drive") != std::string::npos || name.find ("distortion") != std::string::npos
        || name.find ("overdrive") != std::string::npos)
        return family == 2 || family == 3 ? 0.35f + 0.06f * (float) variation : 0.08f;
    return std::nullopt;
}

std::vector<Preset> parameterBank (InstrumentKind kind)
{
    std::vector<Preset> bank;
    const auto* table = modelparams::tableOf (kind);
    if (table == nullptr || table->params == nullptr)
        return bank;

    for (int f = 0; f < (int) std::size (families); ++f)
        for (int v = 0; v < 6; ++v)
        {
            const auto name = std::string (families[f].name) + " " + (v < 9 ? "0" : "") + std::to_string (v + 1);
            bank.push_back ({ name, families[f].category, { "factory", "lynx", "synth", lower (families[f].category) },
                              [kind, f, v] (ChannelDef& channel) {
                                  if (channel.instrument != kind)
                                      return;
                                  const auto* params = modelparams::tableOf (kind);
                                  if (params == nullptr || params->params == nullptr)
                                      return;
                                  for (const auto& p : *params->params)
                                  {
                                      const auto n = lower (p.name);
                                      if (n.find ("step ") != std::string::npos || n.find ("sequence") != std::string::npos
                                          || n.find ("sequencer") != std::string::npos)
                                          continue; // preserve Transistor Bass' musical sequence
                                      if (const auto value = targetFor (p.name, f, v))
                                          modelparams::setValue01 (channel, p.index, *value);
                                  }
                              } });
        }
    return bank;
}

std::vector<Preset> flKeysBank()
{
    std::vector<Preset> bank;
    for (int f = 0; f < (int) std::size (families); ++f)
        for (int v = 0; v < 4; ++v)
        {
            const auto name = std::string (families[f].name) + " " + (v < 9 ? "0" : "") + std::to_string (v + 1);
            bank.push_back ({ name, families[f].category, { "factory", "lynx", "fl-keys", lower (families[f].category) },
                              [f, v] (ChannelDef& channel) {
                                  if (channel.instrument != InstrumentKind::flkeys)
                                      return;
                                  auto state = flkeys::parseState (channel.pluginState);
                                  if (! state)
                                      return; // keep the installed FL Keys wavetable and its samples intact
                                  for (int i = 0; i < 15; ++i)
                                  {
                                      const auto value = targetFor (flkeys::knobRange[i].name, f, v);
                                      if (! value)
                                          continue;
                                      const auto& range = flkeys::knobRange[i];
                                      state->knobs[(std::size_t) i] = (int) std::lround ((float) range.min + *value * (float) (range.max - range.min));
                                  }
                                  channel.pluginState = flkeys::writeState (*state);
                              } });
        }
    return bank;
}
} // namespace


std::vector<Preset> booBassBank()
{
    std::vector<Preset> bank;
    struct Tone { const char* name; const char* category; float bass, mid, treble; };
    static constexpr Tone tones[] {
        { "Round Sub", "Bass", 0.95f, 0.18f, 0.08f },
        { "Warm Finger Bass", "Bass", 0.78f, 0.48f, 0.22f },
        { "Deep Smooth Bass", "Bass", 0.88f, 0.26f, 0.12f },
        { "Midrange Growl", "Bass", 0.62f, 0.86f, 0.24f },
        { "Bright Pick Bass", "Bass", 0.58f, 0.62f, 0.88f },
        { "Vintage Flat", "Bass", 0.52f, 0.52f, 0.52f },
        { "Soft Mellow", "Bass", 0.72f, 0.34f, 0.18f },
        { "Cut Through Mix", "Bass", 0.56f, 0.76f, 0.82f }
    };
    for (int f = 0; f < (int) std::size (tones); ++f)
        for (int v = 0; v < 6; ++v)
        {
            const auto name = std::string (tones[f].name) + " " + (v < 9 ? "0" : "") + std::to_string (v + 1);
            bank.push_back ({ name, tones[f].category, { "factory", "lynx", "boobass", "bass" },
                              [f, v] (ChannelDef& channel) {
                                  if (channel.instrument != InstrumentKind::boobass || channel.samplePath.empty())
                                      return;
                                  const auto& t = tones[f];
                                  const float n = ((v % 6) - 2.5f) * 0.035f;
                                  channel.modelParams = {
                                      std::clamp (t.bass + n, 0.0f, 1.0f) * 65535.0f,
                                      std::clamp (t.mid - n * 0.5f, 0.0f, 1.0f) * 65535.0f,
                                      std::clamp (t.treble + n * 0.7f, 0.0f, 1.0f) * 65535.0f
                                  };
                              } });
        }
    return bank;
}

std::vector<Preset> gmsBank() { return parameterBank (InstrumentKind::gms); }
std::vector<Preset> morphineBank() { return parameterBank (InstrumentKind::morphine); }
std::vector<Preset> ogunBank() { return parameterBank (InstrumentKind::ogun); }
std::vector<Preset> keplerBank() { return parameterBank (InstrumentKind::kepler); }
std::vector<Preset> keplerExoBank() { return parameterBank (InstrumentKind::keplerExo); }
std::vector<Preset> transistorBassBank() { return parameterBank (InstrumentKind::transistorbass); }
std::vector<Preset> miniSynthBank() { return parameterBank (InstrumentKind::minisynth); }
std::vector<Preset> sawerBank() { return parameterBank (InstrumentKind::sawer); }
std::vector<Preset> slayerBank() { return parameterBank (InstrumentKind::slayer); }
std::vector<Preset> flKeysBankFactory() { return flKeysBank(); }
} // namespace lynx::banks
