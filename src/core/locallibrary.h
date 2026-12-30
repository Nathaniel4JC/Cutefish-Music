#pragma once

#include "core/library.h"

#include <atomic>
#include <map>
#include <memory>
#include <thread>
#include <unordered_map>

struct sqlite3;

namespace core {

// La música del disco. Las canciones y las listas se guardan en SQLite; un
// hilo aparte lee las carpetas y solo mira los archivos que cambiaron.
class LocalLibrary : public Library
{
public:
    // Lanza std::runtime_error si no se puede abrir la base de datos.
    LocalLibrary(const std::string& database, std::string coverDirectory);
    ~LocalLibrary() override;

    const std::vector<Track>& tracks() const override { return m_tracks; }
    const std::vector<Playlist>& playlists() const override { return m_playlists; }
    std::vector<TrackId> recentlyAdded() const override { return m_recent; }

    void saveOnline(const std::vector<TrackId>& tracks) override;
    void setOffline(const std::vector<TrackId>& tracks, bool offline) override;
    void setDownloaded(TrackId id, const std::string& path) override;

    PlaylistId createPlaylist(const std::string& name, const std::vector<TrackId>& tracks) override;
    void renamePlaylist(PlaylistId id, const std::string& name) override;
    void removePlaylist(PlaylistId id) override;
    size_t addToPlaylist(PlaylistId id, const std::vector<TrackId>& tracks) override;
    void removeFromPlaylist(PlaylistId id, const std::vector<TrackId>& tracks) override;

    void import(const std::vector<std::string>& paths) override;
    void rescan(bool requested) override;
    bool isImporting() const override { return m_importing; }
    const std::vector<std::string>& folders() const override { return m_folders; }
    void removeFolder(const std::string& path) override;
    void removeTracks(const std::vector<TrackId>& tracks) override;

protected:
    const Track* ownTrack(TrackId id) const override;
    const Track* savedTrack(const std::string& videoId) const override;
    void storeCover(const std::string& url, const std::string& path) override;
    void storeLiked(TrackId id, bool liked) override;

private:
    struct Stamp
    {
        int64_t modified = 0;
        int64_t size = 0;

        bool operator==(const Stamp&) const = default;
    };
    struct ReadTrack
    {
        Track track;
        Stamp stamp;
    };
    struct Job
    {
        std::vector<std::string> paths;
        bool requested = false;
        // Lo pedido expresamente vuelve aunque se hubiera quitado antes.
        bool restores = false;
    };
    struct Batch
    {
        std::vector<ReadTrack> tracks;
        // Sin cambios, y que ya no están.
        std::vector<std::string> unchanged;
        std::vector<std::string> missing;
        size_t failed = 0;
        bool last = false;
    };
    class Statement;
    class Transaction;

    void execute(const char* sql);
    // Las bases de datos de versiones anteriores.
    void upgrade();
    // Vuelve a pedir las descargas cuyo archivo ya no está.
    void checkDownloads();
    // Las canciones y listas otra vez desde la base de datos.
    void reload();
    void loadFolders();
    void startNextJob();
    // En el hilo que lee.
    void scan(const Job& job, const std::map<std::string, Stamp>& known,
              const std::function<void(Batch)>& deliver) const;
    void apply(Batch batch);
    // Dentro de una transacción. El identificador guardado, o 0.
    TrackId insertOnline(TrackId id);
    size_t insertInto(PlaylistId id, const std::vector<TrackId>& tracks);

    sqlite3* m_database = nullptr;
    std::string m_coverDirectory;
    std::vector<Track> m_tracks;
    std::unordered_map<TrackId, size_t> m_rows;
    // Las de YouTube, por su identificador allí.
    std::unordered_map<std::string, TrackId> m_saved;
    std::vector<Playlist> m_playlists;
    std::vector<TrackId> m_recent;
    std::vector<std::string> m_folders;

    std::vector<Job> m_jobs;
    Job m_job;
    bool m_importing = false;
    size_t m_tracksBefore = 0;
    size_t m_failed = 0;
    std::atomic<bool> m_cancelled = false;
    std::thread m_thread;
    // Lo que el hilo dejó en la cola cuando ya no hay biblioteca se descarta.
    std::shared_ptr<char> m_alive = std::make_shared<char>();
};

} // namespace core
