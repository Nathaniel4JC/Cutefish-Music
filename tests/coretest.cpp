// Prueba la biblioteca y el sonido con archivos de verdad, creados aquí:
// tonos cortos en WAV con sus etiquetas. mpv reproduce sin tarjeta de sonido.
//   cutefish-music-coretest biblioteca|guardadas|abrir|letra|sonido|youtube|ecualizador|ajustes
//   cutefish-music-coretest internet build/cutefish-music-backend
#include "core/backend.h"
#include "core/browsercookies.h"
#include "core/catalog.h"
#include "core/downloads.h"
#include "core/equalizer.h"
#include "core/fileopener.h"
#include "core/instance.h"
#include "core/locallibrary.h"
#include "core/lyrics.h"
#include "core/mpvengine.h"
#include "core/onlinecovers.h"
#include "core/player.h"
#include "core/preferences.h"
#include "core/streamingengine.h"
#include "core/tagreader.h"
#include "core/updater.h"
#include "core/youtubeauth.h"
#include "i18n.h"

#include "base/event_loop.h"
#include "base/file.h"
#include "base/settings.h"

#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>
#include <taglib/tvariant.h>

#include <sqlite3.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string_view>

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using cutefish::base::EventLoop;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok   " : "FALLA", what);
    failures += !ok;
}

// Corre el bucle hasta que se cumpla; falso si se agota el tiempo.
static bool waitFor(EventLoop& loop, const std::function<bool()>& done, std::chrono::milliseconds timeout = 5000ms)
{
    const auto limit = std::chrono::steady_clock::now() + timeout;
    const int timer = loop.startTimer(5ms, true, [&] {
        if (done() || std::chrono::steady_clock::now() > limit)
            loop.quit();
    });
    loop.run();
    loop.stopTimer(timer);
    return done();
}

static void writeTone(const fs::path& path, double seconds)
{
    constexpr uint32_t kRate = 8000;
    const auto samples = uint32_t(seconds * kRate);
    fs::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary);
    const auto number = [&](uint32_t value, int bytes) { file.write(reinterpret_cast<const char*>(&value), bytes); };
    file << "RIFF";
    number(36 + samples * 2, 4);
    file << "WAVEfmt ";
    number(16, 4);
    number(1, 2);
    number(1, 2);
    number(kRate, 4);
    number(kRate * 2, 4);
    number(2, 2);
    number(16, 2);
    file << "data";
    number(samples * 2, 4);
    for (uint32_t i = 0; i < samples; ++i)
        number(uint16_t(int16_t(3000 * std::sin(i * 0.35))), 2);
}

struct Tags
{
    const char* title = "";
    const char* artist = "";
    const char* album = "";
    int number = 0;
    const char* albumArtist = "";
};

static void writeSong(const fs::path& path, const Tags& tags, double seconds = 0.6, const std::string& picture = {})
{
    writeTone(path, seconds);
    TagLib::FileRef file(path.c_str());
    TagLib::PropertyMap properties;
    const auto set = [&](const char* key, const std::string& value) {
        if (!value.empty())
            properties[key] = TagLib::StringList(TagLib::String(value, TagLib::String::UTF8));
    };
    set("TITLE", tags.title);
    set("ARTIST", tags.artist);
    set("ALBUM", tags.album);
    set("ALBUMARTIST", tags.albumArtist);
    set("TRACKNUMBER", tags.number ? std::to_string(tags.number) : "");
    file.setProperties(properties);
    if (!picture.empty()) {
        file.setComplexProperties("PICTURE", {{{"data", TagLib::ByteVector(picture.data(), unsigned(picture.size()))},
                                               {"mimeType", TagLib::String("image/png")}}});
    }
    file.save();
}

static core::TrackId idOf(const core::Library& library, const std::string& title)
{
    const auto found = std::ranges::find(library.tracks(), title, &core::Track::title);
    return found == library.tracks().end() ? 0 : found->id;
}

