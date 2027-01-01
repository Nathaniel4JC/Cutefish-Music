#pragma once

#include "base/signal.h"

namespace cutefish::base {
class Settings;
}

namespace core {

// Cómo se instalan las actualizaciones cuando hay una nueva.
enum class UpdatePolicy {
    // Pregunta antes de descargar e instalar.
    Ask,
    // Descarga e instala sola.
    Automatic,
};

// Las preferencias de la aplicación, guardadas en el archivo de Settings.
// Cada cambio se escribe al momento y avisa por `changed`.
class Preferences
{
public:
    explicit Preferences(cutefish::base::Settings& settings);

    bool monoAudio() const { return m_monoAudio; }
    void setMonoAudio(bool mono);

    bool gapless() const { return m_gapless; }
    void setGapless(bool gapless);

    bool normalizeVolume() const { return m_normalizeVolume; }
    void setNormalizeVolume(bool normalize);

    // El fundido cruzado: encendido y los segundos que recuerda el deslizador.
    bool crossfade() const { return m_crossfadeSeconds > 0; }
    void setCrossfade(bool on);
    // De 1 a 5 segundos: el valor que recuerda el deslizador aunque el fundido
    // esté apagado.
    int crossfadeSeconds() const { return m_crossfadePreference; }
    void setCrossfadeSeconds(int seconds);
    // Lo que se le pasa al reproductor: 0 si está apagado.
    int effectiveCrossfadeSeconds() const { return crossfade() ? m_crossfadeSeconds : 0; }

    // El reproductor de la barra superior.
    bool menubarPlayer() const { return m_menubarPlayer; }
    void setMenubarPlayer(bool visible);

    // La integración con YouTube Music.
    bool youtubeMusic() const { return m_youtubeMusic; }
    void setYouTubeMusic(bool enabled);

    UpdatePolicy updatePolicy() const { return m_updatePolicy; }
    void setUpdatePolicy(UpdatePolicy policy);

    // Cambió alguna preferencia.
    cutefish::base::Signal<> changed;

private:
    void storeBool(const char* key, bool value);

    cutefish::base::Settings& m_settings;
    bool m_monoAudio = false;
    bool m_gapless = true;
    bool m_normalizeVolume = false;
    int m_crossfadeSeconds = 0;
    // El último valor distinto de cero, para volver a él al encenderlo.
    int m_crossfadePreference = 3;
    bool m_menubarPlayer = true;
    bool m_youtubeMusic = true;
    UpdatePolicy m_updatePolicy = UpdatePolicy::Ask;
};

} // namespace core
