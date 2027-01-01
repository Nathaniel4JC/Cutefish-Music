#include "core/player.h"

#include <algorithm>
#include <unordered_set>

namespace core {

static constexpr double kRestartThreshold = 3;
// Tras tantos fallos seguidos el problema no es la canción: un disco
// desmontado, o ninguna salida de sonido.
static constexpr size_t kMaximumFailures = 3;

Player::Player(Library& library, std::unique_ptr<Engine> engine)
    : m_library(library)
    , m_engine(std::move(engine))
{
    m_appliedVolume = m_volume;
    m_engine->setVolume(m_volume);
    m_engine->onPosition = [this](double seconds) {
        m_position = seconds;
        m_failures = 0;
        updateFade();
        positionChanged.emit();
    };
    m_engine->onDuration = [this](double seconds) {
        if (seconds <= 0 || seconds == m_duration)
            return;
        m_duration = seconds;
        updateFade();
        positionChanged.emit();
    };
    m_engine->onFailed = [this] { engineFailed(); };
    m_libraryChanged = library.changed.connect([this] { libraryChanged(); });
    m_coverChanged = library.coverChanged.connect([this](const std::string& url) {
        if (const Track* track = current(); track && track->coverUrl == url)
            changed.emit();
    });
    m_engine->onFinished = [this] { finished(); };
}

const Track* Player::current() const
{
    return m_index < m_queue.size() ? m_library.track(m_queue[m_index]) : nullptr;
}

void Player::play(std::vector<TrackId> queue, size_t index)
{
    if (index >= queue.size())
        return;
    ++m_queueNumber;
    m_source = std::move(queue);
    m_queue = m_source;
    m_index = index;
    m_failures = 0;
    if (m_shuffle)
        shuffleAfterCurrent();
    start();
}

void Player::playShuffled(std::vector<TrackId> queue)
{
    if (queue.empty())
        return;
    m_shuffle = true;
    const size_t index = std::uniform_int_distribution<size_t>(0, queue.size() - 1)(m_random);
    play(std::move(queue), index);
}

void Player::playNext(const std::vector<TrackId>& tracks)
{
    if (!current()) {
        play(tracks, 0);
        return;
    }
    const TrackId id = m_queue[m_index];
    m_queue.insert(m_queue.begin() + long(m_index) + 1, tracks.begin(), tracks.end());
    // En la cola sin mezclar, también detrás de la que suena.
    const auto place = std::ranges::find(m_source, id);
    m_source.insert(place == m_source.end() ? place : place + 1, tracks.begin(), tracks.end());
}

void Player::append(const std::vector<TrackId>& tracks)
{
    if (!current())
        return;
    // Una guardada y la misma de la búsqueda tienen identificadores distintos.
    std::unordered_set<TrackId> known;
    for (TrackId id : m_source) {
        if (const Track* track = m_library.track(id))
            known.insert(track->id);
    }
    std::vector<TrackId> added;
    for (TrackId id : tracks) {
        if (const Track* track = m_library.track(id); track && known.insert(track->id).second)
            added.push_back(id);
    }
    m_source.insert(m_source.end(), added.begin(), added.end());
    if (m_shuffle)
        std::ranges::shuffle(added, m_random);
    m_queue.insert(m_queue.end(), added.begin(), added.end());
}

void Player::start()
{
    const Track* track = current();
    if (!track)
        return;
    m_position = 0;
    m_duration = track->duration;
    m_playing = true;
    m_engine->load(*track);
    m_engine->setPaused(false);
    updateFade();
    changed.emit();
}

void Player::togglePlaying()
{
    if (!current())
        return;
    m_playing = !m_playing;
    m_engine->setPaused(!m_playing);
    changed.emit();
}

void Player::step(bool wrap)
{
    if (m_queue.empty())
        return;
    if (m_index + 1 < m_queue.size()) {
        ++m_index;
        start();
    } else if (wrap) {
        m_index = 0;
        start();
    } else {
        // Fin de la cola: queda la última canción, detenida al inicio.
        m_playing = false;
        m_engine->setPaused(true);
        seek(0);
        changed.emit();
    }
}

void Player::next()
{
    step(m_repeat != Repeat::Off);
}

void Player::finished()
{
    if (m_repeat == Repeat::One)
        start();
    else
        step(m_repeat == Repeat::All);
}

void Player::engineFailed()
{
    const Track* track = current();
    if (!track)
        return;
    ++m_failures;
    failed.emit(Track(*track));
    if (m_failures >= std::min(kMaximumFailures, m_queue.size())) {
        m_failures = 0;
        m_playing = false;
        m_engine->stop();
        changed.emit();
        return;
    }
    step(m_repeat != Repeat::Off);
}

void Player::libraryChanged()
{
    if (m_queue.empty())
        return;
    const auto gone = [this](TrackId id) { return !m_library.track(id); };
    if (gone(m_queue[m_index])) {
        m_engine->stop();
        m_queue.clear();
        m_source.clear();
        m_index = 0;
        m_position = m_duration = 0;
        m_playing = false;
        updateFade();
    } else {
        m_index -= size_t(std::count_if(m_queue.begin(), m_queue.begin() + long(m_index), gone));
        std::erase_if(m_queue, gone);
        std::erase_if(m_source, gone);
    }
    // Los datos de la canción también pueden haber cambiado.
    changed.emit();
}

void Player::previous()
{
    if (!current())
        return;
    if (m_position > kRestartThreshold || (m_index == 0 && m_repeat == Repeat::Off)) {
        seek(0);
        return;
    }
    m_index = m_index == 0 ? m_queue.size() - 1 : m_index - 1;
    start();
}

void Player::seek(double seconds)
{
    if (!current())
        return;
    m_position = std::clamp(seconds, 0.0, m_duration);
    m_engine->seek(m_position);
    updateFade();
    positionChanged.emit();
    seeked.emit();
}

void Player::setVolume(double volume)
{
    volume = std::clamp(volume, 0.0, 1.0);
    if (volume == m_volume)
        return;
    m_volume = volume;
    syncVolume();
    changed.emit();
}

void Player::setCrossfadeSeconds(int seconds)
{
    seconds = std::clamp(seconds, 0, 5);
    if (seconds == m_crossfadeSeconds)
        return;
    m_crossfadeSeconds = seconds;
    updateFade();
    changed.emit();
}

void Player::updateFade()
{
    double gain = 1.0;
    if (m_crossfadeSeconds > 0 && m_duration > 0) {
        const double fade = double(m_crossfadeSeconds);
        const double remaining = m_duration - m_position;
        if (remaining < fade)
            gain = std::min(gain, std::clamp(remaining / fade, 0.0, 1.0));
        if (m_position < fade)
            gain = std::min(gain, std::clamp(m_position / fade, 0.0, 1.0));
    }
    m_fadeGain = gain;
    syncVolume();
}

void Player::syncVolume()
{
    const double value = m_volume * m_fadeGain;
    if (value == m_appliedVolume)
        return;
    m_appliedVolume = value;
    m_engine->setVolume(value);
}

void Player::setMonoAudio(bool mono)
{
    if (mono == m_audioOptions.mono)
        return;
    m_audioOptions.mono = mono;
    m_engine->setAudioOptions(m_audioOptions);
    changed.emit();
}

void Player::setGapless(bool gapless)
{
    if (gapless == m_audioOptions.gapless)
        return;
    m_audioOptions.gapless = gapless;
    m_engine->setAudioOptions(m_audioOptions);
    changed.emit();
}

void Player::setNormalizeVolume(bool normalize)
{
    if (normalize == m_audioOptions.normalizeVolume)
        return;
    m_audioOptions.normalizeVolume = normalize;
    m_engine->setAudioOptions(m_audioOptions);
    changed.emit();
}

void Player::setEqualizerBand(size_t band, double gain)
{
    Equalizer candidate;
    candidate.setGains(m_equalizer.gains());
    candidate.setGain(band, gain);
    if (candidate.gains() == m_equalizer.gains())
        return;
    setEqualizerGains(candidate.gains());
}

void Player::setEqualizerGains(const std::array<double, Equalizer::kBands>& gains)
{
    if (gains == m_equalizer.gains())
        return;
    m_equalizer.setGains(gains);
    m_engine->setEqualizer(m_equalizer);
    equalizerChanged.emit();
}

void Player::resetEqualizer()
{
    setEqualizerGains({});
}

void Player::shuffleAfterCurrent()
{
    std::swap(m_queue.front(), m_queue[m_index]);
    m_index = 0;
    std::shuffle(m_queue.begin() + 1, m_queue.end(), m_random);
}

void Player::setShuffle(bool shuffle)
{
    if (shuffle == m_shuffle)
        return;
    m_shuffle = shuffle;
    if (!m_queue.empty()) {
        if (shuffle) {
            shuffleAfterCurrent();
        } else {
            const TrackId id = m_queue[m_index];
            m_queue = m_source;
            m_index = size_t(std::ranges::find(m_queue, id) - m_queue.begin());
        }
    }
    changed.emit();
}

void Player::setRepeat(Repeat repeat)
{
    if (repeat == m_repeat)
        return;
    m_repeat = repeat;
    changed.emit();
}

void Player::cycleRepeat()
{
    setRepeat(m_repeat == Repeat::Off ? Repeat::All : m_repeat == Repeat::All ? Repeat::One : Repeat::Off);
}

} // namespace core
