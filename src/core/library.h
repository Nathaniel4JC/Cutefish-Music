#pragma once

#include "base/signal.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace core {

using TrackId = int;
using PlaylistId = int;

struct Track
{
    TrackId id = 0;
    std::string title;
    std::string artist;
    std::string album;
    std::string genre;
    int number = 0;
    int year = 0;
    double duration = 0; // segundos
    int disc = 0;
    // El del disco, si no es el de la canción: recopilaciones, invitados.
    std::string albumArtist;
    std::string path;
    // La imagen de la carátula; vacía si no tiene.
    std::string cover;
    // El identificador en YouTube; vacío en la música del disco. En las de
    // YouTube `path` es el archivo descargado, si lo hay.
    std::string videoId;
    // El del artista principal en YouTube, si se supo en esta sesión.
    std::string artistId;
    // De dónde se baja la carátula.
    std::string coverUrl;
    // Se quiere tener descargada.
    bool offline = false;
    // Favorita (me gusta).
    bool liked = false;

    bool isOnline() const { return !videoId.empty(); }
    bool isDownloaded() const { return isOnline() && !path.empty(); }
    // En la biblioteca; las demás de YouTube solo duran esta sesión.
    bool isSaved() const { return id > 0; }
    // El artista por el que se agrupa en álbumes.
    const std::string& groupArtist() const { return albumArtist.empty() ? artist : albumArtist; }
};

struct Album
{
    std::string title;
    std::string artist;
    std::string genre;
    std::string cover;
    int year = 0;
    std::vector<TrackId> tracks;
    double duration = 0;
};

struct Playlist
{
    PlaylistId id = 0;
    std::string name;
    std::vector<TrackId> tracks;
};

// Cómo terminó de leerse la música.
struct ImportResult
{
    // La pidió el usuario; si no, es la revisión del arranque.
    bool requested = false;
    size_t added = 0;
    // Archivos de audio que no se pudieron leer.
    size_t failed = 0;
};

// De dónde salen las canciones. La interfaz solo conoce esta clase. Además de
// las de la biblioteca recuerda las de YouTube vistas en esta sesión, con
// identificadores negativos, para que la cola y las tablas las traten igual.
// Cuando una se guarda, el identificador negativo lleva a la guardada.
class Library
{
public:
    virtual ~Library() = default;

    virtual const std::vector<Track>& tracks() const = 0;
    // Nada si ya no existe.
    const Track* track(TrackId id) const;
    // La misma canción recibe siempre el mismo identificador.
    TrackId addOnline(Track track);
    // La carátula de `url` ya está en el archivo `path`.
    void setCover(const std::string& url, const std::string& path);
    // Marca o desmarca una canción como favorita. Las de YouTube sin guardar
    // solo lo recuerdan durante esta sesión.
    void setLiked(TrackId id, bool liked);

    // Guarda las de YouTube que aún no lo estén; se escuchan con internet.
    virtual void saveOnline(const std::vector<TrackId>& tracks) = 0;
    // Pide tener descargadas las de YouTube, guardándolas si hace falta, o
    // borra sus descargas. De bajarlas se ocupa Downloads.
    virtual void setOffline(const std::vector<TrackId>& tracks, bool offline) = 0;
    virtual void setDownloaded(TrackId id, const std::string& path) = 0;
    virtual const std::vector<Playlist>& playlists() const = 0;
    virtual std::vector<TrackId> recentlyAdded() const = 0;

    // Las listas propias. Una canción está una sola vez en cada lista. Las de
    // YouTube se guardan al añadirlas.
    virtual PlaylistId createPlaylist(const std::string& name, const std::vector<TrackId>& tracks) = 0;
    virtual void renamePlaylist(PlaylistId id, const std::string& name) = 0;
    virtual void removePlaylist(PlaylistId id) = 0;
    // Cuántas se añadieron: las que ya estaban no cuentan.
    virtual size_t addToPlaylist(PlaylistId id, const std::vector<TrackId>& tracks) = 0;
    virtual void removeFromPlaylist(PlaylistId id, const std::vector<TrackId>& tracks) = 0;

    // Añade carpetas, que se vuelven a revisar en cada arranque, y archivos
    // sueltos. Vuelve enseguida: lo leído llega con `changed`.
    virtual void import(const std::vector<std::string>& paths) = 0;
    // Busca lo que cambió en las carpetas.
    virtual void rescan(bool requested) = 0;
    virtual bool isImporting() const = 0;
    virtual const std::vector<std::string>& folders() const = 0;
    virtual void removeFolder(const std::string& path) = 0;
    // Las quita de la biblioteca. Los archivos del usuario no se tocan; las
    // descargas de YouTube se borran.
    virtual void removeTracks(const std::vector<TrackId>& tracks) = 0;

    std::vector<TrackId> allTracks() const;
    // Nada si ya no existe.
    const Playlist* playlist(PlaylistId id) const;

    // Cambiaron las canciones o las listas.
    cutefish::base::Signal<> changed;
    cutefish::base::Signal<ImportResult> importFinished;
    // Llegó la carátula de esta dirección.
    cutefish::base::Signal<std::string> coverChanged;
    // Cambió el «me gusta» de esta canción.
    cutefish::base::Signal<TrackId> likedChanged;

protected:
    virtual const Track* ownTrack(TrackId id) const = 0;
    // La guardada con este identificador de YouTube, o nada.
    virtual const Track* savedTrack(const std::string& videoId) const = 0;
    virtual void storeCover(const std::string& url, const std::string& path) = 0;
    virtual void storeLiked(TrackId id, bool liked) = 0;

private:
    std::unordered_map<TrackId, Track> m_online;
    std::unordered_map<std::string, TrackId> m_onlineIds;
};

// Las canciones de `ids` que contienen cada palabra de `query` en el título,
// el artista, el álbum o el género. No distingue mayúsculas ni acentos.
std::vector<TrackId> filterTracks(const Library& library, const std::vector<TrackId>& ids, const std::string& query);

// Las canciones agrupadas por álbum y artista del disco, por título de álbum.
std::vector<Album> groupAlbums(const Library& library, const std::vector<TrackId>& ids);

// Minúsculas sin acentos, para buscar y ordenar.
std::string foldText(const std::string& text);

// "3:07", "1:02:45".
std::string formatTime(double seconds);
// "12 canciones, 48 minutos".
std::string formatSummary(const Library& library, const std::vector<TrackId>& ids);

} // namespace core