static void testLibrary()
{
    cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
    const fs::path base = temporary.path();
    const fs::path music = base / "música";
    const std::string database = (base / "datos" / "biblioteca.db").string();
    const std::string covers = (base / "caratulas").string();
    EventLoop loop;

    const std::string png = "\x89PNG\r\n\x1a\nfalsa";
    writeSong(music / "Mareas/1.wav", {"Orilla", "Costa Lenta", "Mareas", 1}, 0.6, png);
    writeSong(music / "Mareas/2.wav", {"Faro", "Costa Lenta feat. Ana", "Mareas", 2});
    writeSong(music / "Verano/a.wav", {"Sol", "Ana", "Éxitos", 1});
    writeSong(music / "Verano/b.wav", {"Playa", "Luis", "Éxitos", 2});
    writeSong(music / "Banda/x.wav", {"Tema", "Invitado", "Disco", 1, "La Banda"}, 3);
    writeTone(music / "sueltas/07 - Neón Sur - Eco.wav", 0.6);
    std::ofstream(music / "Verano/folder.jpg") << "\xFF\xD8";
    std::ofstream(music / "roto.mp3") << "esto no es música";
    std::ofstream(music / "notas.txt") << "tampoco";

    std::optional<core::LocalLibrary> library(std::in_place, database, covers);
    std::optional<core::ImportResult> result;
    auto finished = library->importFinished.connect([&](const core::ImportResult& r) { result = r; });
    const auto settle = [&] {
        result.reset();
        return waitFor(loop, [&] { return result && !library->isImporting(); });
    };

    // Cargar música.
    library->import({music.string()});
    check(library->isImporting(), "leer una carpeta no bloquea");
    check(settle() && result->added == 6, "lee las seis canciones de la carpeta");
    check(result->failed == 1, "avisa del archivo que no se puede leer");
    check(library->folders().size() == 1, "recuerda la carpeta");
    const core::Track* echo = library->track(idOf(*library, "Eco"));
    check(echo && echo->artist == "Neón Sur" && echo->number == 7, "sin etiquetas usa el nombre del archivo");
    check(echo && std::abs(echo->duration - 0.6) < 0.05, "lee la duración");

    // Álbumes y artistas.
    const auto albums = core::groupAlbums(*library, library->allTracks());
    const auto album = [&](const std::string& title) {
        const auto found = std::ranges::find(albums, title, &core::Album::title);
        return found == albums.end() ? core::Album() : *found;
    };
    check(albums.size() == 4, "detecta los álbumes");
    check(album("Mareas").tracks.size() == 2 && album("Mareas").artist == "Costa Lenta", "un invitado no parte el álbum");
    check(album("Éxitos").tracks.size() == 2 && album("Éxitos").artist == i18n::tr("Varios artistas"), "reconoce una recopilación");
    check(album("Disco").artist == "La Banda", "respeta el artista del álbum");
    check(fs::exists(album("Mareas").cover) && album("Mareas").cover.starts_with(covers), "saca la carátula del archivo");
    check(album("Éxitos").cover.ends_with("folder.jpg"), "usa la imagen de la carpeta");

    // Listas.
    const core::TrackId orilla = idOf(*library, "Orilla");
    const core::TrackId sol = idOf(*library, "Sol");
    const core::TrackId playa = idOf(*library, "Playa");
    const core::PlaylistId list = library->createPlaylist("Viaje", {sol, orilla});
    check(library->addToPlaylist(list, {orilla, playa}) == 1, "una canción no se repite en la lista");
    check(library->playlist(list)->tracks == std::vector {sol, orilla, playa}, "la lista conserva el orden");
    library->removeFromPlaylist(list, {orilla});
    library->renamePlaylist(list, "Coche");

    // Me gusta: se guarda con la canción y avisa del cambio.
    {
        int likedEvents = 0;
        auto likedSubscription = library->likedChanged.connect([&](core::TrackId) { ++likedEvents; });
        library->setLiked(orilla, true);
        check(library->track(orilla) && library->track(orilla)->liked && likedEvents == 1,
              "marca una canción con me gusta");
        core::Track onlineSong;
        onlineSong.title = "De YouTube";
        onlineSong.videoId = "video1";
        const core::TrackId online = library->addOnline(onlineSong);
        library->setLiked(online, true);
        check(library->track(online) && library->track(online)->liked, "las de YouTube sin guardar también lo recuerdan");
        library->setLiked(online, false);
        check(library->track(online) && !library->track(online)->liked, "y se desmarcan");
    }

    // Lo guardado sigue al volver a abrir.
    finished.reset();
    library.reset();
    library.emplace(database, covers);
    finished = library->importFinished.connect([&](const core::ImportResult& r) { result = r; });
    check(library->tracks().size() == 6, "la biblioteca se guarda");
    check(library->playlists().size() == 1 && library->playlists()[0].name == "Coche"
                  && library->playlists()[0].tracks == std::vector {sol, playa},
          "las listas se guardan");
    check(library->track(orilla) && library->track(orilla)->liked, "el me gusta se guarda");
    library->setLiked(orilla, false);
    check(library->track(orilla) && !library->track(orilla)->liked, "y se quita");

    // Cambios en la carpeta.
    writeSong(music / "Mareas/3.wav", {"Bajamar", "Costa Lenta", "Mareas", 3});
    writeSong(music / "Verano/a.wav", {"Sol nuevo", "Ana", "Éxitos", 1}, 0.8);
    fs::remove(music / "Banda/x.wav");
    library->rescan(false);
    settle();
    check(idOf(*library, "Bajamar") != 0, "encuentra la canción nueva");
    check(idOf(*library, "Sol nuevo") == sol, "una etiqueta cambiada conserva la canción y sus listas");
    check(idOf(*library, "Tema") == 0, "quita la que se borró del disco");

    // Quitar de la biblioteca.
    library->removeTracks({playa});
    library->rescan(false);
    settle();
    check(!library->track(playa) && library->playlist(list)->tracks == std::vector {sol}, "lo quitado no vuelve al revisar");
    library->import({(music / "Verano/b.wav").string()});
    settle();
    check(library->track(playa) != nullptr, "vuelve si se añade a propósito");

    // Un disco desmontado: la carpeta queda vacía.
    const size_t before = library->tracks().size();
    fs::rename(music, base / "otra");
    fs::create_directories(music);
    library->rescan(false);
    settle();
    check(library->tracks().size() == before, "una carpeta vacía no borra la biblioteca");
    fs::remove(music);
    library->rescan(false);
    settle();
    check(library->tracks().size() == before, "una carpeta que falta tampoco");
    fs::rename(base / "otra", music);

    library->removeFolder(library->folders()[0]);
    check(library->tracks().empty() && library->playlist(list)->tracks.empty(), "quitar la carpeta quita sus canciones");
    check(fs::exists(music / "Mareas/2.wav"), "pero no toca los archivos");

    // Cerrar a media lectura.
    library->import({music.string()});
    finished.reset();
    library.reset();
    waitFor(loop, [] { return false; }, 50ms);
    check(true, "se puede cerrar mientras lee");

}

static void testSound()
{
    cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
    const fs::path base = temporary.path();
    const fs::path music = base / "música";
    EventLoop loop;
    // Más largos que lo que mpv guarda en su búfer, o no informa la posición.
    writeSong(music / "Mareas/1.wav", {"Orilla", "Costa Lenta", "Mareas", 1}, 1.5);
    writeSong(music / "Mareas/3.wav", {"Bajamar", "Costa Lenta", "Mareas", 3}, 1.5);
    writeSong(music / "larga.wav", {"Larga", "Ana", "", 0}, 20);
    std::optional<core::LocalLibrary> library(std::in_place, (base / "biblioteca.db").string(), (base / "caratulas").string());
    library->import({music.string()});
    waitFor(loop, [&] { return !library->isImporting(); });
    const core::TrackId orilla = idOf(*library, "Orilla");

    core::Player player(*library, std::make_unique<core::MpvEngine>(true));
    std::vector<std::string> failed;
    const auto onFailed = player.failed.connect([&](const core::Track& track) { failed.push_back(track.title); });
    const core::TrackId bajamar = idOf(*library, "Bajamar");
    player.play({orilla, bajamar}, 0);
    check(waitFor(loop, [&] { return player.position() > 0.1; }), "mpv reproduce");
    check(waitFor(loop, [&] { return player.current()->id == bajamar; }), "al terminar pasa a la siguiente");
    check(waitFor(loop, [&] { return !player.isPlaying(); }) && player.position() == 0, "se detiene al final de la cola");
    player.togglePlaying();
    check(waitFor(loop, [&] { return player.position() > 0.1; }) && player.current()->id == bajamar,
          "reproducir después del final la vuelve a tocar");

    player.setRepeat(core::Repeat::One);
    int starts = 0;
    const auto onChanged = player.changed.connect([&] { ++starts; });
    check(waitFor(loop, [&] { return starts >= 2; }) && player.current()->id == bajamar, "repetir una la repite");
    player.setRepeat(core::Repeat::Off);

    const core::TrackId larga = idOf(*library, "Larga");
    player.play({larga}, 0);
    player.seek(12);
    check(waitFor(loop, [&] { return player.position() > 12.1; }) && player.position() < 14, "salta aunque aún se esté abriendo");
    player.seek(5);
    check(waitFor(loop, [&] { return player.position() > 5.1; }) && player.position() < 7, "salta hacia atrás");
    player.togglePlaying();
    waitFor(loop, [] { return false; }, 100ms);
    const double paused = player.position();
    waitFor(loop, [] { return false; }, 400ms);
    check(player.position() == paused, "la pausa detiene el tiempo");
    player.togglePlaying();
    check(waitFor(loop, [&] { return player.position() > paused; }), "y sigue donde estaba");

    player.play({larga, orilla}, 0);
    player.playNext({bajamar});
    player.next();
    check(player.current()->id == bajamar, "reproducir a continuación");
    player.next();
    check(player.current()->id == orilla, "y luego sigue la cola");

    // Detener justo al terminar una y abrir otra, como con las de YouTube.
    {
        core::MpvEngine engine(true);
        double position = 0;
        bool finished = false;
        engine.onDuration = [](double) {};
        engine.onPosition = [&](double seconds) { position = seconds; };
        engine.onFailed = [] {};
        engine.onFinished = [&] {
            finished = true;
            position = 0;
            engine.stop();
            engine.load(*library->track(larga));
        };
        engine.load(*library->track(orilla));
        engine.setPaused(false);
        check(waitFor(loop, [&] { return finished && position > 0.1; }), "detener no alcanza a la canción siguiente");
        engine.stop();
        engine.load(*library->track(larga));
        position = 0;
        check(waitFor(loop, [&] { return position > 0.1; }), "ni si se detiene a la mitad");
    }

    // Archivos que ya no están.
    fs::rename(music / "Mareas/1.wav", base / "1.wav");
    player.play({orilla, larga}, 0);
    check(waitFor(loop, [&] { return player.current()->id == larga && player.position() > 0.1; }) && failed.size() == 1,
          "si falta un archivo avisa y sigue");
    player.setRepeat(core::Repeat::All);
    player.play({orilla}, 0);
    check(waitFor(loop, [&] { return !player.isPlaying(); }) && failed.size() == 2, "no insiste sin fin con lo que falla");

    player.play({larga}, 0);
    library->removeTracks({larga});
    check(!player.current() && !player.isPlaying(), "quitar la que suena la detiene");
}

