#include "core/locallibrary.h"

#include "i18n.h"

#include "core/tagreader.h"

#include "base/event_loop.h"

#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <set>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace core {

static constexpr size_t kRecentCount = 100;

static constexpr const char* kSchema = R"(
CREATE TABLE IF NOT EXISTS folders (path TEXT PRIMARY KEY);
CREATE TABLE IF NOT EXISTS tracks (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    path TEXT NOT NULL UNIQUE,
    modified INTEGER NOT NULL,
    size INTEGER NOT NULL,
    title TEXT NOT NULL,
    artist TEXT NOT NULL,
    album TEXT NOT NULL,
    album_artist TEXT NOT NULL,
    genre TEXT NOT NULL,
    number INTEGER NOT NULL,
    disc INTEGER NOT NULL,
    year INTEGER NOT NULL,
    duration REAL NOT NULL,
    cover TEXT NOT NULL,
    added INTEGER NOT NULL,
    hidden INTEGER NOT NULL DEFAULT 0
);
CREATE TABLE IF NOT EXISTS playlists (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS playlist_tracks (
    position INTEGER PRIMARY KEY AUTOINCREMENT,
    playlist INTEGER NOT NULL REFERENCES playlists(id) ON DELETE CASCADE,
    track INTEGER NOT NULL REFERENCES tracks(id) ON DELETE CASCADE,
    UNIQUE (playlist, track)
);
CREATE INDEX IF NOT EXISTS playlist_tracks_track ON playlist_tracks(track);
CREATE TABLE IF NOT EXISTS likes (
    track INTEGER PRIMARY KEY REFERENCES tracks(id) ON DELETE CASCADE
);
)";

// Las canciones de YouTube, cuya ruta en la tabla es "youtube:" y su
// identificador; el archivo descargado va aparte.
static constexpr const char* kOnlineColumns = R"(
BEGIN IMMEDIATE;
ALTER TABLE tracks ADD COLUMN video TEXT NOT NULL DEFAULT '';
ALTER TABLE tracks ADD COLUMN cover_url TEXT NOT NULL DEFAULT '';
ALTER TABLE tracks ADD COLUMN offline INTEGER NOT NULL DEFAULT 0;
ALTER TABLE tracks ADD COLUMN file TEXT NOT NULL DEFAULT '';
PRAGMA user_version = 2;
COMMIT;
)";

