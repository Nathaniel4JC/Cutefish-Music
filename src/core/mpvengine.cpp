#include "core/mpvengine.h"

#include "i18n.h"

#include "version.h"

#include "base/event_loop.h"

#include <mpv/client.h>

#include <clocale>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace core {

static constexpr uint64_t kSeekReply = 1;
// Cada cuánto avanza la posición, en segundos.
static constexpr double kPositionStep = 0.2;

MpvEngine::MpvEngine(bool silent)
{
    // mpv no arranca con coma decimal.
    std::setlocale(LC_NUMERIC, "C");
    m_mpv = mpv_create();
    if (!m_mpv)
        throw std::runtime_error(i18n::tr("No se pudo iniciar mpv"));
    const std::pair<const char*, const char*> kOptions[] = {
        {"config", "no"},          {"terminal", "no"},       {"load-scripts", "no"},   {"ytdl", "no"},
        {"idle", "yes"},           {"vid", "no"},            {"audio-display", "no"},  {"sid", "no"},
        {"sub-auto", "no"},        {"audio-file-auto", "no"}, {"cover-art-auto", "no"}, {"input-default-bindings", "no"},
        {"input-media-keys", "no"}, {"network-timeout", "15"}, {"audio-client-name", version::kName},
        // Sonido sin cortes entre canciones; Ajustes lo cambia en caliente.
        {"gapless-audio", "yes"},  {"prefetch-playlist", "yes"}, {"audio-channels", "auto"},
    };
    for (const auto& [name, value] : kOptions)
        mpv_set_option_string(m_mpv, name, value);
    if (silent)
        mpv_set_option_string(m_mpv, "ao", "null");
    if (const int error = mpv_initialize(m_mpv); error < 0) {
        mpv_terminate_destroy(m_mpv);
        throw std::runtime_error(std::string(i18n::tr("No se pudo iniciar mpv: ")) + mpv_error_string(error));
    }
    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);

    // Llega desde un hilo de mpv, que no puede llamar a mpv.
    m_wakeup = [this, loop = cutefish::base::EventLoop::current()->handle(), alive = std::weak_ptr(m_alive)] {
        if (m_wakeupPosted.exchange(true))
            return;
        loop.post([this, alive] {
            if (alive.lock())
                drainEvents();
        });
    };
    mpv_set_wakeup_callback(m_mpv, [](void* self) { static_cast<MpvEngine*>(self)->m_wakeup(); }, this);
}

MpvEngine::~MpvEngine()
{
    mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
    mpv_terminate_destroy(m_mpv);
}

void MpvEngine::load(const Track& track)
{
    m_path = track.path;
    open(0);
}

void MpvEngine::open(double start)
{
    m_start = start;
    m_current = m_loaded = m_seeking = m_ended = false;
    m_reported = -1;
    m_entry = -1;
    const char* command[] = {"loadfile", m_path.c_str(), "replace", nullptr};
    mpv_node result {};
    if (mpv_command_ret(m_mpv, command, &result) < 0)
        return;
    if (result.format == MPV_FORMAT_NODE_MAP) {
        for (int i = 0; i < result.u.list->num; ++i) {
            if (std::string_view(result.u.list->keys[i]) == "playlist_entry_id")
                m_entry = result.u.list->values[i].u.int64;
        }
    }
    mpv_free_node_contents(&result);
}

void MpvEngine::stop()
{
    m_loaded = false;
    m_start = 0;
    m_entry = -1;
    if (std::exchange(m_ended, true))
        return;
    // Sin esperar, mpv podría detener la canción que se abra a continuación.
    const char* command[] = {"stop", nullptr};
    mpv_command(m_mpv, command);
}

void MpvEngine::setPaused(bool paused)
{
    if (!paused && m_ended && !m_path.empty())
        open(m_start);
    int flag = paused;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvEngine::seek(double seconds)
{
    if (m_loaded)
        seekNow(seconds);
    else
        m_start = seconds;
}

void MpvEngine::seekNow(double seconds)
{
    // Hasta que llegue, la posición de antes haría saltar la línea de tiempo.
    m_seeking = true;
    m_reported = -1;
    mpv_set_property_async(m_mpv, kSeekReply, "time-pos", MPV_FORMAT_DOUBLE, &seconds);
}

void MpvEngine::setVolume(double volume)
{
    double percent = volume * 100;
    mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &percent);
}

void MpvEngine::setEqualizer(const Equalizer& equalizer)
{
    // Se aplica en caliente a la canción actual y queda para las siguientes.
    m_equalizer = equalizer;
    applyFilters();
}

void MpvEngine::setAudioOptions(const AudioOptions& options)
{
    if (options == m_audioOptions)
        return;
    const bool gaplessChanged = options.gapless != m_audioOptions.gapless;
    m_audioOptions = options;
    if (gaplessChanged) {
        mpv_set_property_string(m_mpv, "gapless-audio", options.gapless ? "yes" : "no");
        mpv_set_property_string(m_mpv, "prefetch-playlist", options.gapless ? "yes" : "no");
    }
    mpv_set_property_string(m_mpv, "audio-channels", options.mono ? "mono" : "auto");
    applyFilters();
}

void MpvEngine::applyFilters()
{
    // El ecualizador y, si se pide, la normalización de volumen de FFmpeg.
    std::string chain = m_equalizer.filter();
    if (m_audioOptions.normalizeVolume) {
        if (!chain.empty())
            chain += ',';
        chain += "lavfi=[dynaudnorm=f=250:g=15]";
    }
    mpv_set_property_string(m_mpv, "af", chain.c_str());
}

void MpvEngine::drainEvents()
{
    m_wakeupPosted = false;
    while (true) {
        const mpv_event* event = mpv_wait_event(m_mpv, 0);
        if (event->event_id == MPV_EVENT_NONE)
            return;
        handle(*event);
    }
}

void MpvEngine::handle(const mpv_event& event)
{
    switch (event.event_id) {
    case MPV_EVENT_START_FILE:
        m_current = static_cast<const mpv_event_start_file*>(event.data)->playlist_entry_id == m_entry;
        break;
    case MPV_EVENT_FILE_LOADED:
        if (!m_current)
            break;
        m_loaded = true;
        if (m_start > 0)
            seekNow(m_start);
        m_start = 0;
        break;
    case MPV_EVENT_PLAYBACK_RESTART:
        m_seeking = false;
        break;
    case MPV_EVENT_SET_PROPERTY_REPLY:
        if (event.reply_userdata == kSeekReply && event.error < 0)
            m_seeking = false;
        break;
    case MPV_EVENT_PROPERTY_CHANGE: {
        const auto& property = *static_cast<const mpv_event_property*>(event.data);
        if (!m_loaded || property.format != MPV_FORMAT_DOUBLE)
            break;
        const double value = *static_cast<const double*>(property.data);
        if (std::string_view(property.name) == "duration") {
            onDuration(value);
        } else if (!m_seeking && std::abs(value - m_reported) >= kPositionStep) {
            m_reported = value;
            onPosition(value);
        }
        break;
    }
    case MPV_EVENT_END_FILE: {
        const auto& end = *static_cast<const mpv_event_end_file*>(event.data);
        if (end.playlist_entry_id != m_entry || m_ended)
            break;
        if (end.reason != MPV_END_FILE_REASON_EOF && end.reason != MPV_END_FILE_REASON_ERROR)
            break;
        m_ended = true;
        m_loaded = false;
        m_start = 0;
        if (end.reason == MPV_END_FILE_REASON_EOF)
            onFinished();
        else
            onFailed();
        break;
    }
    default:
        break;
    }
}

} // namespace core