// Apunta lo que le piden y avisa cuando la prueba lo dice.
class FakeEngine : public core::Engine
{
public:
    void load(const core::Track& track) override { path = track.path; start = 0; ++loads; }
    void stop() override { path.clear(); }
    void setPaused(bool value) override { paused = value; }
    void seek(double seconds) override { start = seconds; }
    void setVolume(double value) override { volume = value; }
    void setEqualizer(const core::Equalizer& value) override { equalizer = value; }

    std::string path;
    double start = 0;
    bool paused = true;
    int loads = 0;
    double volume = -1;
    core::Equalizer equalizer;
};

class FakeBackend : public core::Backend
{
public:
    FakeBackend() : Backend({}, {}) {}
    void call(const std::string& method, cutefish::base::json::Value params, Answer answer) override
    {
        calls.push_back({method, std::move(params)});
        answers.push_back(std::move(answer));
    }
    void reply(size_t index, const std::string& url)
    {
        const Answer answer = answers.at(index);
        answer(cutefish::base::json::Value::object({{"url", url}}), url.empty() ? "no" : "");
    }

    // Como el servicio: deja el archivo y contesta.
    void finishFile(size_t index, const std::string& error = {})
    {
        const std::string path = calls.at(index).params["path"].toString();
        if (error.empty() && calls[index].method == "cover")
            std::ofstream(path) << "\xFF\xD8";
        else if (error.empty())
            writeTone(path, 0.6);
        const Answer answer = answers.at(index);
        answer({}, error);
    }

    struct Call
    {
        std::string method;
        cutefish::base::json::Value params;
    };
    std::vector<Call> calls;
    std::vector<Answer> answers;
};

// Las canciones de YouTube en la biblioteca, en listas y descargadas.
static void testOpen()
{
    cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
    const fs::path base = fs::canonical(temporary.path());
    EventLoop loop;
    writeSong(base / "con espacio & ñ.wav", {"Uno", "Ana", "", 0}, 3);
    writeSong(base / "dos.wav", {"Dos", "Ana", "", 0}, 3);
    writeSong(base / "carpeta/tres.wav", {"Tres", "Ana", "", 0}, 3);
    std::ofstream(base / "roto.mp3") << "esto no es música";
    const std::string one = (base / "con espacio & ñ.wav").string(), two = (base / "dos.wav").string();

    fs::create_symlink(two, base / "enlace.wav");
    check(core::localFiles({"file://" + base.string() + "/con%20espacio%20%26%20%C3%B1.wav", (base / "enlace.wav").string(),
                            "/no/existe.mp3", "https://example.com/a.mp3"})
                  == std::vector<std::string> {one, two},
          "entiende rutas, direcciones y enlaces, y descarta lo que no existe");

    core::LocalLibrary library((base / "datos.db").string(), (base / "caratulas").string());
    core::Player player(library, std::make_unique<core::MpvEngine>(true));
    core::FileOpener opener(library, player);
    const auto playing = [&] { return player.current() ? player.current()->title : std::string(); };
    opener.open({});
    check(!library.isImporting(), "sin archivos no hace nada");
    opener.open({two, one});
    check(waitFor(loop, [&] { return player.isPlaying(); }) && playing() == "Dos" && library.tracks().size() == 2,
          "abrir archivos los añade y los reproduce en orden");
    player.next();
    check(playing() == "Uno", "uno tras otro");
    opener.open({two});
    check(playing() == "Dos" && !library.isImporting(), "los que ya están suenan enseguida");
    library.removeTracks({idOf(library, "Uno")});
    opener.open({one});
    check(waitFor(loop, [&] { return playing() == "Uno"; }), "uno quitado de la biblioteca vuelve al abrirlo");
    library.import({(base / "carpeta").string()});
    library.rescan(false);
    writeSong(base / "cuatro.wav", {"Cuatro", "Ana", "", 0}, 3);
    opener.open({(base / "cuatro.wav").string()});
    check(waitFor(loop, [&] { return playing() == "Cuatro"; }), "espera su turno si se está leyendo otra cosa");
    opener.open({(base / "roto.mp3").string()});
    check(waitFor(loop, [&] { return !library.isImporting(); }) && playing() == "Cuatro", "lo que no es música no corta la que suena");
}

