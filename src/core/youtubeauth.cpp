#include "core/youtubeauth.h"

#include "core/backend.h"
#include "core/browsercookies.h"
#include "i18n.h"

#include "base/process.h"
#include "base/timer.h"

#include <chrono>

namespace core {

namespace {
// Cada cuánto se mira si el navegador ya tiene la sesión.
constexpr int kPollMs = 2000;
// Cinco minutos esperando; después se deja por si acaso.
constexpr int kMaximumAttempts = 150;
constexpr const char* kYouTubeMusicUrl = "https://music.youtube.com/";
} // namespace

YouTubeAuth::YouTubeAuth(Backend& backend)
    : m_backend(backend)
{
    m_poll.setSingleShot(true);
    m_poll.onTimeout = [this] { pollBrowser(); };
}

void YouTubeAuth::setState(State state)
{
    if (state == m_state)
        return;
    m_state = state;
    changed.emit();
}

void YouTubeAuth::refreshStatus()
{
    if (m_checking || isWaiting() || m_state == State::SignedIn)
        return;
    m_checking = true;
    m_backend.call("authStatus", cutefish::base::json::Value::object(), [this](const auto& result, const std::string& error) {
        m_checking = false;
        if (!error.empty()) {
            // Sin servicio no hay sesión que valga, pero el botón debe quedar
            // disponible para intentarlo cuando vuelva.
            setState(State::SignedOut);
            return;
        }
        const bool signedIn = result["signedIn"].toBool(false);
        m_error.clear();
        setState(signedIn ? State::SignedIn : State::SignedOut);
    });
}

void YouTubeAuth::signIn()
{
    if (isWaiting())
        return;
    m_poll.stop();
    m_error.clear();
    m_attempts = 0;
    setState(State::WaitingForBrowser);
    // El navegador del sistema abre YouTube Music para que el usuario entre.
    cutefish::base::Process::startDetached("xdg-open", {kYouTubeMusicUrl});
    pollBrowser();
}

void YouTubeAuth::cancel()
{
    m_poll.stop();
    m_attempts = kMaximumAttempts;
    m_error.clear();
    setState(State::SignedOut);
}

void YouTubeAuth::signOut()
{
    m_poll.stop();
    m_attempts = kMaximumAttempts;
    m_error.clear();
    m_backend.call("signOut", cutefish::base::json::Value::object(), [this](const auto&, const std::string& error) {
        if (!error.empty()) {
            m_error = error;
            setState(State::Failed);
            return;
        }
        setState(State::SignedOut);
    });
}

void YouTubeAuth::pollBrowser()
{
    if (m_state != State::WaitingForBrowser)
        return;
    if (const auto session = findBrowserSession()) {
        submit(session->cookie);
        return;
    }
    if (++m_attempts >= kMaximumAttempts) {
        m_error = i18n::tr("No se encontró la sesión del navegador");
        setState(State::Failed);
        return;
    }
    m_poll.start(std::chrono::milliseconds(kPollMs));
}

void YouTubeAuth::submit(const std::string& cookie)
{
    setState(State::SigningIn);
    cutefish::base::json::Value params = cutefish::base::json::Value::object();
    params.insert("cookie", cookie);
    m_backend.call("signIn", std::move(params),
                   [this](const auto& result, const std::string& error) { finishSignIn(result, error); });
}

void YouTubeAuth::finishSignIn(const cutefish::base::json::Value& result, const std::string& error)
{
    if (!error.empty()) {
        m_error = error;
        setState(State::Failed);
        return;
    }
    if (!result["signedIn"].toBool(false)) {
        m_error = i18n::tr("YouTube no aceptó la sesión del navegador");
        setState(State::Failed);
        return;
    }
    m_error.clear();
    setState(State::SignedIn);
}

} // namespace core
