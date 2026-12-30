#include "core/library.h"

#include "i18n.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <sstream>
#include <utility>

namespace core {

const Track* Library::track(TrackId id) const
{
    if (id >= 0)
        return ownTrack(id);
    const auto found = m_online.find(id);
    if (found == m_online.end())
        return nullptr;
    const Track* saved = savedTrack(found->second.videoId);
    return saved ? saved : &found->second;
}

TrackId Library::addOnline(Track track)
{
    const auto [place, isNew] = m_onlineIds.try_emplace(track.videoId, -TrackId(m_onlineIds.size()) - 1);
    track.id = place->second;
    if (const auto found = m_online.find(track.id); found != m_online.end()) {
        const Track& before = found->second;
        if (track.cover.empty() && before.coverUrl == track.coverUrl)
            track.cover = before.cover;
        // Algunas páginas de YouTube no traen todos los datos.
        if (track.duration <= 0)
            track.duration = before.duration;
        if (track.album.empty())
            track.album = before.album;
        if (track.artistId.empty())
            track.artistId = before.artistId;
        if (before.liked)
            track.liked = true;
    }
    m_online.insert_or_assign(track.id, std::move(track));
    return place->second;
}

void Library::setLiked(TrackId id, bool liked)
{
    const Track* current = track(id);
    if (!current || current->liked == liked)
        return;
    if (current->isSaved()) {
        storeLiked(current->id, liked);
        likedChanged.emit(current->id);
        return;
    }
    if (auto found = m_online.find(id); found != m_online.end()) {
        found->second.liked = liked;
        likedChanged.emit(id);
    }
}

void Library::setCover(const std::string& url, const std::string& path)
{
    for (auto& [id, track] : m_online) {
        if (track.coverUrl == url)
            track.cover = path;
    }
    storeCover(url, path);
    coverChanged.emit(url);
}

std::vector<TrackId> Library::allTracks() const
{
    std::vector<TrackId> ids;
    ids.reserve(tracks().size());
    for (const Track& track : tracks())
        ids.push_back(track.id);
    return ids;
}

const Playlist* Library::playlist(PlaylistId id) const
{
    const auto found = std::ranges::find(playlists(), id, &Playlist::id);
    return found == playlists().end() ? nullptr : &*found;
}

std::string foldText(const std::string& text)
{
    std::string folded;
    folded.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) {
            folded += c >= 'A' && c <= 'Z' ? char(c + 32) : char(c);
            continue;
        }
        // U+00C0 a U+00FF: las letras acentuadas del español y vecinos.
        if (c == 0xC3 && i + 1 < text.size()) {
            static constexpr char kBase[] = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
            const auto next = static_cast<unsigned char>(text[i + 1]);
            if (next >= 0x80 && next <= 0xBF) {
                folded += kBase[next - 0x80];
                ++i;
                continue;
            }
        }
        folded += char(c);
    }
    return folded;
}

std::vector<TrackId> filterTracks(const Library& library, const std::vector<TrackId>& ids, const std::string& query)
{
    std::vector<std::string> words;
    std::istringstream stream(foldText(query));
    for (std::string word; stream >> word;)
        words.push_back(word);
    if (words.empty())
        return ids;

    std::vector<TrackId> found;
    for (TrackId id : ids) {
        const Track* track = library.track(id);
        if (!track)
            continue;
        const std::string text = foldText(track->title + '\n' + track->artist + '\n' + track->album + '\n' + track->albumArtist + '\n'
                                          + track->genre);
        if (std::ranges::all_of(words, [&](const std::string& word) { return text.find(word) != std::string::npos; }))
            found.push_back(id);
    }
    return found;
}

std::vector<Album> groupAlbums(const Library& library, const std::vector<TrackId>& ids)
{
    std::map<std::pair<std::string, std::string>, Album> groups;
    for (TrackId id : ids) {
        const Track* track = library.track(id);
        if (!track)
            continue;
        Album& album = groups[{foldText(track->album), foldText(track->groupArtist())}];
        if (album.tracks.empty()) {
            album.title = track->album;
            album.artist = track->groupArtist();
            album.genre = track->genre;
            album.year = track->year;
        }
        if (album.cover.empty())
            album.cover = track->cover;
        album.tracks.push_back(id);
        album.duration += track->duration;
    }
    std::vector<Album> albums;
    albums.reserve(groups.size());
    for (auto& [key, album] : groups) {
        std::ranges::stable_sort(album.tracks, {}, [&](TrackId id) {
            const Track* track = library.track(id);
            return std::pair(track->disc, track->number);
        });
        albums.push_back(std::move(album));
    }
    return albums;
}

std::string formatTime(double seconds)
{
    const long total = std::lround(std::floor(std::max(0.0, seconds)));
    char text[32];
    if (total >= 3600)
        std::snprintf(text, sizeof(text), "%ld:%02ld:%02ld", total / 3600, total / 60 % 60, total % 60);
    else
        std::snprintf(text, sizeof(text), "%ld:%02ld", total / 60, total % 60);
    return text;
}

std::string formatSummary(const Library& library, const std::vector<TrackId>& ids)
{
    double duration = 0;
    for (TrackId id : ids) {
        if (const Track* track = library.track(id))
            duration += track->duration;
    }
    std::string text = std::to_string(ids.size()) + (ids.size() == 1 ? i18n::tr(" canción") : i18n::tr(" canciones"));
    const long minutes = std::lround(duration / 60);
    if (minutes >= 60)
        text += ", " + std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min";
    else if (!ids.empty())
        text += ", " + std::to_string(minutes) + " min";
    return text;
}

} // namespace core
