#include "simulatedengine.h"

#include <algorithm>

using namespace std::chrono_literals;

namespace core {

SimulatedEngine::SimulatedEngine()
{
    m_timer.setInterval(250ms);
    m_timer.onTimeout = [this] { tick(); };
}

void SimulatedEngine::load(const Track& track)
{
    m_position = 0;
    m_duration = track.duration;
}

void SimulatedEngine::stop()
{
    m_timer.stop();
    m_position = m_duration = 0;
}

void SimulatedEngine::setPaused(bool paused)
{
    if (paused) {
        m_timer.stop();
        return;
    }
    m_last = std::chrono::steady_clock::now();
    m_timer.start();
}

void SimulatedEngine::seek(double seconds)
{
    m_position = std::clamp(seconds, 0.0, m_duration);
    m_last = std::chrono::steady_clock::now();
}

void SimulatedEngine::tick()
{
    const auto now = std::chrono::steady_clock::now();
    m_position += std::chrono::duration<double>(now - m_last).count();
    m_last = now;
    if (m_position < m_duration) {
        onPosition(m_position);
        return;
    }
    m_timer.stop();
    onFinished();
}

} // namespace core