// Una consulta preparada; los errores se anotan y la consulta no da filas.
class LocalLibrary::Statement
{
public:
    Statement(sqlite3* database, const char* sql)
        : m_database(database)
    {
        if (sqlite3_prepare_v2(database, sql, -1, &m_statement, nullptr) != SQLITE_OK)
            report();
    }
    ~Statement() { sqlite3_finalize(m_statement); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    template<typename... Args>
    Statement& bind(const Args&... args)
    {
        sqlite3_reset(m_statement);
        int index = 0;
        (bindOne(++index, args), ...);
        return *this;
    }

    // Si hay otra fila.
    bool next()
    {
        const int result = sqlite3_step(m_statement);
        if (result != SQLITE_ROW && result != SQLITE_DONE)
            report();
        return result == SQLITE_ROW;
    }

    int64_t integer(int column) const { return sqlite3_column_int64(m_statement, column); }
    double real(int column) const { return sqlite3_column_double(m_statement, column); }
    std::string text(int column) const
    {
        const auto* data = reinterpret_cast<const char*>(sqlite3_column_text(m_statement, column));
        return data ? std::string(data, size_t(sqlite3_column_bytes(m_statement, column))) : std::string();
    }

private:
    void bindOne(int index, const std::string& value)
    {
        sqlite3_bind_text(m_statement, index, value.data(), int(value.size()), SQLITE_TRANSIENT);
    }
    void bindOne(int index, double value) { sqlite3_bind_double(m_statement, index, value); }
    void bindOne(int index, int value) { sqlite3_bind_int(m_statement, index, value); }
    void bindOne(int index, int64_t value) { sqlite3_bind_int64(m_statement, index, value); }

    void report() const { std::fprintf(stderr, "cutefish-music: biblioteca: %s\n", sqlite3_errmsg(m_database)); }

    sqlite3* m_database;
    sqlite3_stmt* m_statement = nullptr;
};

class LocalLibrary::Transaction
{
public:
    explicit Transaction(LocalLibrary* owner)
        : m_owner(owner)
    {
        owner->execute("BEGIN IMMEDIATE");
    }
    ~Transaction() { m_owner->execute("COMMIT"); }
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

private:
    LocalLibrary* m_owner;
};

// Si `path` es `folder` o está dentro.
static bool isInside(const std::string& path, const std::string& folder)
{
    if (!path.starts_with(folder))
        return false;
    return path.size() == folder.size() || folder.ends_with('/') || path[folder.size()] == '/';
}

// Absoluta, sin enlaces ni barra final.
static std::string cleanPath(const std::string& path)
{
    std::error_code error;
    const fs::path canonical = fs::canonical(path, error);
    return error ? std::string() : canonical.string();
}

LocalLibrary::LocalLibrary(const std::string& database, std::string coverDirectory)
    : m_coverDirectory(std::move(coverDirectory))
{
    std::error_code error;
    if (fs::path(database).has_parent_path())
        fs::create_directories(fs::path(database).parent_path(), error);
    fs::create_directories(m_coverDirectory, error);

    char* message = nullptr;
    if (sqlite3_open(database.c_str(), &m_database) != SQLITE_OK
        || sqlite3_exec(m_database, kSchema, nullptr, nullptr, &message) != SQLITE_OK) {
        const std::string reason = message ? message : sqlite3_errmsg(m_database);
        sqlite3_free(message);
        sqlite3_close(m_database);
        throw std::runtime_error(i18n::tr("No se puede abrir la biblioteca ") + database + ": " + reason);
    }
    sqlite3_busy_timeout(m_database, 3000);
    execute("PRAGMA journal_mode = WAL");
    execute("PRAGMA synchronous = NORMAL");
    execute("PRAGMA foreign_keys = ON");
    upgrade();
    checkDownloads();
    loadFolders();
    reload();
}

LocalLibrary::~LocalLibrary()
{
    m_cancelled = true;
    if (m_thread.joinable())
        m_thread.join();
    sqlite3_close(m_database);
}

void LocalLibrary::execute(const char* sql)
{
    char* message = nullptr;
    if (sqlite3_exec(m_database, sql, nullptr, nullptr, &message) != SQLITE_OK)
        std::fprintf(stderr, "cutefish-music: biblioteca: %s\n", message ? message : i18n::tr("error desconocido"));
    sqlite3_free(message);
}

void LocalLibrary::upgrade()
{
    int64_t version = 0;
    {
        Statement select(m_database, "PRAGMA user_version");
        if (select.next())
            version = select.integer(0);
    }
    if (version < 2)
        execute(kOnlineColumns);
}

void LocalLibrary::checkDownloads()
{
    std::vector<int64_t> lost;
    Statement select(m_database, "SELECT id, file FROM tracks WHERE file <> ''");
    while (select.next()) {
        std::error_code error;
        if (!fs::exists(select.text(1), error))
            lost.push_back(select.integer(0));
    }
    Statement forget(m_database, "UPDATE tracks SET file = '' WHERE id = ?");
    for (const int64_t id : lost)
        forget.bind(id).next();
}

const Track* LocalLibrary::savedTrack(const std::string& videoId) const
{
    const auto found = m_saved.find(videoId);
    return found == m_saved.end() ? nullptr : ownTrack(found->second);
}

void LocalLibrary::storeCover(const std::string& url, const std::string& path)
{
    bool used = false;
    for (Track& track : m_tracks) {
        if (track.coverUrl != url)
            continue;
        track.cover = path;
        used = true;
    }
    if (used)
        Statement(m_database, "UPDATE tracks SET cover = ? WHERE cover_url = ?").bind(path, url).next();
}

void LocalLibrary::storeLiked(TrackId id, bool liked)
{
    const auto found = m_rows.find(id);
    if (found == m_rows.end() || m_tracks[found->second].liked == liked)
        return;
    {
        Transaction transaction(this);
        if (liked)
            Statement(m_database, "INSERT OR REPLACE INTO likes (track) VALUES (?)").bind(id).next();
        else
            Statement(m_database, "DELETE FROM likes WHERE track = ?").bind(id).next();
    }
    m_tracks[found->second].liked = liked;
}

TrackId LocalLibrary::insertOnline(TrackId id)
{
    const Track* found = track(id);
    if (!found || found->isSaved())
        return found ? found->id : 0;
    // Guardada en este mismo pedido, que aún no se volvió a leer.
    if (const auto saved = m_saved.find(found->videoId); saved != m_saved.end())
        return saved->second;
    const std::string path = "youtube:" + found->videoId;
    Statement(m_database, "INSERT INTO tracks (path, modified, size, title, artist, album, album_artist, genre, number, disc,"
                          " year, duration, cover, added, video, cover_url)"
                          " VALUES (?, 0, 0, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)")
            .bind(path, found->title, found->artist, found->album, found->albumArtist, found->genre, found->number,
                  found->disc, found->year, found->duration, found->cover, int64_t(std::time(nullptr)), found->videoId,
                  found->coverUrl)
            .next();
    const TrackId saved = int(sqlite3_last_insert_rowid(m_database));
    m_saved[found->videoId] = saved;
    if (found->liked)
        Statement(m_database, "INSERT OR REPLACE INTO likes (track) VALUES (?)").bind(saved).next();
    return saved;
}

void LocalLibrary::saveOnline(const std::vector<TrackId>& tracks)
{
    {
        Transaction transaction(this);
        for (TrackId id : tracks)
            insertOnline(id);
    }
    reload();
    changed.emit();
}

void LocalLibrary::setOffline(const std::vector<TrackId>& tracks, bool offline)
{
    {
        Transaction transaction(this);
        Statement want(m_database, "UPDATE tracks SET offline = 1 WHERE id = ? AND video <> ''");
        Statement forget(m_database, "UPDATE tracks SET offline = 0, file = '' WHERE id = ? AND video <> ''");
        for (TrackId id : tracks) {
            const Track* found = track(id);
            if (!found || !found->isOnline() || (!offline && !found->isSaved()))
                continue;
            if (offline) {
                want.bind(insertOnline(id)).next();
                continue;
            }
            std::error_code error;
            if (found->isDownloaded())
                fs::remove(found->path, error);
            forget.bind(found->id).next();
        }
    }
    reload();
    changed.emit();
}

void LocalLibrary::setDownloaded(TrackId id, const std::string& path)
{
    Statement(m_database, "UPDATE tracks SET file = ? WHERE id = ? AND video <> ''").bind(path, id).next();
    reload();
    changed.emit();
}

const Track* LocalLibrary::ownTrack(TrackId id) const
{
    const auto found = m_rows.find(id);
    return found == m_rows.end() ? nullptr : &m_tracks[found->second];
}

// Un disco sin artista propio y con varios intérpretes es una recopilación,
// o el disco de uno con invitados ("Ana", "Ana feat. Luis").
static void detectAlbumArtists(std::vector<Track>& tracks)
{
    std::map<std::pair<std::string, std::string>, std::vector<Track*>> discs;
    for (Track& track : tracks) {
        if (track.albumArtist.empty() && !track.album.empty() && !track.isOnline())
            discs[{fs::path(track.path).parent_path().string(), foldText(track.album)}].push_back(&track);
    }
    for (const auto& [key, disc] : discs) {
        const Track* shortest = *std::ranges::min_element(disc, {}, [](const Track* t) { return t->artist.size(); });
        const std::string lead = foldText(shortest->artist);
        const bool same = std::ranges::all_of(disc, [&](const Track* t) { return foldText(t->artist) == lead; });
        if (same)
            continue;
        const bool guests = !lead.empty() && std::ranges::all_of(disc, [&](const Track* t) {
            const std::string artist = foldText(t->artist);
            // Que siga un separador: "Ana" no es la de "Anabel".
            return artist.starts_with(lead) && (artist.size() == lead.size() || std::string_view(" ,;&/(").find(artist[lead.size()]) != std::string_view::npos);
        });
        const std::string name = guests ? shortest->artist : i18n::tr("Varios artistas");
        for (Track* track : disc)
            track->albumArtist = name;
    }
}

void LocalLibrary::reload()
{
    std::vector<Track> tracks;
    std::vector<std::pair<int64_t, TrackId>> added;
    Statement select(m_database, "SELECT id, title, artist, album, genre, number, year, duration, disc, album_artist,"
                                 " path, cover, added, video, cover_url, offline, file,"
                                 " EXISTS(SELECT 1 FROM likes WHERE likes.track = tracks.id)"
                                 " FROM tracks WHERE hidden = 0");
    while (select.next()) {
        Track track;
        track.id = int(select.integer(0));
        track.title = select.text(1);
        track.artist = select.text(2);
        track.album = select.text(3);
        track.genre = select.text(4);
        track.number = int(select.integer(5));
        track.year = int(select.integer(6));
        track.duration = select.real(7);
        track.disc = int(select.integer(8));
        track.albumArtist = select.text(9);
        track.cover = select.text(11);
        track.videoId = select.text(13);
        track.coverUrl = select.text(14);
        track.offline = select.integer(15) != 0;
        track.liked = select.integer(17) != 0;
        track.path = select.text(track.isOnline() ? 16 : 10);
        added.emplace_back(select.integer(12), track.id);
        tracks.push_back(std::move(track));
    }
    detectAlbumArtists(tracks);

    // Por artista, disco y número. Las claves se pliegan una sola vez.
    using Key = std::tuple<std::string, std::string, int, int, std::string>;
    std::vector<std::pair<Key, size_t>> order;
    order.reserve(tracks.size());
    for (size_t i = 0; i < tracks.size(); ++i) {
        Track& track = tracks[i];
        if (track.artist.empty())
            track.artist = track.albumArtist.empty() ? i18n::tr("Artista desconocido") : track.albumArtist;
        if (track.album.empty())
            track.album = i18n::tr("Álbum desconocido");
        if (track.genre.empty())
            track.genre = i18n::tr("Sin género");
        order.push_back({{foldText(track.groupArtist()), foldText(track.album), track.disc, track.number, foldText(track.title)}, i});
    }
    std::ranges::sort(order);
    m_tracks.clear();
    m_tracks.reserve(tracks.size());
    m_rows.clear();
    m_saved.clear();
    for (const auto& [key, i] : order) {
        m_rows[tracks[i].id] = m_tracks.size();
        if (tracks[i].isOnline())
            m_saved[tracks[i].videoId] = tracks[i].id;
        m_tracks.push_back(std::move(tracks[i]));
    }

    // Lo último, primero; dentro de una misma tanda, en el orden de la biblioteca.
    std::ranges::sort(added, [this](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first : m_rows[a.second] < m_rows[b.second];
    });
    m_recent.clear();
    for (size_t i = 0; i < std::min(added.size(), kRecentCount); ++i)
        m_recent.push_back(added[i].second);

    m_playlists.clear();
    Statement lists(m_database, "SELECT id, name FROM playlists ORDER BY id");
    while (lists.next())
        m_playlists.push_back({int(lists.integer(0)), lists.text(1), {}});
    Statement members(m_database, "SELECT playlist, track FROM playlist_tracks ORDER BY position");
    while (members.next()) {
        const auto list = std::ranges::find(m_playlists, int(members.integer(0)), &Playlist::id);
        if (list != m_playlists.end() && track(int(members.integer(1))))
            list->tracks.push_back(int(members.integer(1)));
    }
}

void LocalLibrary::loadFolders()
{
    m_folders.clear();
    Statement select(m_database, "SELECT path FROM folders ORDER BY path");
    while (select.next())
        m_folders.push_back(select.text(0));
}

PlaylistId LocalLibrary::createPlaylist(const std::string& name, const std::vector<TrackId>& tracks)
{
    PlaylistId id = 0;
    {
        Transaction transaction(this);
        Statement(m_database, "INSERT INTO playlists (name) VALUES (?)").bind(name).next();
        id = int(sqlite3_last_insert_rowid(m_database));
        insertInto(id, tracks);
    }
    reload();
    changed.emit();
    return id;
}

void LocalLibrary::renamePlaylist(PlaylistId id, const std::string& name)
{
    Statement(m_database, "UPDATE playlists SET name = ? WHERE id = ?").bind(name, id).next();
    reload();
    changed.emit();
}

void LocalLibrary::removePlaylist(PlaylistId id)
{
    Statement(m_database, "DELETE FROM playlists WHERE id = ?").bind(id).next();
    reload();
    changed.emit();
}

size_t LocalLibrary::insertInto(PlaylistId id, const std::vector<TrackId>& tracks)
{
    size_t added = 0;
    Statement insert(m_database, "INSERT OR IGNORE INTO playlist_tracks (playlist, track) VALUES (?, ?)");
    for (TrackId track : tracks) {
        const TrackId saved = insertOnline(track);
        if (saved == 0)
            continue;
        insert.bind(id, saved).next();
        added += size_t(sqlite3_changes(m_database));
    }
    return added;
}

size_t LocalLibrary::addToPlaylist(PlaylistId id, const std::vector<TrackId>& tracks)
{
    size_t added = 0;
    {
        Transaction transaction(this);
        added = insertInto(id, tracks);
    }
    reload();
    changed.emit();
    return added;
}

void LocalLibrary::removeFromPlaylist(PlaylistId id, const std::vector<TrackId>& tracks)
{
    {
        Transaction transaction(this);
        Statement remove(m_database, "DELETE FROM playlist_tracks WHERE playlist = ? AND track = ?");
        for (TrackId track : tracks)
            remove.bind(id, track).next();
    }
    reload();
    changed.emit();
}

void LocalLibrary::removeTracks(const std::vector<TrackId>& tracks)
{
    {
        // Ocultas y no borradas: la próxima revisión de la carpeta las
        // volvería a añadir.
        Transaction transaction(this);
        Statement hide(m_database, "UPDATE tracks SET hidden = 1 WHERE id = ?");
        Statement leave(m_database, "DELETE FROM playlist_tracks WHERE track = ?");
        // Las de YouTube no están en ninguna carpeta.
        Statement remove(m_database, "DELETE FROM tracks WHERE id = ?");
        for (TrackId id : tracks) {
            const Track* found = track(id);
            if (!found || !found->isSaved())
                continue;
            leave.bind(found->id).next();
            (found->isOnline() ? remove : hide).bind(found->id).next();
            std::error_code error;
            if (found->isDownloaded())
                fs::remove(found->path, error);
        }
    }
    reload();
    changed.emit();
}

void LocalLibrary::removeFolder(const std::string& path)
{
    {
        Transaction transaction(this);
        Statement(m_database, "DELETE FROM folders WHERE path = ?").bind(path).next();
        std::vector<int> inside;
        Statement select(m_database, "SELECT id, path FROM tracks");
        while (select.next()) {
            if (isInside(select.text(1), path))
                inside.push_back(int(select.integer(0)));
        }
        Statement remove(m_database, "DELETE FROM tracks WHERE id = ?");
        for (int id : inside)
            remove.bind(id).next();
    }
    loadFolders();
    reload();
    changed.emit();
}

void LocalLibrary::import(const std::vector<std::string>& paths)
{
    Job job {{}, true, true};
    for (const std::string& given : paths) {
        const std::string path = cleanPath(given);
        if (path.empty())
            continue;
        job.paths.push_back(path);
        std::error_code error;
        if (!fs::is_directory(path, error)
            || std::ranges::any_of(m_folders, [&](const std::string& folder) { return isInside(path, folder); }))
            continue;
        // La nueva reemplaza a las que contiene.
        for (const std::string& folder : m_folders) {
            if (isInside(folder, path))
                Statement(m_database, "DELETE FROM folders WHERE path = ?").bind(folder).next();
        }
        Statement(m_database, "INSERT OR IGNORE INTO folders (path) VALUES (?)").bind(path).next();
        loadFolders();
    }
    m_jobs.push_back(std::move(job));
    startNextJob();
}

void LocalLibrary::rescan(bool requested)
{
    m_jobs.push_back({m_folders, requested, false});
    startNextJob();
}

void LocalLibrary::startNextJob()
{
    if (m_importing || m_jobs.empty())
        return;
    if (m_thread.joinable())
        m_thread.join();
    m_job = std::move(m_jobs.front());
    m_jobs.erase(m_jobs.begin());
    m_importing = true;
    m_tracksBefore = m_tracks.size();
    m_failed = 0;

    std::map<std::string, Stamp> known;
    Statement select(m_database, "SELECT path, modified, size FROM tracks WHERE video = ''");
    while (select.next())
        known[select.text(0)] = {select.integer(1), select.integer(2)};

    const auto loop = cutefish::base::EventLoop::current()->handle();
    const auto deliver = [this, loop, alive = std::weak_ptr(m_alive)](Batch batch) {
        loop.post([this, alive, batch = std::move(batch)]() mutable {
            if (alive.lock())
                apply(std::move(batch));
        });
    };
    m_thread = std::thread([this, job = m_job, known = std::move(known), deliver] { scan(job, known, deliver); });
    // Para que se vea que está leyendo.
    changed.emit();
}

void LocalLibrary::scan(const Job& job, const std::map<std::string, Stamp>& known,
                        const std::function<void(Batch)>& deliver) const
{
    TagReader reader(m_coverDirectory);
    Batch batch;
    std::set<std::string> seen;
    auto delivered = std::chrono::steady_clock::now();
    // Pronto la primera vez, para ver algo enseguida; luego con calma, que
    // cada entrega vuelve a llenar la pantalla.
    auto interval = 300ms;

    const auto visit = [&](const std::string& path) {
        std::error_code error;
        const auto size = fs::file_size(path, error);
        const auto modified = error ? fs::file_time_type() : fs::last_write_time(path, error);
        if (error || !seen.insert(path).second)
            return;
        const Stamp stamp {int64_t(modified.time_since_epoch().count()), int64_t(size)};
        const auto before = known.find(path);
        if (before != known.end() && before->second == stamp) {
            batch.unchanged.push_back(path);
            return;
        }
        if (std::optional<Track> track = reader.read(path))
            batch.tracks.push_back({std::move(*track), stamp});
        else
            ++batch.failed;
        const auto now = std::chrono::steady_clock::now();
        if (now - delivered >= interval && !batch.tracks.empty()) {
            deliver(std::exchange(batch, {}));
            delivered = now;
            interval = 2000ms;
        }
    };

    for (const std::string& root : job.paths) {
        std::error_code error;
        if (!fs::is_directory(root, error)) {
            if (fs::is_regular_file(root, error) && isAudioFile(root))
                visit(root);
            continue;
        }
        size_t found = 0;
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, error);
        for (const fs::recursive_directory_iterator end; !error && it != end && !m_cancelled; it.increment(error)) {
            std::error_code ignored;
            const std::string path = it->path().string();
            if (it->is_regular_file(ignored) && isAudioFile(path)) {
                visit(path);
                ++found;
            }
        }
        // Una carpeta vacía puede ser un disco sin montar: sus canciones, y
        // las listas que las usan, se conservan.
        if (error || found == 0 || m_cancelled)
            continue;
        for (auto entry = known.lower_bound(root); entry != known.end() && entry->first.starts_with(root); ++entry) {
            if (isInside(entry->first, root) && !seen.contains(entry->first))
                batch.missing.push_back(entry->first);
        }
    }
    batch.last = true;
    deliver(std::move(batch));
}

