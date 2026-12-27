#include "core/downloads.h"

#include "core/backend.h"
#include "core/tagreader.h"

#include <algorithm>
#include <filesystem>
#include <utility>

using cutefish::base::json::Value;

namespace core {

static bool isWaiting(const Track& track)
{
    return track.isOnline() && track.offline && !track.isDownloaded();
}

Downloads::Downloads(Library& library, Backend& backend, std::string directory)
    : m_library(library)
    , m_backend(backend)
    , m_directory(std::move(directory))
{
}

void Downloads::start()
{
    m_libraryChanged = m_library.changed.connect([this] { next(); });
    next();
}

void Downloads::next()
{
    if (m_active || m_halted)
        return;
    const auto track = std::ranges::find_if(m_library.tracks(), isWaiting);
    if (track == m_library.tracks().end()) {
        const Result result = std::exchange(m_result, {});
        if (result.downloaded + result.failed > 0)
            finished.emit(result);
        return;
    }
    m_active = true;
    const std::string path = m_directory + "/" + track->videoId + ".m4a";
    Value params = streamParams(*track);
    params.insert("path", path);
    m_backend.call("download", std::move(params),
                   [this, id = track->id, path, alive = std::weak_ptr(m_alive)](const Value&, const std::string& error) {
                       if (!alive.expired())
                           complete(id, path, error);
                   });
}

void Downloads::complete(TrackId id, const std::string& path, const std::string& error)
{
    // Sigue activa hasta el final: la biblioteca avisa de cada cambio.
    const Track* track = m_library.track(id);
    if (!track || !track->offline) {
        // Se quitó mientras se bajaba.
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    } else if (error.empty()) {
        writeTags(*track, path);
        ++m_result.downloaded;
        m_library.setDownloaded(id, path);
    } else {
        ++m_result.failed;
        m_result.error = error;
        m_library.setOffline({id}, false);
    }
    track = m_library.track(id);
    m_halted = track && isWaiting(*track);
    m_active = false;
    next();
}

} // namespace core
