#pragma once

#include "base/dbus.h"
#include "base/signal.h"
#include "base/timer.h"

#include <functional>
#include <string>

namespace core {

class Player;
struct Track;

// Avisa de la canción que empieza, con su carátula, si no se está mirando la
// aplicación.
class Notifier
{
public:
    Notifier(cutefish::base::dbus::Connection* connection, Player& player);

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }
    // Un aviso suelto, aunque los de las canciones estén apagados.
    void notify(const std::string& title, const std::string& text, const std::string& image = {});

    // Si la ventana tiene el foco: entonces no hace falta avisar.
    std::function<bool()> isWatching;
    // Se pulsó un aviso.
    std::function<void(const std::string& token)> onActivated;

private:
    void playerChanged();
    void announce();

    Player& m_player;
    cutefish::base::dbus::Proxy m_service;
    bool m_enabled = true;
    // La última anunciada, o que se decidió no anunciar.
    std::string m_song;
    // Pasar varias seguidas avisa solo de la última.
    cutefish::base::Timer m_delay;
    // El aviso a la vista, que el siguiente reemplaza.
    uint32_t m_id = 0;
    std::string m_token;
    cutefish::base::dbus::PendingCall m_call;
    cutefish::base::dbus::Match m_action;
    cutefish::base::dbus::Match m_activation;
    cutefish::base::Subscription m_changed;
};

} // namespace core
