#include "samplelibrary.h"

#include <algorithm>

namespace core {

SampleLibrary::SampleLibrary(bool filled)
{
    if (!filled)
        return;
    struct Sample
    {
        const char* album;
        const char* artist;
        const char* genre;
        int year;
        std::vector<const char*> titles;
    };
    const std::vector<Sample> samples {
        {"Mareas", "Costa Lenta", "Indie", 2021,
         {"Orilla", "Sal en la piel", "Faro norte", "Bajamar", "Cartas de arena", "Viento a favor", "Última ola"}},
        {"Ciudad de noche", "Neón Sur", "Electrónica", 2019,
         {"Avenida 9", "Semáforo", "Luces frías", "Metro vacío", "Azotea", "Ámbar", "Amanece en el centro", "Eco"}},
        {"Raíz", "Los del Monte", "Folclore", 2008,
         {"Camino viejo", "La cosecha", "Tierra colorada", "Zamba del río", "Abuela", "Leña y humo"}},
        {"Cuarto creciente", "Alma Rivas", "Pop", 2023,
         {"Luna de papel", "Dime que sí", "Tres minutos", "Sin equipaje", "Bailar descalza", "Otra vez tú",
          "Lo que queda del verano en esta casa", "Buenas noches"}},
        {"Hierro", "Máquina Roja", "Rock", 1998,
         {"Fragua", "Motor", "Óxido", "Turno de noche", "Chispas", "Acero blando", "La huelga"}},
        {"Blue Corner Sessions", "Trío Valdés", "Jazz", 1974,
         {"Corner Blues", "Seis por ocho", "Humo", "Vals para Inés", "Walking Home", "Medianoche"}},
        {"Interiores", "Alma Rivas", "Pop", 2020,
         {"Ventana", "Té frío", "Plantas", "Domingo", "Mudanza", "Espejo"}},
        {"Órbita", "Neón Sur", "Electrónica", 2022,
         {"Despegue", "Gravedad cero", "Satélite", "Perigeo", "Silencio de radio", "Reentrada"}},
        {"Estaciones", "Cuarteto Austral", "Clásica", 2011,
         {"Otoño: Andante", "Invierno: Largo", "Primavera: Allegro", "Verano: Presto"}},
        {"En vivo en el Teatro Sur", "Máquina Roja", "Rock", 2003,
         {"Intro", "Motor (en vivo)", "Óxido (en vivo)", "Solo de batería", "Fragua (en vivo)"}},
    };

    TrackId id = 1;
    for (const Sample& sample : samples) {
        int number = 1;
        for (const char* title : sample.titles) {
            // Duraciones variadas y siempre iguales, de 2:10 a 5:59.
            const double duration = 130 + (id * 83 + number * 47) % 230;
            m_tracks.push_back({id, title, sample.artist, sample.album, sample.genre, number, sample.year, duration, 0, {}, {}, {}});
            ++id;
            ++number;
        }
    }

    m_playlists = {
        {1, "Para trabajar", {8, 9, 11, 49, 50, 51, 37, 39, 40}},
        {2, "Viaje en coche", {30, 31, 33, 1, 3, 22, 23, 26, 59}},
        {3, "Domingo tranquilo", {46, 43, 38, 5, 20, 55, 57}},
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
