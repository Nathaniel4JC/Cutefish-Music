#include "core/streamingengine.h"

#include "core/backend.h"

#include <filesystem>
#include <utility>

using cutefish::base::json::Value;

namespace core {

// Lo que puede faltar al terminar sin que sea un corte, en segundos: la
// duración que anuncia YouTube es aproximada.
static constexpr double kEndMargin = 5;
// Tras recuperarse, otro corte antes de avanzar esto es un fallo.
static constexpr double kRecoveryProgress = 10;

StreamingEngine::StreamingEngine(std::unique_ptr<Engine> engine, Backend& backend)
    : m_engine(std::move(engine))
    , m_backend(backend)
{
    m_engine->onPosition = [this](double seconds) {
        m_position = seconds;
        onPosition(seconds);
    };
    m_engine->onDuration = [this](double seconds) {
        m_duration = seconds;
        onDuration(seconds);
    };
    m_engine->onFinished = [this] {
        if (m_state != State::Open || m_position >= m_duration - kEndMargin)
            onFinished();
        else if (!recover())
            fail();
    };
    m_engine->onFailed = [this] {
        if (m_state != State::Open)
            onFailed();
        else if (!recover())
            fail();
    };
}

void StreamingEngine::load(const Track& track)
{
    ++m_request;
    m_track = track;
    m_position = 0;
    m_duration = track.duration;
    m_recoveredAt = -1;
    std::error_code error;
    if (!track.isOnline() || (track.isDownloaded() && std::filesystem::exists(track.path, error))) {
        m_state = State::Local;
        m_engine->load(track);
        return;
    }
    // La anterior no sigue sonando mientras llega la dirección.
    m_engine->stop();
    resolve(0);
}

void StreamingEngine::resolve(double start)
{
    m_state = State::Resolving;
    m_start = start;
    m_backend.call("stream", streamParams(m_track),
                   [this, request = ++m_request, alive = std::weak_ptr(m_alive)](const Value& result, const std::string& error) {
                       if (alive.expired() || request != m_request)
                           return;
                       Track source = m_track;
                       source.path = result["url"].toString();
                       if (!error.empty() || source.path.empty()) {
                           fail();
                           return;
                       }
                       m_state = State::Open;
                       m_engine->load(source);
                       if (m_start > 0)
                           m_engine->seek(m_start);
                       m_engine->setPaused(m_paused);
                   });
}

bool StreamingEngine::recover()
{
    if (m_recoveredAt >= 0 && m_position < m_recoveredAt + kRecoveryProgress)
        return false;
    m_recoveredAt = m_position;
    resolve(m_position);
    return true;
}

void StreamingEngine::fail()
{
    m_state = State::Closed;
    m_start = 0;
    onFailed();
}

void StreamingEngine::stop()
{
    ++m_request;
    if (m_state != State::Local)
        m_state = State::Closed;
    m_start = 0;
    m_engine->stop();
}

void StreamingEngine::setPaused(bool paused)
{
    m_paused = paused;
    if (m_state == State::Local || m_state == State::Open)
        m_engine->setPaused(paused);
    else if (m_state == State::Closed && !paused)
        resolve(m_start);
}

void StreamingEngine::seek(double seconds)
{
    if (m_state == State::Local || m_state == State::Open) {
        // Si termina enseguida, cuenta desde aquí.
        m_position = seconds;
        m_recoveredAt = -1;
        m_engine->seek(seconds);
    } else {
        m_start = seconds;
    }
}

} // namespace core
