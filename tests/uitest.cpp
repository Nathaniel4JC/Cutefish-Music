// Maneja la ventana sin pantalla, comprueba el comportamiento y guarda una
// captura de cada pantalla:
//   reproductor-uitest CARPETA
#include "core/backend.h"
#include "core/downloads.h"
#include "core/locallibrary.h"
#include "core/onlinecovers.h"
#include "core/player.h"
#include "samplelibrary.h"
#include "simulatedengine.h"
#include "views/glyphs.h"
#include "views/mainwindow.h"
#include "views/tracktable.h"

#include "base/event_loop.h"
#include "base/file.h"
#include "ui/application.h"
#include "ui/keys.h"
#include "ui/test_input.h"
#include "ui/theme.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

using namespace cutefish::ui;
using views::Section;

static int failures = 0;

static void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok   " : "FALLA", what);
    failures += !ok;
}

// Contesta a las búsquedas cuando la prueba lo dice.
class FakeBackend : public core::Backend
{
public:
    FakeBackend() : Backend({}, {}) {}

    void call(const std::string& method, cutefish::base::json::Value params, Answer answer) override
    {
        if (method == "suggest" || method == "lyrics") {
            (method == "suggest" ? suggests : lyrics).emplace_back(params[method == "suggest" ? "query" : "title"].toString(), std::move(answer));
            return;
        }
        if (method != "search") {
            files.emplace_back(params["path"].toString(), std::move(answer));
            return;
        }
        queries.push_back(params["query"].toString());
        answers.push_back(std::move(answer));
    }

    // Las carátulas y descargas pedidas.
    std::vector<std::pair<std::string, Answer>> files;
    std::vector<std::pair<std::string, Answer>> suggests;
    std::vector<std::pair<std::string, Answer>> lyrics;
    std::vector<std::string> queries;
    std::vector<Answer> answers;
};

static View* find(View* view, const std::string& name)
{
    if (view->name() == name)
        return view;
    for (const auto& child : view->children()) {
        if (View* found = find(child.get(), name))
            return found;
    }
    return nullptr;
}

// Deja que corra lo pendiente en el bucle, como un diálogo que se cierra.
static void settle(Application& app)
{
    app.loop().startTimer(std::chrono::milliseconds(30), false, [&app] { app.loop().quit(); });
    app.loop().run();
}

