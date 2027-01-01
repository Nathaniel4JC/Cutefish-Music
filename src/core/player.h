#pragma once

#include "base/signal.h"
#include "core/engine.h"

#include <memory>
#include <random>
#include <vector>

namespace core {

enum class Repeat {
    Off,
    All,
    One,
};

// La cola y el estado de la reproducción. La interfaz le da órdenes y
// escucha sus señales; el sonido es cosa del Engine.
class Player
{
public:
    Player(Library& library, std::unique_ptr<Engine> engine);

    Library& library() { return m_library; }
    const Library& library() const { return m_library; }

    // Reemplaza la cola y empieza por la canción en `index`.
    void play(std::vector<TrackId> queue, size_t index);
    // Reemplaza la cola y empieza por una al azar, con el modo aleatorio.
    void playShuffled(std::vector<TrackId> queue);

    // Las pone detrás de la que suena; si no suena ninguna, empieza por ellas.
    void playNext(const std::vector<TrackId>& tracks);
    // Las pone al final de la cola, sin las que ya están.
    void append(const std::vector<TrackId>& tracks);
    // Cambia cada vez que se reemplaza la cola.
    int queueNumber() const { return m_queueNumber; }

    // Nada si no hay canción.
    const Track* current() const;
    bool isPlaying() const { return m_playing; }
    double position() const { return m_position; }
    double duration() const { return m_duration; }
    double volume() const { return m_volume; }
    const Equalizer& equalizer() const { return m_equalizer; }
    bool shuffle() const { return m_shuffle; }
    Repeat repeat() const { return m_repeat; }
    int crossfadeSeconds() const { return m_crossfadeSeconds; }
    const AudioOptions& audioOptions() const { return m_audioOptions; }

    void setMonoAudio(bool mono);
    void setGapless(bool gapless);
    void setNormalizeVolume(bool normalize);
    void setEqualizerBand(size_t band, double gain);
    void setEqualizerGains(const std::array<double, Equalizer::kBands>& gains);
    void resetEqualizer();

    void togglePlaying();
    void next();
    // Vuelve al inicio de la canción si ya lleva más de tres segundos.
    void previous();
    void seek(double seconds);
    void setVolume(double volume);
    void setShuffle(bool shuffle);
    void setRepeat(Repeat repeat);
    void setCrossfadeSeconds(int seconds);
    void cycleRepeat();

    // Cambió algo que no es la posición.
    cutefish::base::Signal<> changed;
    // Cambió la ganancia de alguna banda del ecualizador.
    cutefish::base::Signal<> equalizerChanged;
    cutefish::base::Signal<> positionChanged;
    // La posición saltó.
    cutefish::base::Signal<> seeked;
    // Esta canción no se pudo reproducir.
    cutefish::base::Signal<const Track&> failed;

private:
    void start();
    void finished();
    void engineFailed();
    void libraryChanged();
    void shuffleAfterCurrent();
    void step(bool wrap);
    void updateFade();
    void syncVolume();

    Library& m_library;
    std::unique_ptr<Engine> m_engine;
    // La cola como se pidió, y en el orden en que suena.
    std::vector<TrackId> m_source;
    std::vector<TrackId> m_queue;
    size_t m_index = 0;
    int m_queueNumber = 0;
    bool m_playing = false;
    double m_position = 0;
    double m_duration = 0;
    // Canciones seguidas que no se pudieron abrir.
    size_t m_failures = 0;
    double m_volume = 0.7;
    int m_crossfadeSeconds = 0;
    double m_fadeGain = 1.0;
    double m_appliedVolume = -1.0;
    AudioOptions m_audioOptions;
    Equalizer m_equalizer;
    bool m_shuffle = false;
    Repeat m_repeat = Repeat::Off;
    std::mt19937 m_random {std::random_device {}()};
    cutefish::base::Subscription m_libraryChanged;
    cutefish::base::Subscription m_coverChanged;
};

} // namespace core