static void testSaved()
{
    using cutefish::base::json::Value;
    cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
    const fs::path base = temporary.path();
    const std::string database = (base / "biblioteca.db").string();
    const std::string covers = (base / "caratulas").string();
    EventLoop loop;
    writeSong(base / "música/1.wav", {"Orilla", "Costa Lenta", "Mareas", 1});

    // La biblioteca de quien usaba la versión sin canciones de YouTube.
    {
        sqlite3* old = nullptr;
        sqlite3_open(database.c_str(), &old);
        const std::string sql =
                "CREATE TABLE folders (path TEXT PRIMARY KEY);"
                "CREATE TABLE tracks (id INTEGER PRIMARY KEY AUTOINCREMENT, path TEXT NOT NULL UNIQUE, modified INTEGER NOT NULL,"
                " size INTEGER NOT NULL, title TEXT NOT NULL, artist TEXT NOT NULL, album TEXT NOT NULL, album_artist TEXT NOT NULL,"
                " genre TEXT NOT NULL, number INTEGER NOT NULL, disc INTEGER NOT NULL, year INTEGER NOT NULL, duration REAL NOT NULL,"
                " cover TEXT NOT NULL, added INTEGER NOT NULL, hidden INTEGER NOT NULL DEFAULT 0);"
                "CREATE TABLE playlists (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL);"
                "CREATE TABLE playlist_tracks (position INTEGER PRIMARY KEY AUTOINCREMENT, playlist INTEGER NOT NULL REFERENCES"
                " playlists(id) ON DELETE CASCADE, track INTEGER NOT NULL REFERENCES tracks(id) ON DELETE CASCADE, UNIQUE (playlist, track));"
                "INSERT INTO tracks VALUES (7, '/vieja.mp3', 1, 1, 'Vieja', 'Ana', 'Disco', '', '', 1, 0, 2000, 60, '', 1, 0);"
                "INSERT INTO playlists VALUES (3, 'De antes'); INSERT INTO playlist_tracks VALUES (1, 3, 7);"
                "PRAGMA user_version = 1;";
        check(sqlite3_exec(old, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK, "prepara una biblioteca antigua");
        sqlite3_close(old);
    }
    std::optional<core::LocalLibrary> library(std::in_place, database, covers);
    check(library->track(7) && library->track(7)->title == "Vieja" && !library->track(7)->isOnline()
                  && library->playlist(3)->tracks == std::vector {7},
          "una biblioteca de la versión anterior se conserva");

    const auto results = Value::parse(
            R"([{"id":"a","title":"Uno","artists":[{"name":"Ana"},{"name":"Luis"}],"album":{"name":"Disco A"},"duration":100,)"
            R"("thumbs":[{"url":"chica"},{"url":"grande"}]},)"
            R"({"id":"b","title":"Dos","artists":[{"name":"Ana"}],"album":{"name":"Disco A"},"duration":200,"thumbs":[{"url":"grande"}]},)"
            R"({"id":"c","title":"Tres","artists":[{"name":"Eva"}],"duration":300}])");
    std::vector<core::TrackId> found = core::addOnlineTracks(*library, *results);
    check(library->tracks().size() == 1, "lo encontrado no entra solo en la biblioteca");

    // Carátulas.
    FakeBackend backend;
    std::optional<core::OnlineCovers> images(std::in_place, *library, backend, covers);
    images->request(found);
    check(backend.calls.size() == 1 && backend.calls[0].method == "cover" && backend.calls[0].params["url"].toString() == "grande",
          "pide una vez la carátula que comparten, la más grande");
    library->saveOnline({found[0]});
    backend.finishFile(0);
    const std::string cover = library->track(found[1])->cover;
    check(fs::exists(cover) && library->track(found[0])->isSaved() && library->track(found[0])->cover == cover,
          "la carátula llega a las encontradas y a las guardadas");
    images->request(found);
    check(backend.calls.size() == 1, "y no se vuelve a pedir");

    // Guardar y listas.
    const core::Track* one = library->track(found[0]);
    check(one->isSaved() && one->videoId == "a" && !library->track(found[1])->isSaved(), "guarda la elegida");
    check(core::addOnlineTracks(*library, *results) == found && library->track(found[0])->isSaved(), "otra búsqueda la reconoce");
    const core::PlaylistId list = library->createPlaylist("Mezcla", {found[0], 7, found[1], found[1]});
    check(library->playlist(list)->tracks.size() == 3 && library->tracks().size() == 3, "una lista mezcla las de YouTube y las del disco");
    check(library->addToPlaylist(list, {found[0], found[2]}) == 1, "y no las repite");
    const auto albums = core::groupAlbums(*library, library->allTracks());
    check(std::ranges::any_of(albums, [](const core::Album& album) { return album.title == "Disco A" && album.tracks.size() == 2; }),
          "un invitado no parte su álbum");

    // Descargas.
    std::optional<core::Downloads> downloads(std::in_place, *library, backend, (base / "descargas").string());
    std::vector<core::Downloads::Result> finished;
    auto onFinished = downloads->finished.connect([&](const core::Downloads::Result& result) { finished.push_back(result); });
    downloads->start();
    library->setOffline({found[0], found[1], 7}, true);
    check(backend.calls.size() == 2 && backend.calls[1].method == "download", "descarga de una en una");
    const std::string firstVideo = backend.calls[1].params["id"].toString();
    backend.finishFile(1);
    const auto byVideo = [&](const std::string& video) -> const core::Track* {
        const auto at = std::ranges::find(library->tracks(), video, &core::Track::videoId);
        return at == library->tracks().end() ? nullptr : &*at;
    };
    check(byVideo(firstVideo)->isDownloaded() && backend.calls.size() == 3 && finished.empty(), "y sigue con la otra");
    core::TagReader reader(covers);
    // Aparte y en WAV, que es lo que se sabe crear aquí.
    const std::string wav = (base / "etiquetas.wav").string();
    writeTone(wav, 0.6);
    core::writeTags(*byVideo(firstVideo), wav);
    const auto tagged = reader.read(wav);
    check(tagged && tagged->title == byVideo(firstVideo)->title && tagged->artist == byVideo(firstVideo)->artist
                  && tagged->album == "Disco A" && !tagged->cover.empty(),
          "el archivo lleva sus datos y su carátula");
    backend.finishFile(2, "Sin conexión a internet");
    check(finished.size() == 1 && finished[0].downloaded == 1 && finished[0].failed == 1
                  && finished[0].error == "Sin conexión a internet" && backend.calls.size() == 3,
          "un fallo se cuenta y no se repite solo");
    library->setOffline({found[2]}, true);
    const std::string cancelled = backend.calls[3].params["path"].toString();
    library->setOffline({found[2]}, false);
    backend.finishFile(3);
    check(!fs::exists(cancelled) && !library->track(found[2])->isDownloaded() && finished.size() == 1, "cancelar borra lo que llegue");

    // Cerrar con una descarga pendiente y otra cuyo archivo se perdió.
    const std::string kept = byVideo(firstVideo)->path;
    library->setOffline({found[2]}, true);
    onFinished.reset();
    downloads.reset();
    images.reset();
    library.reset();
    library.emplace(database, covers);
    check(library->playlist(list)->tracks.size() == 4 && byVideo(firstVideo)->path == kept && byVideo("c")->offline
                  && byVideo("a")->cover == cover,
          "todo se guarda, también lo pendiente");
    library.reset();
    fs::remove(kept);
    library.emplace(database, covers);
    check(!byVideo(firstVideo)->isDownloaded() && byVideo(firstVideo)->offline, "si falta el archivo, se vuelve a bajar");

    // Las carpetas no afectan a las de YouTube.
    library->import({(base / "música").string()});
    waitFor(loop, [&] { return !library->isImporting(); });
    library->removeFolder(library->folders()[0]);
    check(library->tracks().size() == 4, "revisar y quitar carpetas no las toca");

    // Quitarlas borra la descarga, y nada más.
    const std::string file = (base / "descargas/z.m4a").string();
    writeTone(file, 0.1);
    library->setDownloaded(byVideo("a")->id, file);
    const core::TrackId again = core::addOnlineTracks(*library, *results)[0];
    core::Player player(*library, std::make_unique<core::MpvEngine>(true));
    player.play({again}, 0);
    library->removeTracks({again});
    check(!byVideo("a") && !fs::exists(file) && library->track(7), "quitar una de YouTube borra su descarga");
    check(player.current() && !player.current()->isSaved(), "y si vino de la búsqueda, sigue en la cola");
    library->saveOnline({again});
    check(byVideo("a") != nullptr, "se puede volver a guardar");
}

static void testYoutube()
{
    using cutefish::base::json::Value;
    const fs::path base = fs::temp_directory_path() / ("cutefish-music-youtube-" + std::to_string(getpid()));
    fs::create_directories(base);
    EventLoop loop;

    // El proceso del servicio, con un guion que contesta al revés y se cae.
    const fs::path script = base / "servicio";
    std::ofstream(script) << "#!/bin/sh\nread a; read b\nprintf '{\"id\":2,\"result\":{\"n\":'; sleep 0.05\n"
                             "echo '2}}'; echo '{\"id\":1,\"error\":\"motivo\"}'\nread c\n";
    fs::permissions(script, fs::perms::owner_all);
    {
        core::Backend backend(script.string(), base.string());
        std::vector<std::string> log;
        const auto note = [&](const std::string& name) {
            return [&log, name](const Value& result, const std::string& error) {
                log.push_back(name + (error.empty() ? std::to_string(result["n"].toInt()) : "!" + error));
            };
        };
        backend.call("x", {}, note("a"));
        backend.call("x", {}, note("b"));
        check(waitFor(loop, [&] { return log.size() == 2; }) && log == std::vector<std::string> {"b2", "a!motivo"},
              "cada respuesta va a su pedido, aunque llegue partida o en otro orden");
        backend.call("x", {}, note("c"));
        check(waitFor(loop, [&] { return log.size() == 3; }) && log[2].starts_with("c!"), "si el servicio se cae, avisa");
        backend.call("x", {}, note("d"));
        waitFor(loop, [] { return false; }, 50ms);
        check(log.size() == 3, "y el siguiente pedido lo levanta otra vez");
    }
    {
        core::Backend missing((base / "no-existe").string(), base.string());
        bool failed = false;
        missing.call("x", {}, [&](const Value&, const std::string& error) { failed = !error.empty(); });
        check(!failed && waitFor(loop, [&] { return failed; }), "sin el servicio, avisa después");
    }
    fs::remove_all(base);

    // Las canciones de YouTube en el motor de sonido.
    FakeBackend backend;
    auto owned = std::make_unique<FakeEngine>();
    FakeEngine& inner = *owned;
    core::StreamingEngine engine(std::move(owned), backend);
    int finished = 0, failed = 0;
    engine.onPosition = [](double) {};
    engine.onDuration = [](double) {};
    engine.onFinished = [&] { ++finished; };
    engine.onFailed = [&] { ++failed; };
    core::Track song;
    song.videoId = "a";
    song.duration = 200;
    core::Track local;
    local.path = "/disco.mp3";

    engine.load(song);
    engine.setPaused(false);
    engine.seek(30);
    engine.load(song);
    engine.setPaused(false);
    engine.seek(40);
    backend.reply(0, "vieja");
    check(inner.path.empty(), "la respuesta de la canción anterior no cuenta");
    backend.reply(1, "url1");
    check(inner.path == "url1" && inner.start == 40 && !inner.paused, "abre la dirección donde se pidió");

    inner.onPosition(90);
    inner.onFinished();
    check(finished == 0 && failed == 0 && backend.answers.size() == 3, "si se corta a la mitad pide otra dirección");
    engine.setPaused(true);
    backend.reply(2, "url2");
    check(inner.path == "url2" && inner.start == 90 && inner.paused, "y sigue donde iba, con la pausa pedida entretanto");
    inner.onFailed();
    check(failed == 1 && backend.answers.size() == 3, "no insiste si se corta en el mismo sitio");
    engine.setPaused(false);
    check(backend.answers.size() == 4, "reproducir después lo intenta otra vez");
    engine.load(local);
    backend.reply(3, "tarde");
    check(inner.path == "/disco.mp3", "una del disco se abre sin el servicio");
    inner.onFailed();
    check(failed == 2 && backend.answers.size() == 4, "y sus fallos no lo consultan");
    core::Track downloaded = song;
    downloaded.path = "/proc/self/exe";
    engine.load(downloaded);
    check(inner.path == downloaded.path && backend.answers.size() == 4, "una descargada tampoco lo necesita");
    downloaded.path = "/no-existe.m4a";
    engine.load(downloaded);
    check(backend.answers.size() == 5, "salvo que su archivo ya no esté");
    backend.answers.pop_back();

    engine.load(song);
    backend.reply(4, "url3");
    inner.onPosition(198);
    inner.onFinished();
    check(finished == 1, "al llegar al final termina");
    engine.load(song);
    backend.reply(5, "");
    check(failed == 3, "sin dirección, falla");
}

static void testLyrics()
{
    const core::Lyrics lyrics = core::parseLyrics(*cutefish::base::json::Value::parse(
            R"({"synced":true,"byWord":true,"source":"Unison","lines":[{"start":9000,"end":12000,"words":[["dos",9000,9500]]},)"
            R"({"start":2000,"end":4000,"right":true,"words":[["una",2000,2500],["línea",2500,3000]]}]})"));
    check(lyrics.lines.size() == 2 && lyrics.lines[0].words.size() == 2 && lyrics.lines[0].right, "ordena las líneas");
    check(lyrics.lines[0].words[1].text == "línea" && lyrics.lines[0].words[1].end == 3, "con los tiempos en segundos");
    check(lyrics.lineAt(1) == -1 && lyrics.lineAt(1.9) == 0 && lyrics.lineAt(5) == 0 && lyrics.lineAt(500) == 1,
          "sabe qué línea se canta, un poco adelantada");
    check(core::parseLyrics({}).lineAt(5) == -1, "sin letra, ninguna");
    core::Track track;
    track.path = "/home/alguien/privado.mp3";
    track.title = "Una";
    track.artist = "Alguien";
    track.albumArtist = "Varios";
    const auto params = core::lyricsParams(track);
    check(params.serialize().find("privado") == std::string::npos && params["artists"][0]["name"].toString() == "Alguien",
          "de una del disco no sale la ruta");
}

// Contra YouTube, sin simular nada. No la corre ctest: depende de internet.
static void testInternet(const std::string& program)
{
    const fs::path base = fs::temp_directory_path() / ("cutefish-music-internet-" + std::to_string(getpid()));
    EventLoop loop;
    core::LocalLibrary library((base / "biblioteca.db").string(), (base / "caratulas").string());
    core::Backend backend(program, (base / "youtube").string());
    std::vector<core::TrackId> found;
    backend.call("search", cutefish::base::json::Value::object({{"query", "soda stereo"}}),
                 [&](const cutefish::base::json::Value& result, const std::string&) {
                     found = core::addOnlineTracks(library, result["tracks"]);
                 });
    std::vector<std::string> suggested;
    backend.call("suggest", cutefish::base::json::Value::object({{"query", "soda ste"}}),
                 [&](const cutefish::base::json::Value& result, const std::string&) {
                     for (const auto& text : result["texts"].toArray())
                         suggested.push_back(text.toString());
                 });
    check(waitFor(loop, [&] { return found.size() > 1; }, 15s), "encuentra canciones");
    check(waitFor(loop, [&] { return !suggested.empty(); }, 10s) && suggested[0].starts_with("soda ste"), "sugiere cómo terminar lo escrito");
    std::vector<core::TrackId> byArtist;
    std::vector<core::Card> albums;
    std::string failure;
    const auto artist = cutefish::base::json::Value::object({{"name", "soda stéreo"}});
    backend.call("artistSongs", artist, [&](const cutefish::base::json::Value& result, const std::string&) {
        byArtist = core::addOnlineTracks(library, result["tracks"]);
    });
    backend.call("artist", artist, [&](const cutefish::base::json::Value& result, const std::string&) {
        albums = core::readCards(result["albums"]);
    });
    backend.call("artist", cutefish::base::json::Value::object({{"name", "zzqq no existe 991"}}),
                 [&](const cutefish::base::json::Value&, const std::string& error) { failure = error; });
    check(waitFor(loop, [&] { return byArtist.size() > 20 && !albums.empty(); }, 25s), "el canal de un artista, con sus discos");
    check(std::ranges::all_of(byArtist, [&](core::TrackId id) { return library.track(id)->artist.find("Soda Stereo") != std::string::npos; }),
          "solo con canciones suyas");
    check(waitFor(loop, [&] { return !failure.empty(); }, 10s) && failure.starts_with("No se encontró"), "avisa si no existe");
    core::Track song;
    song.title = "De Música Ligera";
    song.artist = "Soda Stereo";
    song.duration = 213;
    core::Lyrics lyrics;
    backend.call("lyrics", core::lyricsParams(song), [&](const cutefish::base::json::Value& result, const std::string&) {
        lyrics = core::parseLyrics(result);
    });
    check(waitFor(loop, [&] { return !lyrics.lines.empty(); }, 15s) && lyrics.synced && lyrics.lineAt(100) > 0,
          "encuentra la letra con tiempos de una canción del disco");
    if (found.size() > 1) {
        core::Player player(library, std::make_unique<core::StreamingEngine>(std::make_unique<core::MpvEngine>(true), backend));
        int failed = 0;
        const auto onFailed = player.failed.connect([&](const core::Track&) { ++failed; });
        const auto started = std::chrono::steady_clock::now();
        player.play(found, 0);
        check(waitFor(loop, [&] { return player.position() > 1; }, 15s), "suena");
        std::printf("      un segundo de música a los %.1f s\n",
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
        check(std::abs(player.duration() - player.current()->duration) < 3, "con la duración anunciada");
        const double late = player.duration() - 6;
        player.seek(late);
        check(waitFor(loop, [&] { return player.position() > late + 1; }, 15s), "salta cerca del final");
        check(waitFor(loop, [&] { return player.current()->id == found[1] && player.position() > 1; }, 20s) && failed == 0,
              "y al terminar suena la siguiente");

        // Carátula y descarga de verdad, y la descargada suena sin el servicio.
        core::OnlineCovers covers(library, backend, (base / "youtube/caratulas").string());
        covers.request({found[0]});
        check(waitFor(loop, [&] { return !library.track(found[0])->cover.empty(); }, 15s), "baja la carátula");
        core::Downloads downloads(library, backend, (base / "descargas").string());
        downloads.start();
        library.setOffline({found[0]}, true);
        check(waitFor(loop, [&] { return library.track(found[0])->isDownloaded(); }, 40s), "descarga la canción");
        core::TagReader reader((base / "leidas").string());
        const auto file = reader.read(library.track(found[0])->path);
        check(file && std::abs(file->duration - library.track(found[0])->duration) < 3 && !file->cover.empty()
                      && file->title == library.track(found[0])->title,
              "entera, con sus datos y su carátula");
        core::Backend none("/no-existe", base.string());
        core::Player offline(library, std::make_unique<core::StreamingEngine>(std::make_unique<core::MpvEngine>(true), none));
        offline.play({found[0]}, 0);
        offline.seek(100);
        check(waitFor(loop, [&] { return offline.position() > 101; }, 10s) && offline.position() < 103, "y suena sin servicio");
    }
    fs::remove_all(base);
}

static void testEqualizer()
{
    check(core::Equalizer::kBands == 9, "nueve bandas");
    check(core::Equalizer::kFrequencies == std::array {62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000},
          "de 62 Hz a 16 kHz");
    core::Equalizer equalizer;
    check(!equalizer.active() && equalizer.filter().empty(), "plano al inicio, sin filtro");

    equalizer.setGain(0, 6);
    equalizer.setGain(4, -3.5);
    equalizer.setGain(8, 30);
    check(equalizer.active() && equalizer.gain(8) == core::Equalizer::kMaxGain, "limita la ganancia a +12 dB");
    equalizer.setGain(8, -99);
    check(equalizer.gain(8) == core::Equalizer::kMinGain, "y a −12 dB");
    equalizer.setGain(0, 6);
    equalizer.setGain(4, -3.5);
    equalizer.setGain(8, 2);
    const std::string filter = equalizer.filter();
    bool all = filter.starts_with("lavfi=[");
    for (const int frequency : core::Equalizer::kFrequencies)
        all = all && filter.find("equalizer=f=" + std::to_string(frequency) + ":") != std::string::npos;
    check(all && filter.find("aresample=48000") != std::string::npos, "una cadena lavfi con las nueve bandas");

    const std::string saved = equalizer.serialize();
    const core::Equalizer restored = core::Equalizer::deserialize(saved);
    check(restored.gains() == equalizer.gains(), "guarda y recupera las bandas");
    check(core::Equalizer::deserialize("").gains() == std::array<double, core::Equalizer::kBands> {}, "texto vacío: plano");
    equalizer.reset();
    check(!equalizer.active() && equalizer.filter().empty(), "restablecer lo deja plano");

    // Presets: nombres conocidos, plano primero y todas las bandas en rango.
    const auto& presets = core::Equalizer::presets();
    auto named = [&](const char* name) {
        return std::any_of(presets.begin(), presets.end(),
                           [name](const core::EqualizerPreset& preset) { return std::string_view(preset.name) == name; });
    };
    check(presets.size() >= 6 && named("Plano") && named("Graves") && named("Clásica") && named("Dance") &&
              named("Rock") && named("Agudos") && named("Voz"),
          "incluye presets de graves, clásica, dance, rock, agudos y voz");
    bool inRange = true;
    for (const core::EqualizerPreset& preset : presets) {
        for (double gain : preset.gains)
            inRange = inRange && gain >= core::Equalizer::kMinGain && gain <= core::Equalizer::kMaxGain;
    }
    check(inRange, "las bandas de los presets caben en ±12 dB");
    check(!presets.empty() && presets.front().gains == std::array<double, core::Equalizer::kBands> {},
          "el primer preset es plano");
    check(equalizer.presetIndex() == 0, "un ecualizador plano reconoce el preset Plano");
    const auto rock = std::find_if(presets.begin(), presets.end(),
                                   [](const core::EqualizerPreset& preset) { return std::string_view(preset.name) == "Rock"; });
    check(rock != presets.end(), "existe el preset Rock");
    if (rock != presets.end()) {
        core::Equalizer withRock;
        withRock.setGains(rock->gains);
        check(withRock.presetIndex() == int(rock - presets.begin()) && withRock.active(),
              "reconoce el preset Rock y activa el filtro");
        withRock.setGain(4, 1.5);
        check(withRock.presetIndex() == -1, "si se mueve una banda pasa a personalizado");
    }

    // Presets propios: se guardan y recuperan para la configuración.
    const core::EqualizerPreset own {"Mi graves", {6, 5, 4, 2, 0, 0, 0, -1, -2}, true};
    const std::optional<core::EqualizerPreset> back =
            core::Equalizer::decodeCustomPreset(core::Equalizer::encodeCustomPreset(own.name, own.gains));
    check(back && back->custom && back->name == own.name && back->gains == own.gains,
          "guarda y recupera un preset propio");
    const std::vector<std::string> stored = core::Equalizer::encodeCustomPresets({presets.front(), own});
    check(stored.size() == 1, "solo guarda los presets propios");
    const std::vector<core::EqualizerPreset> customs = core::Equalizer::decodeCustomPresets(stored);
    check(customs.size() == 1 && customs[0].custom && customs[0].name == "Mi graves" && customs[0].gains == own.gains,
          "recupera la lista de presets propios");
    const std::vector<core::EqualizerPreset> cleaned =
            core::Equalizer::decodeCustomPresets({"A\t1,2,3,4,5,6,7,8,9", "A\t0,0,0,0,0,0,0,0,0", "roto"});
    check(cleaned.size() == 1 && cleaned[0].name == "A" && cleaned[0].gains[0] == 0,
          "reemplaza por nombre y descarta entradas rotas");

    // El envoltorio de YouTube pasa el ecualizador al motor de sonido.
    FakeBackend streamingBackend;
    auto inner = std::make_unique<FakeEngine>();
    FakeEngine* innerPtr = inner.get();
    core::StreamingEngine streaming(std::move(inner), streamingBackend);
    core::Equalizer applied;
    applied.setGain(2, 5);
    streaming.setEqualizer(applied);
    check(innerPtr->equalizer.filter() == applied.filter(), "StreamingEngine reenvía el ecualizador");

    // Fundido cruzado: baja al acercarse al final y sube al empezar.
    {
        cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
        const fs::path base = temporary.path();
        writeSong(base / "xfade.wav", {.title = "Fundido", .artist = "Prueba", .album = "Prueba"}, 10.0);
        EventLoop loop;
        std::optional<core::LocalLibrary> library(
                std::in_place, (base / "biblioteca.db").string(), (base / "caratulas").string());
        library->import({base.string()});
        waitFor(loop, [&] { return !library->isImporting(); });
        check(library->tracks().size() == 1, "prepara la canción para el fundido");
        if (!library->tracks().empty()) {
            auto engine = std::make_unique<FakeEngine>();
            FakeEngine* fake = engine.get();
            core::Player player(*library, std::move(engine));
            player.play({library->tracks()[0].id}, 0);
            check(player.crossfadeSeconds() == 0, "el fundido cruzado empieza desactivado");
            player.setCrossfadeSeconds(2);
            check(player.crossfadeSeconds() == 2, "acepta de 0 a 5 segundos");
            fake->onPosition(1.0);
            check(std::abs(fake->volume - player.volume() * 0.5) < 0.001, "sube el volumen durante el fundido de entrada");
            fake->onPosition(5.0);
            check(std::abs(fake->volume - player.volume()) < 0.001, "en el centro suena a volumen normal");
            fake->onPosition(9.0);
            check(std::abs(fake->volume - player.volume() * 0.5) < 0.001, "y lo baja al final");
            player.setCrossfadeSeconds(0);
            check(std::abs(fake->volume - player.volume()) < 0.001, "desactivarlo recupera el volumen entero");
        }
    }

    // mpv acepta el filtro y sigue sonando, también con un WAV de 8 kHz.
    cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
    const fs::path base = temporary.path();
    EventLoop loop;
    writeTone(base / "tono.wav", 2.0);
    std::optional<core::LocalLibrary> library(std::in_place, (base / "biblioteca.db").string(), (base / "caratulas").string());
    library->import({base.string()});
    waitFor(loop, [&] { return !library->isImporting(); });
    check(library->tracks().size() == 1, "prepara la canción de prueba");
    if (library->tracks().empty())
        return;
    core::Player player(*library, std::make_unique<core::MpvEngine>(true));
    int failed = 0;
    const auto onFailed = player.failed.connect([&](const core::Track&) { ++failed; });
    player.setEqualizerBand(0, 4);
    player.setEqualizerBand(8, -4);
    player.play({library->tracks()[0].id}, 0);
    check(waitFor(loop, [&] { return player.position() > 0.1; }), "suena con el ecualizador activo");
    player.setEqualizerBand(4, 6);
    const double before = player.position();
    check(waitFor(loop, [&] { return player.position() > before + 0.1; }) && failed == 0,
          "cambiar una banda en plena reproducción no la corta");
    player.resetEqualizer();
    const double flat = player.position();
    check(waitFor(loop, [&] { return player.position() > flat + 0.1; }) && failed == 0,
          "y restablecer tampoco");
}


void testSettings()
{
    // Comparar versiones: la de GitHub puede venir con «v» delante.
    check(core::compareVersions("1.0.0", "0.0.14") > 0, "1.0.0 es más nueva que 0.0.14");
    check(core::compareVersions("1.0.0", "1.0.0") == 0, "la misma versión es igual");
    check(core::compareVersions("1.0.0", "1.0.1") < 0, "una versión menor es más vieja");
    check(core::compareVersions("1.2", "1.2.0") == 0, "los ceros que faltan no cuentan");

    // Las preferencias se guardan al momento y se vuelven a leer igual.
    cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
    const fs::path base = temporary.path();
    const fs::path file = base / "ajustes.ini";
    {
        cutefish::base::Settings settings(file.string());
        core::Preferences preferences(settings);
        check(!preferences.monoAudio() && preferences.gapless() && !preferences.normalizeVolume()
                      && !preferences.crossfade() && preferences.menubarPlayer() && preferences.youtubeMusic()
                      && preferences.updatePolicy() == core::UpdatePolicy::Ask,
              "las preferencias empiezan con valores de fábrica");
        preferences.setMonoAudio(true);
        preferences.setGapless(false);
        preferences.setNormalizeVolume(true);
        preferences.setCrossfadeSeconds(4);
        check(!preferences.crossfade() && preferences.effectiveCrossfadeSeconds() == 0,
              "los segundos del fundido se recuerdan aunque esté apagado");
        preferences.setCrossfade(true);
        check(preferences.effectiveCrossfadeSeconds() == 4, "encender el fundido aplica los segundos guardados");
        preferences.setCrossfade(false);
        preferences.setCrossfadeSeconds(2);
        preferences.setCrossfade(true);
        preferences.setMenubarPlayer(false);
        preferences.setYouTubeMusic(false);
        preferences.setUpdatePolicy(core::UpdatePolicy::Automatic);
        settings.sync();
    }
    {
        cutefish::base::Settings settings(file.string());
        core::Preferences preferences(settings);
        check(preferences.monoAudio() && !preferences.gapless() && preferences.normalizeVolume(),
              "audio mono, sin cortes y normalizado se recuerdan");
        check(preferences.crossfade() && preferences.effectiveCrossfadeSeconds() == 2,
              "el fundido cruzado y sus 2 segundos se recuerdan");
        check(!preferences.menubarPlayer() && !preferences.youtubeMusic(), "la barra y YouTube se recuerdan");
        check(preferences.updatePolicy() == core::UpdatePolicy::Automatic, "la política de actualizaciones se recuerda");
    }
    // Lo guardado por la versión anterior (player/crossfade = segundos) se respeta.
    {
        const fs::path legacy = base / "viejo.ini";
        {
            cutefish::base::Settings settings(legacy.string());
            settings.setValue("player/crossfade", 3);
            settings.sync();
        }
        cutefish::base::Settings settings(legacy.string());
        core::Preferences preferences(settings);
        check(preferences.crossfade() && preferences.effectiveCrossfadeSeconds() == 3,
              "un fundido de 3 segundos de antes sigue encendido");
    }
    // El reproductor guarda las opciones de sonido y avisa del cambio.
    {
        cutefish::base::EventLoop loop;
        core::LocalLibrary library((base / "biblioteca.db").string(), (base / "caratulas").string());
        core::Player player(library, std::make_unique<core::MpvEngine>(true));
        int changes = 0;
        const auto subscription = player.changed.connect([&] { ++changes; });
        player.setMonoAudio(true);
        player.setGapless(false);
        player.setNormalizeVolume(true);
        check(player.audioOptions().mono && !player.audioOptions().gapless && player.audioOptions().normalizeVolume
                      && changes == 3,
              "el reproductor guarda las opciones de sonido y avisa");
    }
}

int main(int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "";
    if (part.empty() || part == "biblioteca")
        testLibrary();
    if (part.empty() || part == "guardadas")
        testSaved();
    if (part.empty() || part == "sonido")
        testSound();
    if (part.empty() || part == "youtube")
        testYoutube();
    if (part.empty() || part == "abrir")
        testOpen();
    if (part.empty() || part == "letra")
        testLyrics();
    if (part.empty() || part == "ecualizador")
        testEqualizer();
    if (part.empty() || part == "ajustes")
        testSettings();
    if (part == "cookies") {
        // Diagnóstico: ¿encuentra alguna sesión de Google en los navegadores?
        // Con el programa del servicio como segundo argumento, además la
        // comprueba contra YouTube Music (signIn + authStatus).
        const auto session = core::findBrowserSession();
        if (!session) {
            std::printf("sin sesión de navegador\n");
            return 1;
        }
        std::printf("navegador: %s (%zu bytes)\n", session->browser.c_str(), session->cookie.size());
        if (argc > 2) {
            cutefish::base::EventLoop loop;
            cutefish::base::file::TemporaryDirectory temporary(fs::temp_directory_path().string(), "cutefish-music-");
            const fs::path temporaryPath = temporary.path();
            const std::string cookies = (temporaryPath / "cookies.txt").string();
            core::Backend backend(argv[2], (temporaryPath / "cache").string(), cookies);
            int code = 1;
            cutefish::base::json::Value params = cutefish::base::json::Value::object();
            params.insert("cookie", session->cookie);
            backend.call("signIn", params, [&](const cutefish::base::json::Value& result, const std::string& error) {
                std::printf("signIn: %s\n", !error.empty() ? error.c_str() : result.serialize().c_str());
                backend.call("library", cutefish::base::json::Value::object(),
                             [&](const cutefish::base::json::Value& library, const std::string& libraryError) {
                                 if (!libraryError.empty()) {
                                     std::printf("library: %s\n", libraryError.c_str());
                                 } else {
                                     std::printf("library: %zu tarjetas, %zu canciones\n",
                                                 library["cards"].toArray().size(), library["tracks"].toArray().size());
                                     code = 0;
                                 }
                                 loop.quit();
                             });
            });
            loop.startTimer(std::chrono::milliseconds(40000), false, [&] { loop.quit(); });
            loop.run();
            return code;
        }
        return 0;
    }
    if (part == "internet" && argc > 2)
        testInternet(argv[2]);
    std::printf(failures ? "%d fallos\n" : "todo bien\n", failures);
    return failures ? 1 : 0;
}
