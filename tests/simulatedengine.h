#pragma once

#include "base/timer.h"
#include "core/engine.h"

#include <chrono>

namespace core {

// Hace avanzar el tiempo sin emitir sonido, para probar la interfaz.
class SimulatedEngine : public Engine
{
public:
    SimulatedEngine();

    void load(const Track& track) override;
    void stop() override;
    void setPaused(bool paused) override;
    void seek(double seconds) override;
    void setVolume(double) override {}
    void setEqualizer(const Equalizer& equalizer) override { m_equalizer = equalizer; }
    const Equalizer& equalizer() const { return m_equalizer; }

private:
    void tick();

    cutefish::base::Timer m_timer;
    std::chrono::steady_clock::time_point m_last;
    double m_position = 0;
    double m_duration = 0;
    Equalizer m_equalizer;
};

} // namespace core
