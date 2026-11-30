#include "core/LynxBanks.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/FlKeys.h"
#include "core/Harmor.h"
#include "core/HarmorControls.h"
#include "core/ModelParams.h"
#include "core/SytrusEngine.h"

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
    { "Tine Pluck", "Keys", 0.001f, 0.20f, 0.04f, 0.24f, 0.82f, 0.14f },
    { "Soft Bell Pluck", "Keys", 0.001f, 0.56f, 0.02f, 0.38f, 0.90f, 0.06f },
    { "FM Mallet", "Keys", 0.001f, 0.31f, 0.00f, 0.18f, 0.95f, 0.10f },
    { "Dusty Organ", "Keys", 0.012f, 0.20f, 0.88f, 0.10f, 0.65f, 0.16f },
    { "Ambient Bloom", "Pad", 0.78f, 0.92f, 0.74f, 0.95f, 0.36f, 0.14f }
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
    // 42 steps per family: continuous controls sweep smoothly, while discrete controls move through
    // a small set of musically useful modes. This keeps the larger bank from being mostly duplicates.
    const float position = std::clamp ((float) variation / 41.0f, 0.0f, 1.0f);
    const float centered = position * 2.0f - 1.0f;
    const float wiggle = centered * 0.12f;

    if (name.find ("attack") != std::string::npos) return std::clamp (f.attack + wiggle * 0.45f, 0.001f, 0.95f);
    if (name.find ("decay") != std::string::npos) return std::clamp (f.decay + wiggle * 0.65f, 0.02f, 0.98f);
    if (name.find ("sustain") != std::string::npos) return std::clamp (f.sustain + wiggle * 0.80f, 0.0f, 1.0f);
    if (name.find ("release") != std::string::npos) return std::clamp (f.release + wiggle * 0.65f, 0.01f, 0.98f);
    if (name.find ("cutoff") != std::string::npos || name.find ("filter frequency") != std::string::npos)
        return std::clamp (f.cutoff + wiggle * 1.65f, 0.02f, 0.98f);
    if (name.find ("resonance") != std::string::npos)
        return std::clamp (f.resonance + wiggle * 0.75f, 0.0f, 0.9f);
    if (name.find ("pan") != std::string::npos)
        return std::clamp (0.5f + centered * 0.10f, 0.36f, 0.64f);
    if (name.find ("stereo") != std::string::npos || name.find ("width") != std::string::npos)
        return std::clamp (0.18f + 0.72f * position + 0.025f * (float) (family % 3), 0.0f, 1.0f);
    if (name.find ("wave") != std::string::npos || name.find ("shape") != std::string::npos
        || name.find ("kind") != std::string::npos || name.find ("mode") != std::string::npos
        || name.find ("destination") != std::string::npos || name.find ("source") != std::string::npos
        || name.find ("type") != std::string::npos)
        return (float) ((family * 3 + (int) (position * 5.999f)) % 6) / 5.0f;
    if (name.find ("pitch") != std::string::npos || name.find ("transpose") != std::string::npos
        || name.find ("octave") != std::string::npos || name.find ("tune") != std::string::npos)
        return std::clamp (0.5f + wiggle + (float) (family % 3 - 1) * 0.035f, 0.0f, 1.0f);
    if (name.find ("drive") != std::string::npos || name.find ("distortion") != std::string::npos
        || name.find ("overdrive") != std::string::npos)
        return family == 2 || family == 3 ? 0.16f + 0.38f * position : 0.025f + 0.16f * position;
    if (name.find ("volume") != std::string::npos || name.find ("level") != std::string::npos)
        return 0.70f + 0.22f * position;
    if (name.find ("mix") != std::string::npos || name.find ("amount") != std::string::npos
        || name.find ("depth") != std::string::npos || name.find ("feedback") != std::string::npos)
        return std::clamp (0.08f + 0.72f * position + 0.025f * (float) (family % 3), 0.0f, 0.88f);
    if (name.find ("detune") != std::string::npos)
        return 0.40f + 0.20f * position;
    if (name.find ("rate") != std::string::npos || name.find ("speed") != std::string::npos || name.find ("time") != std::string::npos)
        return std::clamp (0.08f + 0.80f * position, 0.0f, 1.0f);

    // Match toggle names as controls, not arbitrary substrings such as the "on" in "modulation".
    const bool toggle = name == "on" || name.ends_with (" on") || name.find ("enable") != std::string::npos
                        || name == "mono" || name.ends_with (" mono") || name.find ("monophonic") != std::string::npos
                        || (name.find ("portamento") != std::string::npos && name.find ("time") == std::string::npos)
                        || name.find ("legato") != std::string::npos
                        || (name.find ("sync") != std::string::npos && name.find ("rate") == std::string::npos);
    if (toggle)
        return (family == 5 || family == 6 || family == 8 || family == 11 || variation % 4 == 0) ? 1.0f : 0.0f;
    return std::nullopt;
}

