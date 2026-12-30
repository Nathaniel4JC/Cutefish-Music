#include "core/equalizer.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

namespace core {

const std::vector<EqualizerPreset>& Equalizer::presets()
{
    // Las bandas van de 62 Hz a 16 kHz, en el orden de kFrequencies.
    static const std::vector<EqualizerPreset> list = {
        {"Plano", {0, 0, 0, 0, 0, 0, 0, 0, 0}},
        {"Graves", {6, 5, 4, 2, 0, 0, 0, 0, 0}},
        {"Clásica", {4, 3, 2, 0, -1, -1, 0, 2, 3}},
        {"Dance", {5, 4, 2, 0, -1, -1, 2, 4, 5}},
        {"Rock", {5, 4, 2, 0, -1, 0, 2, 4, 4}},
        {"Agudos", {0, 0, 0, 0, 0, 1, 3, 5, 6}},
        {"Pop", {-1, 2, 4, 4, 2, -1, -1, 2, 3}},
        {"Jazz", {4, 3, 1, 2, -1, -1, 0, 2, 3}},
        {"Voz", {-2, -1, 0, 2, 5, 5, 4, 2, 0}},
        {"Electrónica", {5, 4, 1, 0, -2, 1, 2, 4, 5}},
        {"Acústica", {3, 2, 0, 1, 2, 2, 3, 3, 2}},
    };
    return list;
}

int Equalizer::findPreset(const std::array<double, kBands>& gains)
{
    const auto& all = presets();
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].gains == gains)
            return int(i);
    }
    return -1;
}

double Equalizer::clampGain(double gain)
{
    if (!std::isfinite(gain))
        return 0;
    gain = std::clamp(gain, kMinGain, kMaxGain);
    // Un valor casi nulo equivale a no filtrar esa banda.
    return std::abs(gain) < 0.05 ? 0 : gain;
}

void Equalizer::setGain(size_t band, double gain)
{
    m_gains.at(band) = clampGain(gain);
}

void Equalizer::setGains(const std::array<double, kBands>& gains)
{
    for (size_t i = 0; i < kBands; ++i)
        m_gains[i] = clampGain(gains[i]);
}

void Equalizer::reset()
{
    m_gains.fill(0);
}

bool Equalizer::active() const
{
    return std::any_of(m_gains.begin(), m_gains.end(), [](double gain) { return gain != 0; });
}

std::string Equalizer::filter() const
{
    if (!active())
        return {};
    // Nueve filtros `equalizer` de FFmpeg en cascada, de una octava de ancho,
    // que es la respuesta de un ecualizador gráfico de bandas de octava.
    // Se remuestrea a 48 kHz para que la banda de 16 kHz siempre tenga margen
    // aunque el archivo venga a 8, 16 o 32 kHz.
    std::string result = "lavfi=[aresample=48000,";
    char band[128];
    for (size_t i = 0; i < kBands; ++i) {
        if (i)
            result += ',';
        std::snprintf(band, sizeof band, "equalizer=f=%d:t=o:w=1:g=%.2f", kFrequencies[i], m_gains[i]);
        result += band;
    }
    return result + ']';
}

std::string Equalizer::serialize() const
{
    std::string result;
    char value[32];
    for (size_t i = 0; i < kBands; ++i) {
        if (i)
            result += ',';
        std::snprintf(value, sizeof value, "%.2f", m_gains[i]);
        result += value;
    }
    return result;
}

Equalizer Equalizer::deserialize(std::string_view text)
{
    Equalizer equalizer;
    std::array<double, kBands> gains {};
    size_t start = 0;
    for (size_t i = 0; i < kBands; ++i) {
        const size_t end = text.find(',', start);
        const std::string_view part = text.substr(start, end == std::string_view::npos ? end : end - start);
        double value = 0;
        const auto result = std::from_chars(part.data(), part.data() + part.size(), value);
        if (result.ec == std::errc {} && result.ptr == part.data() + part.size() && !part.empty())
            gains[i] = value;
        if (end == std::string_view::npos)
            break;
        start = end + 1;
    }
    equalizer.setGains(gains);
    return equalizer;
}

std::string Equalizer::encodeCustomPreset(std::string_view name, const std::array<double, kBands>& gains)
{
    Equalizer equalizer;
    equalizer.setGains(gains);
    return std::string(name) + '\t' + equalizer.serialize();
}

std::optional<EqualizerPreset> Equalizer::decodeCustomPreset(std::string_view entry)
{
    const size_t tab = entry.find('\t');
    if (tab == std::string_view::npos)
        return std::nullopt;
    std::string name(entry.substr(0, tab));
    if (name.empty())
        return std::nullopt;
    Equalizer equalizer = deserialize(entry.substr(tab + 1));
    return EqualizerPreset {std::move(name), equalizer.gains(), true};
}

std::vector<std::string> Equalizer::encodeCustomPresets(const std::vector<EqualizerPreset>& presets)
{
    std::vector<std::string> entries;
    for (const EqualizerPreset& preset : presets) {
        if (preset.custom && !preset.name.empty())
            entries.push_back(encodeCustomPreset(preset.name, preset.gains));
    }
    return entries;
}

std::vector<EqualizerPreset> Equalizer::decodeCustomPresets(const std::vector<std::string>& entries)
{
    std::vector<EqualizerPreset> presets;
    for (const std::string& entry : entries) {
        std::optional<EqualizerPreset> preset = decodeCustomPreset(entry);
        if (!preset)
            continue;
        const auto existing = std::find_if(presets.begin(), presets.end(),
                                           [&](const EqualizerPreset& own) { return own.name == preset->name; });
        if (existing != presets.end())
            existing->gains = preset->gains;
        else
            presets.push_back(std::move(*preset));
    }
    return presets;
}

} // namespace core
