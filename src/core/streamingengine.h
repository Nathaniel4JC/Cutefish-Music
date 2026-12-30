#pragma once

#include "core/engine.h"

#include <memory>

namespace core {

class Backend;

// Lleva las canciones de YouTube a otro Engine: pide al servicio la dirección
// del audio antes de abrirlas, y otra vez si se corta a la mitad porque la
// dirección caducó o falló la red. Las del disco y las descargadas pasan sin
// cambios.
class StreamingEngine : public Engine
{
public:
    StreamingEngine(std::unique_ptr<Engine> engine, Backend& backend);

    void load(const Track& track) override;
    void stop() override;
    void setPaused(bool paused) override;
    void seek(double seconds) override;
    void setVolume(double volume) override { m_engine->setVolume(volume); }
    void setEqualizer(const Equalizer& equalizer) override { m_engine->setEqualizer(equalizer); }

private:
    enum class State {
        Local,
        // Una de YouTube: sin abrir, esperando la dirección, o abierta.
        Closed,
        Resolving,
        Open,
    };

    void resolve(double start);
    // Falló o terminó antes de tiempo. Falso si ya no vale la pena insistir.
    bool recover();
    void fail();

    std::unique_ptr<Engine> m_engine;
    Backend& m_backend;
    State m_state = State::Local;
    Track m_track;
    bool m_paused = true;
    // Dónde empezar cuando se abra.
    double m_start = 0;
    double m_position = 0;
    double m_duration = 0;
    // Desde dónde se recuperó la última vez; negativo si no hizo falta.
    double m_recoveredAt = -1;
    // Las respuestas a pedidos anteriores no cuentan.
    int m_request = 0;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
};

} // namespace core