std::vector<Preset> parameterBank (InstrumentKind kind)
{
    std::vector<Preset> bank;
    const auto* table = modelparams::tableOf (kind);
    if (table == nullptr || table->params == nullptr)
        return bank;

    for (int f = 0; f < (int) std::size (families); ++f)
        for (int v = 0; v < 42; ++v)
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
        for (int v = 0; v < 42; ++v)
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


int digitAfter (const std::string& text, const std::string& marker)
{
    const auto at = text.find (marker);
    if (at == std::string::npos || at + marker.size() >= text.size())
        return -1;
    const auto ch = (unsigned char) text[at + marker.size()];
    return std::isdigit (ch) ? (int) (ch - '0') : -1;
}

std::optional<float> sytrusTarget (const sytrus::Setting& p, int family, int variation)
{
    const auto n = lower (p.name);
    const auto& f = families[family];
    const float position = std::clamp ((float) variation / 41.0f, 0.0f, 1.0f);\n    const float wiggle = (position * 2.0f - 1.0f) * 0.12f;

    if (n == "master level") return 0.88f + wiggle * 0.35f;
    if (n == "master lfo") return 0.5f + wiggle;
    if (n == "master pitch") return 0.5f;
    if (n == "vol attack") return std::clamp (f.attack * 0.75f + wiggle, 0.0f, 1.0f);
    if (n == "vol decay") return std::clamp (f.decay + wiggle, 0.0f, 1.0f);
    if (n == "vol sustain") return std::clamp (f.sustain + wiggle, 0.0f, 1.0f);
    if (n == "vol release") return std::clamp (f.release + wiggle, 0.0f, 1.0f);
    if (n == "flt attack") return std::clamp (f.attack * 0.55f + wiggle, 0.0f, 1.0f);
    if (n == "flt decay") return std::clamp (f.decay * 0.85f + wiggle, 0.0f, 1.0f);
    if (n == "flt sustain") return std::clamp (f.sustain * 0.8f + wiggle, 0.0f, 1.0f);
    if (n == "flt release") return std::clamp (f.release + wiggle, 0.0f, 1.0f);
    if (n == "unison") return std::clamp (0.24f + 0.075f * (float) family + 0.025f * (float) variation, 0.0f, 1.0f);
    if (n == "uni pan") return std::clamp (0.45f + 0.055f * (float) (variation % 8), 0.0f, 1.0f);
    if (n == "uni volume") return 0.78f + 0.025f * (float) (variation % 6);
    if (n == "uni pitch") return 0.12f + 0.045f * (float) ((family + variation) % 8);
    if (n == "uni sub") return family == 0 || family == 1 || family == 2 ? 0.5f : 0.12f;
    if (n == "uni phase") return 0.2f + 0.07f * (float) ((family + variation) % 8);
    if (n == "uni env var") return 0.12f + 0.08f * (float) ((family + variation) % 7);
    if (n == "mod x" || n == "mod y") return 0.5f + wiggle;
    if (n == "porta") return (family <= 2 || family == 3) && variation % 3 == 0 ? 1.0f : 0.0f;
    if (n.find ("oversampling") != std::string::npos || n.find ("env accuracy") != std::string::npos)
        return std::nullopt; // keep the user's live and export quality settings

    // Route a small family-specific subset of FM and RM links. The rest of the loaded patch's matrix is preserved.
    if (n.rfind ("fm op ", 0) == 0 || n.rfind ("rm op ", 0) == 0)
    {
        const int source = digitAfter (n, n.rfind ("fm op ", 0) == 0 ? "fm op " : "rm op ");
        int destination = digitAfter (n, "to op ");
        if (destination < 0)
            destination = digitAfter (n, "to filter ");
        if (source > 0 && destination > 0)
        {
            const int selector = (source * 7 + destination * 5 + family * 3 + variation) % 9;
            if (source == destination || selector >= 3)
                return std::nullopt;
            const float magnitude = 0.25f + 0.055f * (float) ((family + variation) % 5);
            const bool negative = (family + source + destination + variation) % 4 == 0;
            return negative ? 0.5f - magnitude * 0.75f : 0.5f + magnitude;
        }
    }

    if (n.find (" out") != std::string::npos)
    {
        const int op = digitAfter (n, "op ");
        if (op > 0)
            return ((op + family + variation) % 4 == 0) ? 0.55f : 0.83f;
    }
    if (n.find (" fx") != std::string::npos)
        return 0.18f + 0.055f * (float) ((family + variation) % 8);
    if (n.find (" pan") != std::string::npos)
        return std::clamp (0.5f + wiggle * 1.5f, 0.15f, 0.85f);
    return std::nullopt;
}

std::optional<float> harmorTarget (const harmorui::Control& p, int family, int variation)
{
    const auto n = lower (p.name);
    const auto& f = families[family];
    const float position = std::clamp ((float) variation / 41.0f, 0.0f, 1.0f);\n    const float wobble = (position * 2.0f - 1.0f) * 0.12f;

    if (n.find ("phase start") != std::string::npos) return 0.08f + 0.035f * (float) (variation % 6);
    if (n.find ("phase randomness") != std::string::npos) return family == 4 || family == 6 ? 0.38f : 0.08f;
    if (n.find ("timbre mix") != std::string::npos) return std::clamp (0.35f + 0.045f * (float) ((family + variation) % 7), 0.0f, 1.0f);
    if (n.find ("sub level") != std::string::npos) return family <= 2 ? 0.48f + wobble : 0.16f;
    if (n.find ("low harmonics protection") != std::string::npos) return 0.55f;
    if (n.find ("clip threshold") != std::string::npos) return 0.88f;
    if (n.find ("fx send") != std::string::npos) return family == 5 || family == 6 || family == 7 ? 0.42f : 0.12f;
    if (n.find ("volume envelope amount") != std::string::npos) return 0.78f;
    if (n.find ("volume") != std::string::npos) return std::clamp (0.78f + wobble, 0.55f, 0.95f);
    if (n.find ("auto gain") != std::string::npos) return 0.86f;
    if (n.find ("tremolo depth") != std::string::npos) return family == 5 || family == 6 ? 0.22f + wobble : 0.04f;
    if (n.find ("tremolo stereo gap") != std::string::npos) return 0.38f + 0.05f * (float) (variation % 7);
    if (n.find ("blur mix") != std::string::npos) return family == 5 || family == 6 ? 0.42f + wobble : 0.08f;
    if (n.find ("time blur attack") != std::string::npos) return f.attack * 0.8f + 0.04f;
    if (n.find ("time blur decay") != std::string::npos) return f.release + 0.12f;
    if (n.find ("harmonic blur") != std::string::npos) return family == 6 ? 0.45f : 0.12f;
    if (n.find ("prism amount") != std::string::npos) return family == 4 || family == 6 ? 0.35f + wobble : 0.08f;
    if (n.find ("harmonizer amount") != std::string::npos) return family == 4 || family == 7 ? 0.28f : 0.04f;
    if (n.find ("harmonizer width") != std::string::npos) return 0.45f + 0.05f * (float) (variation % 6);
    if (n.find ("harmonizer strength") != std::string::npos) return 0.5f;
    if (n.find ("unison order") != std::string::npos) return 0.35f + 0.075f * (float) (variation % 6);
    if (n.find ("unison type") != std::string::npos) return (float) ((family + variation) % 5) / 4.0f;
    if (n.find ("unison alternate phase") != std::string::npos) return variation % 2 == 0 ? 1.0f : 0.0f;
    if (n.find ("unison panning") != std::string::npos) return 0.48f + 0.055f * (float) (variation % 7);
    if (n.find ("unison pitch") != std::string::npos) return 0.18f + 0.05f * (float) (variation % 7);
    if (n.find ("vibrato depth") != std::string::npos) return family == 3 || family == 5 ? 0.12f : 0.025f;
    if (n.find ("vibrato speed") != std::string::npos) return 0.45f + wobble;
    if (n.find ("frequency") != std::string::npos) return std::clamp (f.cutoff + wobble, 0.05f, 0.95f);
    if (n.find ("resonance") != std::string::npos) return std::clamp (f.resonance + wobble, 0.02f, 0.85f);
    if (n.find ("filter") != std::string::npos && n.find ("width") != std::string::npos) return 0.5f + wobble;
    if (n.find ("filter") != std::string::npos && n.find ("envelope amount") != std::string::npos) return 0.5f + wobble;
    if (n.find ("pluck time") != std::string::npos) return family == 7 ? 0.72f : 0.22f;
    if (n.find ("phaser mix") != std::string::npos) return family == 6 || family == 7 ? 0.3f : 0.08f;
    if (n.find ("phaser speed") != std::string::npos) return 0.15f + 0.08f * (float) (variation % 7);
    if (n.find ("part a / b mix") != std::string::npos) return 0.5f + wobble;
    if (n.find ("mod x") != std::string::npos || n.find ("mod y") != std::string::npos || n.find ("mod z") != std::string::npos)
        return 0.5f + wobble;
    if (n.find ("portamento") != std::string::npos) return family <= 2 && variation % 3 == 0 ? 1.0f : 0.0f;
    if (n.find ("legato") != std::string::npos) return family == 3 && variation % 2 == 0 ? 1.0f : 0.0f;
    if (n.find ("global pitch") != std::string::npos) return 0.5f;
    if (n.find ("delay on") != std::string::npos || n.find ("reverb on") != std::string::npos)
        return family == 5 || family == 6 || family == 7 ? 1.0f : 0.0f;
    if (n.find ("delay feedback") != std::string::npos) return 0.24f + 0.07f * (float) (variation % 6);
    if (n.find ("delay volume") != std::string::npos || n.find ("reverb wet") != std::string::npos)
        return family == 5 || family == 6 || family == 7 ? 0.36f + wobble : 0.08f;
    return std::nullopt;
}

} // namespace