void LocalLibrary::apply(Batch batch)
{
    m_failed += batch.failed;
    // Mientras se leía, la carpeta pudo quitarse de la biblioteca.
    std::erase_if(batch.tracks, [this](const ReadTrack& read) {
        const auto covers = [&](const std::string& root) { return isInside(read.track.path, root); };
        const auto root = std::ranges::find_if(m_job.paths, covers);
        return root == m_job.paths.end()
               || (*root != read.track.path && std::ranges::none_of(m_folders, covers));
    });
    {
        Transaction transaction(this);
        Statement upsert(m_database,
                         "INSERT INTO tracks (path, modified, size, title, artist, album, album_artist, genre, number,"
                         " disc, year, duration, cover, added) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
                         " ON CONFLICT (path) DO UPDATE SET modified = excluded.modified, size = excluded.size,"
                         " title = excluded.title, artist = excluded.artist, album = excluded.album,"
                         " album_artist = excluded.album_artist, genre = excluded.genre, number = excluded.number,"
                         " disc = excluded.disc, year = excluded.year, duration = excluded.duration,"
                         " cover = excluded.cover");
        Statement restore(m_database, "UPDATE tracks SET hidden = 0, added = ? WHERE path = ? AND hidden = 1");
        const int64_t now = std::time(nullptr);
        for (const auto& [track, stamp] : batch.tracks) {
            upsert.bind(track.path, stamp.modified, stamp.size, track.title, track.artist, track.album,
                        track.albumArtist, track.genre, track.number, track.disc, track.year, track.duration,
                        track.cover, now)
                    .next();
            if (m_job.restores)
                restore.bind(now, track.path).next();
        }
        if (m_job.restores) {
            for (const std::string& path : batch.unchanged)
                restore.bind(now, path).next();
        }
        Statement remove(m_database, "DELETE FROM tracks WHERE path = ?");
        for (const std::string& path : batch.missing)
            remove.bind(path).next();
    }
    reload();
    if (!batch.last) {
        changed.emit();
        return;
    }
    m_importing = false;
    const ImportResult result {m_job.requested, m_tracks.size() - std::min(m_tracks.size(), m_tracksBefore), m_failed};
    changed.emit();
    importFinished.emit(result);
    startNextJob();
}

} // namespace core
