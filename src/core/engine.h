#pragma once

#include "core/equalizer.h"
#include "core/library.h"

#include <functional>

namespace core {

// Lo que hace sonar una canción.
class Engine
{
public:
    virtual ~Engine() = default;

    virtual void load(const Track& track) = 0;
    virtual void stop() = 0;
    virtual void setPaused(bool paused) = 0;
    virtual void seek(double seconds) = 0;
    virtual void setVolume(double volume) = 0; // de 0 a 1
    virtual void setEqualizer(const Equalizer& equalizer) { (void)equalizer; }

    std::function<void(double seconds)> onPosition;
    // La duración real, si la del archivo no era exacta.
    std::function<void(double seconds)> onDuration;
    std::function<void()> onFinished;
    // No se pudo abrir o decodificar.
    std::function<void()> onFailed;
};

} // namespace core
