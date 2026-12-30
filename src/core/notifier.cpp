#include "core/notifier.h"

#include "i18n.h"

#include "core/player.h"
#include "version.h"

#include <chrono>
#include <utility>
#include <vector>

using namespace cutefish::base;

namespace core {

static constexpr std::chrono::milliseconds kDelay {700};
static constexpr int32_t kDuration = 5000;

// El texto admite marcas: las del título de una canción no lo son.
static std::string escaped(const std::string& text)
{
    std::string result;
    for (const char c : text) {
        if (c == '&')
            result += "&amp;";
        else if (c == '<')
            result += "&lt;";
        else if (c == '>')
            result += "&gt;";
        else
            result += c;
    }
    return result;
}

// Guardar una canción le cambia el identificador, pero sigue siendo la misma.
static std::string keyOf(const Track& track)
{
    return track.isOnline() ? track.videoId : std::to_string(track.id);
}

Notifier::Notifier(dbus::Connection* connection, Player& player)
    : m_player(player)
    , m_service(connection, "org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications")
{
    m_delay.setSingleShot(true);
    m_delay.setInterval(kDelay);
    m_delay.onTimeout = [this] { announce(); };
    m_changed = player.changed.connect([this] { playerChanged(); });
    if (!connection)
        return;
    // Llega justo antes que la acción.
    m_activation = m_service.onSignal("ActivationToken", [this](const dbus::Message& message) {
        if (message.argument<uint32_t>(0) == m_id)
            m_token = message.argument<std::string>(1).value_or("");
    });
    m_action = m_service.onSignal("ActionInvoked", [this](const dbus::Message& message) {
        if (m_id != 0 && message.argument<uint32_t>(0) == m_id && onActivated)
            onActivated(std::exchange(m_token, {}));
    });
}

void Notifier::playerChanged()
{
    const Track* track = m_player.current();
    if (!track || !m_player.isPlaying() || keyOf(*track) == m_song)
        return;
    m_song = keyOf(*track);
    m_delay.start();
}

void Notifier::announce()
{
    const Track* track = m_player.current();
    if (!m_enabled || !track || !m_player.isPlaying() || (isWatching && isWatching()))
        return;
    notify(track->title, track->artist, track->cover);
}

void Notifier::notify(const std::string& title, const std::string& text, const std::string& image)
{
    dbus::VariantMap hints;
    hints["desktop-entry"] = std::string("cutefish-music");
    // Que no se acumulen en el centro de notificaciones.
    hints["transient"] = true;
    if (!image.empty())
        hints["image-path"] = image;
    m_call = m_service.callAsync(
            "Notify", [this](const dbus::Reply& reply) { m_id = reply.value<uint32_t>().value_or(0); },
            std::string(version::kName), m_id, std::string("cutefish-music"), title, escaped(text),
            std::vector<std::string> {"default", i18n::tr("Abrir")}, hints, kDuration);
}

} // namespace core
