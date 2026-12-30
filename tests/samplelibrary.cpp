#include "samplelibrary.h"

#include <algorithm>
#include <map>
#include <string>

namespace core {

SampleLibrary::SampleLibrary(bool filled)
{
    if (!filled)
        return;
    struct Sample
    {
        const char* title;
        const char* artist;
        const char* album;
        const char* genre;
        double duration; // segundos
    };
    // Las canciones y datos de la biblioteca de ejemplo (en el orden de la lista).
    const std::vector<Sample> samples {
        {"ALELUYA", "BOUÉ, Agustín Micheloud \"Bassloud\"", "ALELUYA", "Christ House", 176},
        {"Turn To Light", "Chris Howland", "Turn To Light", "Christ House", 123},
        {"Everlasting God", "Chris Tomlin", "See The Morning", "Worship", 262},
        {"Devil Is a Liar", "Colton Dixon", "Devil Is a Liar", "Contemporary Christian Music", 165},
        {"Brand New Life", "Colton Dixon", "Identity", "Music", 220},
        {"Miracles", "Colton Dixon", "Miracles", "Contemporary Christian Music", 174},
        {"Build a Boat", "Colton Dixon", "Unknown Album", "Contemporary Christian Music", 169},
        {"Up + Up", "Colton Dixon", "Up + Up", "Contemporary Christian Music", 163},
        {"Hope in Front of Me", "Danny Gokey", "Hope in Front of Me", "Contemporary Christian Music", 217},
        {"You Call Me", "Elijah Thomas, SOFYKA", "You Call Me", "House", 180},
        {"joy. (R3HAB Remix)", "for KING & COUNTRY, R3HAB", "joy. (R3HAB Remix)", "Unknown Genre", 171},
        {"ALWAYS", "Forrest Frank", "CHILD OF GOD", "Music", 158},
        {"LIKE WATER", "Forrest Frank, Limoblaze", "CHILD OF GOD II", "Music", 165},
        {"SELAH", "Forrest Frank", "CHILD OF GOD II", "Music", 202},
        {"NO L's", "Forrest Frank", "CHILD OF GOD II", "Music", 147},
        {"THE ROCK", "Forrest Frank, Crowder", "CHILD OF GOD II", "Music", 168},
        {"Catch Me - Neon Feather Remix", "FRM!, Xander Sallows, Neon Feather", "Restored", "Deep House", 164},
        {"Safe in Your Arms (feat. Dörk) (Sam Bowman Remix)", "FRM!, Stefan Gloeckner, NMI, Dörk, Sam Bowman",
         "Restored", "Christ House", 238},
        {"Captured", "Galactus Jack, Lucy Speakman", "Universal", "Deep House", 223},
        {"Hillsong Worship - Oceans (The Uprising Remix)", "God's Nation", "Unknown Album", "Christ House", 209},
        {"Zyrius - Dancing Feet", "God's Nation", "Unknown Album", "Music", 203},
        {"Right Hopes", "God's Warrior", "KYRASONIUS GOLD", "Deep House", 165},
        {"Redeemed", "Gothnek, Jimmy Levy, Jimmy Levy", "Redeemed", "Christ House", 258},
        {"Walk", "Gothnek, Jimmy Levy, Jimmy Levy", "Walk", "Christ House", 247},
        {"Ooh Ahh (My Life Be Like) (feat. Tobymac)", "Grits, TobyMac, Unknown", "The Art of Translation",
         "Christian hip hop", 233},
        {"Northern Lights", "Gui Brazil, Galactus Jack, Lz7", "Northern Lights", "Christ House", 172},
        {"Turn This Ship Around - Gregatron Remix", "Hannah Schaefer", "Crown (Deluxe)", "Christian Pop", 197},
        {"Psalm 11 (Deep House)", "He lives Deep", "Christian Deep House Psalm Mix#2", "Deep House", 365},
        {"Psalm 12 (Deep House)", "He lives Deep", "Christian Deep House Psalm Mix#2", "Deep House", 121},
        {"Psalm 13 (Deep House)", "He lives Deep", "Christian Deep House Psalm Mix#2", "Deep House", 253},
    };

    std::map<std::string, int> numbers;
    TrackId id = 1;
    for (const Sample& sample : samples) {
        Track track;
        track.id = id;
        track.title = sample.title;
        track.artist = sample.artist;
        track.album = sample.album;
        track.genre = sample.genre;
        track.year = 2024;
        track.duration = sample.duration;
        // La pista dentro de su álbum, por artista.
        const std::string key = std::string(sample.album) + '\n' + sample.artist;
        track.number = ++numbers[key];
        m_tracks.push_back(std::move(track));
        ++id;
    }

    m_playlists = {
        {1, "Sunday Worship", {3, 4, 5, 6, 7, 8, 9, 10, 12}},
        {2, "Deep Focus", {12, 13, 14, 15, 16, 22, 23, 28}},
        {3, "Late Night", {10, 13, 17, 19, 26, 27}},
    };
}

const Track* SampleLibrary::ownTrack(TrackId id) const
{
    return id >= 1 && size_t(id) <= m_tracks.size() ? &m_tracks[size_t(id) - 1] : nullptr;
}

void SampleLibrary::storeLiked(TrackId id, bool liked)
{
    if (id >= 1 && size_t(id) <= m_tracks.size())
        m_tracks[size_t(id) - 1].liked = liked;
}

std::vector<TrackId> SampleLibrary::recentlyAdded() const
{
    std::vector<TrackId> ids = allTracks();
    std::ranges::reverse(ids);
    ids.resize(std::min<size_t>(ids.size(), 15));
    return ids;
}

PlaylistId SampleLibrary::createPlaylist(const std::string& name, const std::vector<TrackId>& tracks)
{
    const PlaylistId id = m_playlists.empty() ? 1 : m_playlists.back().id + 1;
    m_playlists.push_back({id, name, tracks});
    changed.emit();
    return id;
}

void SampleLibrary::renamePlaylist(PlaylistId id, const std::string& name)
{
    std::ranges::find(m_playlists, id, &Playlist::id)->name = name;
    changed.emit();
}

void SampleLibrary::removePlaylist(PlaylistId id)
{
    std::erase_if(m_playlists, [id](const Playlist& playlist) { return playlist.id == id; });
    changed.emit();
}

size_t SampleLibrary::addToPlaylist(PlaylistId id, const std::vector<TrackId>& tracks)
{
    std::vector<TrackId>& own = std::ranges::find(m_playlists, id, &Playlist::id)->tracks;
    size_t added = 0;
    for (TrackId track : tracks) {
        if (std::ranges::find(own, track) == own.end()) {
            own.push_back(track);
            ++added;
        }
    }
    changed.emit();
    return added;
}

void SampleLibrary::removeFromPlaylist(PlaylistId id, const std::vector<TrackId>& tracks)
{
    std::erase_if(std::ranges::find(m_playlists, id, &Playlist::id)->tracks,
                  [&](TrackId track) { return std::ranges::find(tracks, track) != tracks.end(); });
    changed.emit();
}

} // namespace core
