#pragma once

#include "base/json.h"
#include "base/signal.h"
#include "base/timer.h"

#include <string>

namespace core {

class Backend;

// La sesión de YouTube Music del usuario. Para entrar se abre el navegador
// en YouTube Music y se espera a que inicie sesión; entonces se copian sus
// cookies y el servicio las comprueba y las guarda.
class YouTubeAuth
{
public:
    enum class State {
        Unknown,
        SignedOut,
        WaitingForBrowser,
        SigningIn,
        SignedIn,
        Failed,
    };

    explicit YouTubeAuth(Backend& backend);

    State state() const { return m_state; }
    bool isSignedIn() const { return m_state == State::SignedIn; }
    bool isWaiting() const { return m_state == State::WaitingForBrowser || m_state == State::SigningIn; }
    // El motivo del último fallo.
    const std::string& error() const { return m_error; }

    // Pregunta al servicio si la sesión guardada sigue valiendo.
    void refreshStatus();
    // Abre el navegador en YouTube Music y espera a que haya sesión.
    void signIn();
    // Deja de esperar al navegador.
    void cancel();
    // Olvida la sesión guardada.
    void signOut();

    // Cambió el estado o el error.
    cutefish::base::Signal<> changed;

private:
    void setState(State state);
    void pollBrowser();
    void submit(const std::string& cookie);
    void finishSignIn(const cutefish::base::json::Value& result, const std::string& error);

    Backend& m_backend;
    State m_state = State::Unknown;
    std::string m_error;
    int m_attempts = 0;
    // Ya se preguntó al servicio por la sesión guardada.
    bool m_checking = false;
    // Mira de vez en cuando si el navegador ya tiene la sesión.
    cutefish::base::Timer m_poll;
};

} // namespace core
