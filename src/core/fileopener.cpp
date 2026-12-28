#include "core/fileopener.h"

#include "core/player.h"

#include "base/event_loop.h"

#include <unordered_map>

namespace core {

FileOpener::FileOpener(Library& library, Player& player)
    : m_library(library)
    , m_player(player)
{
    m_importFinished = library.importFinished.connect([this](const ImportResult&) {
        // Después de que la biblioteca empiece lo siguiente que tenga en cola.
        if (!m_pending.empty()) {
            cutefish::base::EventLoop::current()->post([this, alive = std::weak_ptr(m_alive)] {
                if (!alive.expired())
                    imported();
            });
        }
    });
}

void FileOpener::open(const std::vector<std::string>& paths)
{
    if (paths.empty())
        return;
    m_pending = paths;
    if (std::vector<TrackId> tracks = found(); tracks.size() == paths.size())
        play(std::move(tracks));
    else
        m_library.import(paths);
}

std::vector<TrackId> FileOpener::found() const
{
    std::unordered_map<std::string, TrackId> ids;
    for (const Track& track : m_library.tracks()) {
        if (!track.path.empty())
            ids[track.path] = track.id;
    }
    std::vector<TrackId> tracks;
    for (const std::string& path : m_pending) {
        if (const auto id = ids.find(path); id != ids.end())
            tracks.push_back(id->second);
    }
    return tracks;
}

void FileOpener::imported()
{
    std::vector<TrackId> tracks = found();
    // Pudo terminar otra lectura, y la de estos sigue en cola.
    if (tracks.size() < m_pending.size() && m_library.isImporting())
        return;
    play(std::move(tracks));
}

void FileOpener::play(std::vector<TrackId> tracks)
{
    m_pending.clear();
    if (!tracks.empty())
        m_player.play(std::move(tracks), 0);
}

} // namespace core
