#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace core {

// Un preset del ecualizador: su nombre (los de fábrica en español, para
// traducir con i18n::tr), la ganancia de cada banda y si es propio del usuario.
struct EqualizerPreset
{
    std::string name;
    std::array<double, 9> gains {};
    bool custom = false;
};

// Ecualizador gráfico de 9 bandas, de 62 Hz a 16 kHz, con ganancia de
// -12 a +12 dB por banda. Se aplica como cadena de filtros de mpv.
class Equalizer
{
public:
    static constexpr size_t kBands = 9;
    static constexpr double kMinGain = -12.0;
    static constexpr double kMaxGain = 12.0;
    static constexpr std::array<int, kBands> kFrequencies = {62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};

    // Los presets de fábrica: plano, graves, clásica, dance, rock, agudos…
    static const std::vector<EqualizerPreset>& presets();
    // Índice del preset con estas ganancias, o -1 si son propias.
    static int findPreset(const std::array<double, kBands>& gains);
    int presetIndex() const { return findPreset(m_gains); }

    const std::array<double, kBands>& gains() const { return m_gains; }
    double gain(size_t band) const { return m_gains.at(band); }
    void setGain(size_t band, double gain);
    void setGains(const std::array<double, kBands>& gains);
    void reset();

    // Cierto si alguna banda se aparta de 0 dB.
    bool active() const;

    // Cadena `af` para libmpv; vacía cuando todas las bandas están a 0 dB.
    std::string filter() const;

    std::string serialize() const;
    static Equalizer deserialize(std::string_view text);

    // Presets propios guardados en la configuración: una cadena por preset.
    static std::string encodeCustomPreset(std::string_view name, const std::array<double, kBands>& gains);
    static std::optional<EqualizerPreset> decodeCustomPreset(std::string_view entry);
    static std::vector<std::string> encodeCustomPresets(const std::vector<EqualizerPreset>& presets);
    static std::vector<EqualizerPreset> decodeCustomPresets(const std::vector<std::string>& entries);

private:
    static double clampGain(double gain);

    std::array<double, kBands> m_gains {};
};

} // namespace core
