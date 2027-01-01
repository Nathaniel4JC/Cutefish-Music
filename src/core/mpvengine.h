#pragma once

#include "core/engine.h"

#include <atomic>
#include <memory>
#include <string>

struct mpv_handle;
struct mpv_event;

namespace core {

// El sonido, con libmpv. Sus callbacks llegan por el bucle de eventos del
// hilo que lo crea.
class MpvEngine : public Engine
{
public:
    // Con `silent` no usa la tarjeta de sonido, para las pruebas. Lanza
    // std::runtime_error si mpv no arranca.
    explicit MpvEngine(bool silent = false);
    ~MpvEngine() override;

    void load(const Track& track) override;
    void stop() override;
    void setPaused(bool paused) override;
    void seek(double seconds) override;
    void setVolume(double volume) override;
    void setEqualizer(const Equalizer& equalizer) override;
    void setAudioOptions(const AudioOptions& options) override;

private:
    void applyFilters();
    void open(double start);
    void seekNow(double seconds);
    void drainEvents();
    void handle(const mpv_event& event);

    mpv_handle* m_mpv = nullptr;
    std::string m_path;
    Equalizer m_equalizer;
    AudioOptions m_audioOptions;
    // La entrada pedida: los eventos de las anteriores no cuentan.
    int64_t m_entry = -1;
    bool m_current = false;
    bool m_loaded = false;
    // Terminó, falló o se detuvo: hay que abrirla otra vez para que suene.
    bool m_ended = true;
    bool m_seeking = false;
    // Dónde empezar cuando se abra.
    double m_start = 0;
    double m_reported = -1;
    std::atomic<bool> m_wakeupPosted = false;
    std::function<void()> m_wakeup;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
};

} // namespace core