int main(int argc, char** argv)
{
    const std::string directory = argc > 1 ? argv[1] : "capturas";
    std::filesystem::create_directories(directory);
    Application app(argc, argv, Application::Platform::Headless);
    views::registerGlyphs();

    core::SampleLibrary library;
    core::Player player(library, std::make_unique<core::SimulatedEngine>());
    FakeBackend backend;
    const cutefish::base::file::TemporaryDirectory temporary(std::filesystem::temp_directory_path().string(), "reproductor-");
    const std::string data = temporary.path();
    core::OnlineCovers covers(library, backend, data + "/caratulas");
    core::Downloads downloads(library, backend, data + "/descargas");
    views::MainWindow main(library, player, backend, covers, downloads);
    Window& window = main.window();
    window.resize({1100, 700});
    main.show();
    window.grab();

    const auto capture = [&](const std::string& name) { window.grab().savePng(directory + "/" + name + ".png"); };
    const auto at = [&](const std::string& name, double fraction = 0.5) {
        View* view = find(window.contentView(), name);
        return view->mapToWindow({view->geometry().width * fraction, view->geometry().height / 2});
    };
    const auto click = [&](PointF point) {
        TestInput::click(window, point);
        window.grab();
    };

    // Reproducir desde la tabla.
    capture("1-inicio");
    check(!player.current(), "nada suena al abrir");
    const PointF table = find(window.contentView(), "songs")->mapToWindow({200, 28 + 4 + 30 * 2 + 15});
    click(table);
    click(table);
    check(player.current() && player.current()->id == 3, "doble clic reproduce la fila");
    TestInput::typeKey(window, key::Down);
    TestInput::typeKey(window, key::Return);
    check(player.current()->id == 4, "flecha e Intro reproducen la siguiente fila");

    // El panel inferior.
    click(at("next"));
    check(player.current()->id == 5, "siguiente");
    click(at("previous"));
    check(player.current()->id == 4, "anterior");
    click(at("play"));
    check(!player.isPlaying(), "pausa");
    TestInput::typeKey(window, key::Space, NoModifier, " ");
    check(player.isPlaying(), "la barra espaciadora reanuda");
    click(at("seek", 0.5));
    check(std::abs(player.position() - player.current()->duration / 2) < 3, "la línea de tiempo salta");
    click(at("previous"));
    check(player.current()->id == 4 && player.position() == 0, "anterior vuelve al inicio si ya avanzó");
    click(at("mute"));
    check(player.volume() == 0, "silenciar");
    click(at("mute"));
    check(player.volume() == 0.7, "recupera el volumen");
    click(at("repeat"));
    check(player.repeat() == core::Repeat::All, "repetir todo");
    click(at("shuffle"));
    check(player.shuffle() && player.current()->id == 4, "aleatorio conserva la canción");
    click(at("shuffle"));
    click(at("next"));
    check(player.current()->id == 5, "al quitar aleatorio vuelve el orden");
    player.seek(75);
    capture("2-canciones");

    // Buscar.
    main.setSearch("neon orbita");
    capture("3-busqueda");
    check(core::filterTracks(library, library.allTracks(), "neon orbita").size() == 6, "busca sin acentos ni mayúsculas");
    main.setSearch("zzz");
    capture("4-sin-resultados");
    TestInput::typeKey(window, key::Escape);
    window.grab();

    // Las demás pantallas.
    main.open({Section::Albums});
    capture("5-albumes");
    click(find(window.contentView(), "albums")->mapToWindow({100, 100}));
    check(find(window.contentView(), "album")->isVisible(), "un clic abre el álbum");
    capture("6-album");
    click(at("back"));
    check(find(window.contentView(), "albums")->isVisible(), "volver a los álbumes");
    main.open({Section::Artists});
    capture("7-artistas");
    main.open({Section::Genres});
    capture("8-generos");
    main.open({Section::Playlist, 2});
    capture("9-lista");

    // Elegir varias canciones y crear una lista con ellas.
    main.open({Section::Songs});
    window.grab();
    const auto row = [&](int index) {
        return find(window.contentView(), "songs")->mapToWindow({200, 28 + 4 + 30.0 * index + 15});
    };
    auto* songs = static_cast<views::TrackTable*>(find(window.contentView(), "songs"));
    click(row(1));
    TestInput::press(window, row(3), MouseButton::Left, ShiftModifier);
    TestInput::release(window, row(3));
    check(songs->selectedTracks() == std::vector {2, 3, 4}, "Mayús elige un tramo");
    TestInput::press(window, row(2), MouseButton::Left, ControlModifier);
    TestInput::release(window, row(2));
    check(songs->selectedTracks() == std::vector {2, 4}, "Ctrl quita una");
    capture("12-seleccion");
    const auto top = [&]() -> Window& { return *app.windows().back(); };
    TestInput::click(window, row(3), MouseButton::Right);
    check(&top() != &window, "el botón derecho abre el menú");
    top().grab().savePng(directory + "/13-menu.png");
    check(songs->selectedTracks() == std::vector {2, 4}, "y conserva la selección");
    // Reproducir, aleatorio, a continuación, Añadir a la lista > Nueva lista.
    for (int i = 0; i < 4; ++i)
        TestInput::typeKey(top(), key::Down);
    TestInput::typeKey(top(), key::Right);
    top().grab().savePng(directory + "/14-submenu.png");
    TestInput::typeKey(top(), key::Return);
    settle(app);
    View* field = find(top().contentView(), "name");
    check(field != nullptr, "pide el nombre de la lista");
    if (field) {
        TestInput::typeText(top(), "Favoritas");
        top().grab().savePng(directory + "/15-nueva-lista.png");
        TestInput::typeKey(top(), key::Return);
        settle(app);
    }
    const core::Playlist* created = &library.playlists().back();
    check(created->name == "Favoritas" && created->tracks == std::vector {2, 4}, "crea la lista con las elegidas");
    const core::PlaylistId id = created->id;
    main.open({Section::Playlist, id});
    window.grab();
    click(row(0));
    TestInput::typeKey(window, key::Delete);
    check(library.playlist(id)->tracks == std::vector {4}, "Suprimir la quita de la lista");
    capture("16-lista-nueva");
    library.removePlaylist(id);
    window.grab();
    check(find(window.contentView(), "songs")->isVisible(), "eliminar la lista abierta vuelve a Canciones");

    // Un álbum con imagen: sirve cualquiera, como la primera captura.
    main.open({Section::Albums});
    core::Album album = core::groupAlbums(library, library.allTracks()).front();
    album.cover = directory + "/1-inicio.png";
    main.openAlbum(album);
    window.grab();
    settle(app);
    settle(app);
    capture("18-caratula");
    main.open({Section::Songs});

    main.showAbout();
    settle(app);
    check(find(top().contentView(), "about") != nullptr, "se abre Acerca de");
    top().grab().savePng(directory + "/19-acerca-de.png");
    TestInput::typeKey(top(), key::Escape);
    settle(app);
    check(&top() == &window, "Escape cierra Acerca de");

    // YouTube.
    main.open({Section::Online});
    capture("21-youtube");
    TestInput::typeText(window, "soda");
    check(backend.queries.empty(), "no busca mientras se escribe");
    TestInput::typeKey(window, key::Return);
    check(backend.queries == std::vector<std::string> {"soda"}, "Intro busca en YouTube");
    main.setSearch("soda stereo");
    const auto tracks = [](const std::string& id) {
        return *cutefish::base::json::Value::parse(
                R"({"tracks":[{"id":")" + id + R"(","title":"De Música Ligera","artists":[{"name":"Soda Stereo"},{"name":"Otro"}],)"
                R"("album":{"name":"Canción Animal"},"duration":213},{"id":"b","title":"Persiana Americana","artists":[],"duration":292}]})");
    };
    backend.answers.at(1)(tracks("a"), {});
    backend.answers.at(0)(tracks("vieja"), {});
    window.grab();
    auto* online = static_cast<views::TrackTable*>(find(window.contentView(), "online-songs"));
    const PointF first = online->mapToWindow({200, 28 + 4 + 15});
    click(first);
    TestInput::typeKey(window, key::letter('a'), ControlModifier);
    const std::vector<core::TrackId> results = online->selectedTracks();
    check(results.size() == 2 && library.track(results[0])->videoId == "a", "muestra la última búsqueda, no una anterior");
    check(library.track(results[0])->artist == "Soda Stereo, Otro", "con todos sus artistas");
    click(first);
    capture("22-youtube-resultados");
    settle(app);
    click(first);
    click(first);
    check(player.current() && player.current()->videoId == "a", "doble clic reproduce la de YouTube");
    main.open({Section::Songs});
    main.open({Section::Online});
    window.grab();
    TestInput::click(window, first);
    TestInput::typeKey(window, key::letter('a'), ControlModifier);
    check(online->selectedTracks() == results, "la búsqueda se conserva al cambiar de sección");
    main.setSearch("nada");
    backend.answers.at(2)({}, "Sin conexión a internet");
    capture("23-youtube-error");
    check(player.current() && player.current()->videoId == "a", "buscar otra cosa no corta la que suena");
    main.open({Section::Songs});

    // Sugerencias mientras se escribe.
    {
        const auto wait = [&] {
            for (int i = 0; i < 7; ++i)
                settle(app);
            window.grab();
        };
        const auto suggest = [&](const std::string& texts) {
            backend.suggests.back().second(*cutefish::base::json::Value::parse(R"({"texts":[)" + texts + "]}"), {});
            window.grab();
        };
        main.open({Section::Online});
        main.setSearch({});
        const size_t searches = backend.queries.size();
        TestInput::typeText(window, "Sod");
        TestInput::typeText(window, "a");
        wait();
        View* list = find(window.contentView(), "suggestions");
        check(backend.suggests.size() == 1 && backend.suggests[0].first == "Soda", "pide sugerencias una vez, al hacer una pausa");
        suggest(R"("soda stereo","soda stereo en la ciudad de la furia","música ligera soda")");
        check(list->isVisible(), "y las muestra");
        TestInput::typeKey(window, key::Down);
        TestInput::typeKey(window, key::Down);
        capture("31-sugerencias");
        TestInput::typeKey(window, key::Up);
        TestInput::typeKey(window, key::Return);
        check(!list->isVisible() && backend.queries.size() == searches + 1 && backend.queries.back() == "soda stereo",
              "las flechas eligen una e Intro la busca");
        TestInput::typeText(window, " e");
        wait();
        suggest(R"("soda stereo en vivo","soda stereo exitos")");
        click(find(list, "suggestion")->mapToWindow({60, 16}));
        check(!list->isVisible() && backend.queries.back() == "soda stereo en vivo", "un clic también la busca");
        TestInput::typeText(window, "x");
        wait();
        suggest(R"("otra")");
        TestInput::typeKey(window, key::Escape);
        check(!list->isVisible() && backend.queries.size() == searches + 2, "Escape las cierra sin buscar");
        TestInput::typeText(window, "y");
        wait();
        suggest(R"("otra")");
        click({500, 400});
        check(!list->isVisible(), "y una pulsación fuera también");
        TestInput::typeText(window, "z");
        wait();
        TestInput::typeKey(window, key::Return);
        suggest(R"("tarde")");
        check(!list->isVisible(), "una respuesta que llega después de buscar no las abre");
        main.open({Section::Songs});
    }

    // La letra.
    {
        View* page = find(window.contentView(), "lyrics");
        View* message = find(page, "lyrics-message");
        const auto frames = [&](int count) {
            static uint64_t time = 1'000'000'000;
            for (int i = 0; i < count; ++i)
                TestInput::presentFrame(window, time += 16'000'000);
        };
        player.play({3, 4}, 0);
        click(at("cover"));
        check(page->isVisible() && backend.lyrics.size() == 1, "la carátula del panel abre la letra y la pide");
        capture("32-letra-buscando");
        std::string lines;
        const char* const kText[] = {"Primera línea de la canción", "", "Una línea bastante más larga que las demás para que ocupe dos renglones",
                                     "La que se canta ahora", "La siguiente", "Responde la otra voz", "Una más", "Y otra", "La última"};
        for (int i = 0; i < 9; ++i) {
            std::string words;
            std::string text = kText[i];
            for (size_t start = 0, n = 0; start < text.size(); ++n) {
                const size_t end = std::min(text.find(' ', start), text.size());
                words += (words.empty() ? "[\"" : ",[\"") + text.substr(start, end - start) + "\"," + std::to_string(i * 10000 + n * 1000) + ","
                         + std::to_string(i * 10000 + n * 1000 + 1000) + "]";
                start = end + 1;
            }
            lines += std::string(i ? "," : "") + R"({"start":)" + std::to_string(i * 10000) + R"(,"end":)" + std::to_string(i * 10000 + 10000)
                     + (i == 5 ? R"(,"right":true)" : "") + R"(,"words":[)" + words + "]}";
        }
        player.seek(32.5);
        backend.lyrics[0].second(*cutefish::base::json::Value::parse(R"({"synced":true,"source":"LRCLib","lines":[)" + lines + "]}"), {});
        window.grab();
        settle(app);
        settle(app);
        frames(60);
        capture("33-letra");
        std::vector<View*> views;
        const std::function<void(View*)> collect = [&](View* parent) {
            if (parent->name() == "lyric-line")
                views.push_back(parent);
            for (const auto& child : parent->children())
                collect(child.get());
        };
        collect(page);
        check(views.size() == 9, "muestra todas las líneas");
        View* text = find(page, "lyrics-text");
        const auto top = [&](int index) { return views.at(size_t(index))->mapToWindow({0, 0}).y - text->mapToWindow({0, 0}).y; };
        const double place = top(3);
        check(views[3]->opacity() == 1 && views[4]->opacity() < 0.6 && views[6]->opacity() < views[4]->opacity(),
              "la que suena brilla y las demás se apagan");
        player.seek(41);
        frames(90);
        check(std::abs(top(4) - place) < 2 && views[4]->opacity() == 1, "avanza con la música");
        click(views[6]->mapToWindow({30, 10}));
        check(std::abs(player.position() - 60) < 0.5, "pulsar una línea salta a ella");
        frames(90);
        ScrollEvent wheel;
        wheel.value120Y = -240;
        wheel.deltaY = -120;
        const double before = top(6);
        TestInput::scroll(window, text->mapToWindow({50, 200}), wheel);
        frames(40);
        check(top(6) > before + 20, "la rueda la mueve");
        capture("34-letra-a-mano");
        player.seek(14);
        click(at("play"));
        window.grab();
        TestInput::typeKey(window, key::Space, NoModifier, " ");
        check(player.isPlaying(), "la barra espaciadora sigue funcionando");
        click(at("next"));
        check(backend.lyrics.size() == 2 && message->isVisible(), "al cambiar de canción pide la otra");
        backend.lyrics[1].second({}, "Sin conexión a internet");
        capture("35-letra-error");
        player.setVolume(0.6);
        check(backend.lyrics.size() == 2, "si falla no insiste sola");
        click(at("close-lyrics"));
        check(!page->isVisible() && find(window.contentView(), "search")->parent()->isVisible(), "el botón la cierra");
        TestInput::typeKey(window, key::letter('l'), ControlModifier);
        check(page->isVisible() && backend.lyrics.size() == 3, "si falló, al abrirla se pide otra vez");
        backend.lyrics[2].second(*cutefish::base::json::Value::parse(
                R"({"synced":false,"source":"YouTube Music","lines":[{"words":[["Sin",0,0],["tiempos",0,0]]},{"words":[]},{"words":[["Otra",0,0],["estrofa",0,0]]}]})"), {});
        window.resize({820, 520});
        window.grab();
        settle(app);
        capture("36-letra-sin-tiempos");
        window.resize({1100, 700});
        TestInput::typeKey(window, key::Escape);
        window.grab();
        check(!page->isVisible(), "Escape la cierra");
        TestInput::typeKey(window, key::letter('l'), ControlModifier);
        check(backend.lyrics.size() == 3, "y ya no se vuelve a pedir");
        main.open({Section::Albums});
        check(!page->isVisible(), "abrir otra sección la cierra");
    }

    // Una biblioteca vacía.
    {
        core::SampleLibrary none(false);
        core::Player silent(none, std::make_unique<core::SimulatedEngine>());
        core::OnlineCovers noCovers(none, backend, data + "/caratulas");
        core::Downloads noDownloads(none, backend, data + "/descargas");
        views::MainWindow second(none, silent, backend, noCovers, noDownloads);
        second.window().resize({1100, 700});
        second.show();
        second.window().grab().savePng(directory + "/17-vacia.png");
        check(find(second.window().contentView(), "empty")->isVisible(), "sin música invita a añadirla");
        second.open({Section::Online});
        second.window().grab();
        const size_t before = backend.queries.size();
        TestInput::typeText(second.window(), "eres");
        TestInput::typeKey(second.window(), key::Return);
        check(backend.queries.size() == before + 1 && backend.queries.back() == "eres",
              "sin música local también se puede buscar en YouTube");
    }

    // Guardar y descargar de YouTube, con la biblioteca de verdad.
    {
        core::LocalLibrary real(data + "/biblioteca.db", data + "/locales");
        core::OnlineCovers images(real, backend, data + "/caratulas");
        core::Downloads files(real, backend, data + "/descargas");
        files.start();
        core::Player silent(real, std::make_unique<core::SimulatedEngine>());
        views::MainWindow third(real, silent, backend, images, files);
        Window& view = third.window();
        view.resize({1100, 700});
        third.show();
        third.open({Section::Saved});
        view.grab().savePng(directory + "/24-guardadas-vacia.png");
        third.open({Section::Online});
        third.setSearch("soda");
        backend.files.clear();
        backend.answers.back()(*cutefish::base::json::Value::parse(
                R"({"tracks":[{"id":"a","title":"De Música Ligera","artists":[{"name":"Soda Stereo"}],"album":{"name":"Canción Animal"},)"
                R"("duration":213,"thumbs":[{"url":"u1"}]},{"id":"b","title":"Persiana Americana","artists":[{"name":"Soda Stereo"}],)"
                R"("album":{"name":"Signos"},"duration":292,"thumbs":[{"url":"u2"}]},{"id":"c","title":"Zoom","artists":)"
                R"([{"name":"Soda Stereo"}],"album":{"name":"Sueño Stereo"},"duration":200}]})"), {});
        check(backend.files.size() == 2, "pide las carátulas de los resultados");
        std::filesystem::copy_file(directory + "/1-inicio.png", backend.files[0].first);
        backend.files[0].second({}, {});
        const auto wait = [&] {
            for (int i = 0; i < 6; ++i) {
                settle(app);
                view.grab();
            }
        };
        wait();
        view.grab().savePng(directory + "/25-youtube-caratula.png");
        View* table = find(view.contentView(), "online-songs");
        auto* list = static_cast<views::TrackTable*>(table);
        const auto state = [&](int index) {
            // Los botones salen en el orden de las filas.
            std::vector<View*> buttons;
            const std::function<void(View*)> collect = [&](View* parent) {
                if (parent->name() == "track-state")
                    buttons.push_back(parent);
                for (const auto& child : parent->children())
                    collect(child.get());
            };
            collect(table);
            std::ranges::sort(buttons, {}, [](View* button) { return button->mapToWindow({0, 0}).y; });
            TestInput::click(view, buttons.at(size_t(index))->mapToWindow({12, 12}));
            view.grab();
        };
        state(0);
        check(real.tracks().size() == 1 && real.tracks()[0].videoId == "a" && !real.tracks()[0].offline, "el botón + la guarda");
        state(0);
        check(real.tracks()[0].offline && backend.files.size() == 3, "y la nube la descarga");
        state(0);
        check(!real.tracks()[0].offline, "otra pulsación cancela");
        std::ofstream(backend.files[2].first.c_str());
        backend.files[2].second({}, {});
        state(0);
        state(1);
        state(1);
        std::filesystem::create_directories(data + "/descargas");
        std::ofstream(backend.files.at(3).first) << "audio";
        backend.files.at(3).second({}, {});
        wait();
        view.grab().savePng(directory + "/26-youtube-estados.png");
        check(real.track(list->tracks()[0])->isDownloaded() && real.track(list->tracks()[1])->offline, "una descargada y otra en camino");
        third.open({Section::Saved});
        view.grab().savePng(directory + "/27-guardadas.png");
        check(list->tracks().size() == 2, "las guardadas tienen su sección");
        third.open({Section::Downloaded});
        view.grab();
        check(list->tracks().size() == 2, "las descargadas también");
        const PointF row = list->mapToWindow({400, 28 + 4 + 22});
        TestInput::click(view, row, MouseButton::Right);
        check(&top() != &view, "con su menú");
        top().grab().savePng(directory + "/28-menu-youtube.png");
        TestInput::typeKey(top(), key::Escape);
        settle(app);
        third.open({Section::Albums});
        wait();
        view.grab().savePng(directory + "/29-albumes-youtube.png");
        const core::PlaylistId id = real.createPlaylist("Mezcla", real.allTracks());
        third.open({Section::Playlist, id});
        view.grab().savePng(directory + "/30-lista-youtube.png");
    }

    // Tema oscuro y tamaño mínimo.
    Theme::setCurrent(Theme::dark());
    main.showAbout();
    settle(app);
    top().grab().savePng(directory + "/20-acerca-de-oscuro.png");
    TestInput::typeKey(top(), key::Escape);
    settle(app);
    main.open({Section::Albums});
    capture("10-oscuro-albumes");
    main.open({Section::Songs});
    window.resize({820, 520});
    capture("11-oscuro-minimo");

    // Fin de la cola.
    player.play({1, 2}, 1);
    player.next();
    check(player.current()->id == 1, "con repetir todo, la cola vuelve a empezar");
    player.cycleRepeat();
    player.cycleRepeat();
    player.play({1, 2}, 1);
    player.next();
    check(!player.isPlaying() && player.current()->id == 2, "sin repetir, la cola se detiene al final");

    std::printf(failures ? "%d fallos\n" : "todo bien\n", failures);
    return failures ? 1 : 0;
}
