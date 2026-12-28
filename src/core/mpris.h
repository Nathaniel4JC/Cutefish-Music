#pragma once

#include "base/dbus.h"
#include "base/signal.h"

#include <functional>

namespace core {

class Player;

// El reproductor en el escritorio (org.mpris.MediaPlayer2): las teclas
// multimedia y los controles del panel.
class Mpris
{
public:
    // Sin conexión no hace nada.
    Mpris(cutefish::base::dbus::Connection* connection, Player& player);

    std::function<void()> onRaise;
    std::function<void()> onQuit;
    // Reproducir esta dirección.
    std::function<void(const std::string& uri)> onOpen;

private:
    void exportRoot();
    void exportPlayer();
    void playerChanged();
    cutefish::base::dbus::VariantMap metadata() const;
    std::string status() const;

    Player& m_player;
    cutefish::base::dbus::Object m_root;
    cutefish::base::dbus::Object m_object;
    cutefish::base::Subscription m_changed;
    cutefish::base::Subscription m_seeked;
};

} // namespace core