std::vector<Preset> sytrusBank()
{
    std::vector<Preset> bank;
    for (int f = 0; f < (int) std::size (families); ++f)
        for (int v = 0; v < 42; ++v)
        {
            const auto name = std::string (families[f].name) + " " + (v < 9 ? "0" : "") + std::to_string (v + 1);
            bank.push_back ({ name, families[f].category, { "factory", "lynx", "sytrus", lower (families[f].category) },
                              [f, v] (ChannelDef& channel) {
                                  if (channel.instrument != InstrumentKind::sytrus || ! sytrus::stateUsable (channel.pluginState))
                                      return;
                                  const auto& settings = sytrus::settings();
                                  for (int i = 0; i < (int) settings.size(); ++i)
                                      if (const auto value = sytrusTarget (settings[(std::size_t) i], f, v))
                                      {
                                          const auto raw = (int) std::lround ((float) settings[(std::size_t) i].low
                                                       + *value * (float) (settings[(std::size_t) i].high - settings[(std::size_t) i].low));
                                          sytrus::setSetting (channel.pluginState, i, raw);
                                      }
                              } });
        }
    return bank;
}

std::vector<Preset> harmorBank()
{
    std::vector<Preset> bank;
    for (int f = 0; f < (int) std::size (families); ++f)
        for (int v = 0; v < 42; ++v)
        {
            const auto name = std::string (families[f].name) + " " + (v < 9 ? "0" : "") + std::to_string (v + 1);
            bank.push_back ({ name, families[f].category, { "factory", "lynx", "harmor", lower (families[f].category) },
                              [f, v] (ChannelDef& channel) {
                                  if (channel.instrument != InstrumentKind::harmor)
                                      return;
                                  if (const auto upgraded = harmorUpgradeState (channel.pluginState))
                                      channel.pluginState = *upgraded;
                                  if (! harmorStateUsable (channel.pluginState))
                                      return;
                                  for (const auto& control : harmorui::controls())
                                      if (const auto target = harmorTarget (control, f, v))
                                      {
                                          const auto shown = (std::int32_t) std::lround ((float) control.low
                                                           + *target * (float) (control.high - control.low));
                                          const auto raw = control.invert ? control.low + control.high - shown : shown;
                                          const auto at = harmorParamOffset (channel.pluginState, control.part, control.index);
                                          if (at < 0 || (std::size_t) at + 4 > channel.pluginState.size())
                                              continue;
                                          const std::int32_t value = raw;
                                          std::memcpy (channel.pluginState.data() + at, &value, 4);
                                      }
                              } });
        }
    return bank;
}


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
        for (int v = 0; v < 64; ++v)
        {
            const auto name = std::string (tones[f].name) + " " + (v < 9 ? "0" : "") + std::to_string (v + 1);
            bank.push_back ({ name, tones[f].category, { "factory", "lynx", "boobass", "bass" },
                              [f, v] (ChannelDef& channel) {
                                  if (channel.instrument != InstrumentKind::boobass || channel.samplePath.empty())
                                      return;
                                  const auto& t = tones[f];
                                  const float n = ((float) v / 63.0f - 0.5f) * 0.18f;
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
