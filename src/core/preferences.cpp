#include "core/preferences.h"

#include "base/settings.h"

#include <algorithm>

namespace core {

Preferences::Preferences(cutefish::base::Settings& settings)
    : m_settings(settings)
{
    m_monoAudio = settings.boolValue("player/mono", false);
    m_gapless = settings.boolValue("player/gapless", true);
    m_normalizeVolume = settings.boolValue("player/normalize", false);
    m_crossfadePreference = int(std::clamp<int64_t>(settings.intValue("player/crossfade_seconds", 3), 1, 5));
    m_crossfadeSeconds = int(std::clamp<int64_t>(settings.intValue("player/crossfade", 0), 0, 5));
    if (m_crossfadeSeconds == 0) {
        // Antes el submenú de Controles guardaba 0 como desactivado.
        m_crossfadePreference = int(std::clamp<int64_t>(settings.intValue("player/crossfade_seconds", 3), 1, 5));
    } else {
        m_crossfadePreference = m_crossfadeSeconds;
    }
    m_menubarPlayer = settings.boolValue("topbar/player", true);
    m_youtubeMusic = settings.boolValue("youtube/enabled", true);
    m_updatePolicy = settings.stringValue("updates/policy", "ask") == "auto" ? UpdatePolicy::Automatic : UpdatePolicy::Ask;
}

void Preferences::storeBool(const char* key, bool value)
{
    m_settings.setValue(key, value);
}

void Preferences::setMonoAudio(bool mono)
{
    if (mono == m_monoAudio)
        return;
    m_monoAudio = mono;
    storeBool("player/mono", mono);
    changed.emit();
}

void Preferences::setGapless(bool gapless)
{
    if (gapless == m_gapless)
        return;
    m_gapless = gapless;
    storeBool("player/gapless", gapless);
    changed.emit();
}

void Preferences::setNormalizeVolume(bool normalize)
{
    if (normalize == m_normalizeVolume)
        return;
    m_normalizeVolume = normalize;
    storeBool("player/normalize", normalize);
    changed.emit();
}

void Preferences::setCrossfade(bool on)
{
    if (on == crossfade())
        return;
    m_crossfadeSeconds = on ? m_crossfadePreference : 0;
    m_settings.setValue("player/crossfade", m_crossfadeSeconds);
    changed.emit();
}

void Preferences::setCrossfadeSeconds(int seconds)
{
    seconds = std::clamp(seconds, 1, 5);
    if (seconds == m_crossfadePreference && (m_crossfadeSeconds == seconds || m_crossfadeSeconds == 0))
        return;
    m_crossfadePreference = seconds;
    m_settings.setValue("player/crossfade_seconds", seconds);
    if (m_crossfadeSeconds > 0) {
        m_crossfadeSeconds = seconds;
        m_settings.setValue("player/crossfade", seconds);
    }
    changed.emit();
}

void Preferences::setMenubarPlayer(bool visible)
{
    if (visible == m_menubarPlayer)
        return;
    m_menubarPlayer = visible;
    storeBool("topbar/player", visible);
    changed.emit();
}

void Preferences::setYouTubeMusic(bool enabled)
{
    if (enabled == m_youtubeMusic)
        return;
    m_youtubeMusic = enabled;
    storeBool("youtube/enabled", enabled);
    changed.emit();
}

void Preferences::setUpdatePolicy(UpdatePolicy policy)
{
    if (policy == m_updatePolicy)
        return;
    m_updatePolicy = policy;
    m_settings.setValue("updates/policy", policy == UpdatePolicy::Automatic ? "auto" : "ask");
    changed.emit();
}

} // namespace core
