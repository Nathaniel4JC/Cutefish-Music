// Maneja la ventana sin pantalla, comprueba el comportamiento y guarda una
// captura de cada pantalla:
//   cutefish-music-uitest CARPETA
#include "core/backend.h"
#include "core/downloads.h"
#include "core/equalizer.h"
#include "core/locallibrary.h"
#include "core/onlinecovers.h"
#include "core/player.h"
#include "core/preferences.h"
#include "core/updater.h"
#include "core/youtubeauth.h"
#include "samplelibrary.h"
#include "simulatedengine.h"
#include "views/covergrid.h"
#include "views/glyphs.h"
#include "views/mainwindow.h"
#include "views/nowplaying.h"
#include "views/tracktable.h"
#include "views/transparency.h"
#include "i18n.h"
#include "version.h"

#include "base/event_loop.h"
#include "base/file.h"
#include "base/settings.h"
#include "ui/application.h"
#include "ui/combo_box.h"
#include "ui/slider.h"
#include "ui/switch.h"
#include "ui/header_button.h"
#include "ui/keys.h"
#include "ui/navigation_buttons.h"
#include "ui/label.h"
#include "ui/menu.h"
#include "ui/test_input.h"
#include "ui/theme.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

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
        if (method == "artist" || method == "artistSongs" || method == "collection") {
            catalog.push_back({method, std::move(params), std::move(answer)});
            return;
        }
        if (method != "search") {
            files.emplace_back(params["path"].toString(), std::move(answer));
            return;
        }
        queries.push_back(params["query"].toString());
        kinds.push_back(params["kind"].toString());
        answers.push_back(std::move(answer));
    }

    struct Call
    {
        std::string method;
        cutefish::base::json::Value params;
        Answer answer;
    };
    // Artistas, álbumes y playlists.
    std::vector<Call> catalog;
    std::vector<std::string> kinds;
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

static views::LikeButton* findLike(View* view, core::TrackId track)
{
    if (auto* like = dynamic_cast<views::LikeButton*>(view); like && like->track() == track) {
        // Una fila guardada en la reserva del ListView no cuenta; el corazón
        // sí puede estar oculto hasta que el puntero pase por encima.
        View* row = like->parent();
        return row && row->isVisible() ? like : nullptr;
    }
    if (!view->isVisible())
        return nullptr;
    for (const auto& child : view->children()) {
        if (views::LikeButton* found = findLike(child.get(), track))
            return found;
    }
    return nullptr;
}

static View* findByText(View* view, const std::string& text)
{
    for (const auto& child : view->children()) {
        if (auto* label = dynamic_cast<Label*>(child.get()); label && label->text() == text)
            return label;
        if (View* found = findByText(child.get(), text))
            return found;
    }
    return nullptr;
}

static void clickIn(Window& window, View* view)
{
    TestInput::click(window, view->mapToWindow({view->geometry().width / 2, view->geometry().height / 2}));
}

// Deja que corra lo pendiente en el bucle, como un diálogo que se cierra.
static void settle(Application& app)
{
    app.loop().startTimer(std::chrono::milliseconds(30), false, [&app] { app.loop().quit(); });
    app.loop().run();
}

static uint64_t g_frameTime = 1'000'000'000;

// Avanza fotogramas para las animaciones de la ventana.
static void pumpFrames(Window& window, int count)
{
    for (int i = 0; i < count; ++i)
        TestInput::presentFrame(window, g_frameTime += 16'000'000);
}

// Deja que caduquen los avisos breves antes de una captura o de usar el panel.
static void waitForToasts(Application& app, Window& window)
{
    app.loop().startTimer(std::chrono::milliseconds(4100), false, [&app] { app.loop().quit(); });
    app.loop().run();
    pumpFrames(window, 40);
    settle(app);
    pumpFrames(window, 5);
}

int main(int argc, char** argv)
{
    i18n::init();
    const std::string directory = argc > 1 ? argv[1] : "capturas";
    std::filesystem::create_directories(directory);
    Application app(argc, argv, Application::Platform::Headless);
    views::registerGlyphs();

    core::SampleLibrary library;
    core::Player player(library, std::make_unique<core::SimulatedEngine>());
    FakeBackend backend;
    const cutefish::base::file::TemporaryDirectory temporary(std::filesystem::temp_directory_path().string(), "cutefish-music-");
    const std::string data = temporary.path();
    core::OnlineCovers covers(library, backend, data + "/caratulas");
    core::Downloads downloads(library, backend, data + "/descargas");
    cutefish::base::Settings preferencesFile(data + "/ajustes.ini");
    core::Preferences preferences(preferencesFile);
    core::Updater updater(version::kVersion);
    core::YouTubeAuth youtubeAuth(backend);
    views::MainWindow main(library, player, backend, covers, downloads, preferences, updater, youtubeAuth);
    Window& window = main.window();
    window.resize({1100, 700});
    main.show();
    window.grab();
    check(app.dockMenu() != nullptr, "el dock tiene menú");

    const auto capture = [&](const std::string& name) { window.grab().savePng(directory + "/" + name + ".png"); };
    const auto at = [&](const std::string& name, double fraction = 0.5) {
        View* view = find(window.contentView(), name);
        return view->mapToWindow({view->geometry().width * fraction, view->geometry().height / 2});
    };
    const auto click = [&](PointF point) {
        TestInput::click(window, point);
        window.grab();
    };
    const auto rowAt = [&](View* view, double offset, double x = 200) {
        auto* table = static_cast<views::TrackTable*>(view);
        return table->mapToWindow({x, table->topInset() + 28 + 4 + offset});
    };
    const auto cardAt = [&](View* view, double x = 90, double offset = 60) {
        auto* grid = static_cast<views::CoverGrid*>(view);
        return grid->mapToWindow({x, grid->topInset() + 12 + offset});
    };
    const auto hoverBar = [&] {
        View* bar = find(window.contentView(), "player-bar");
        TestInput::movePointer(window, bar->mapToWindow({bar->geometry().width / 2, bar->geometry().height / 2}));
        pumpFrames(window, 40);
    };

    // Reproducir desde la tabla.
    capture("1-inicio");
    check(!player.current(), "nada suena al abrir");

    // Barra lateral a todo lo alto y panel de reproducción flotante.
    View* sidebarView = find(window.contentView(), "sidebar");
    View* barView = find(window.contentView(), "player-bar");
    check(sidebarView != nullptr && barView != nullptr, "hay barra lateral y panel de reproducción");
    if (sidebarView && barView) {
        const RectF sidebarRect = sidebarView->geometry();
        const double sidebarBottom = sidebarView->mapToWindow({0, sidebarRect.height}).y;
        const PointF barTopLeft = barView->mapToWindow({0, 0});
        const PointF barBottomRight = barView->mapToWindow({barView->geometry().width, barView->geometry().height});
        check(std::abs(sidebarBottom - window.size().height) <= 2, "la barra lateral ocupa todo el alto");
        check(barTopLeft.x > sidebarView->mapToWindow({sidebarRect.width, 0}).x, "el panel flota sobre el contenido, no bajo la barra lateral");
        check(window.size().width - barBottomRight.x >= 8 && window.size().height - barBottomRight.y >= 8,
              "el panel deja margen a la derecha y abajo");
        check(barView->geometry().width < window.size().width - 1 && barTopLeft.x >= 8,
              "el panel no ocupa todo el ancho");
    }
    // En reposo solo se ve el área central; al pasar el puntero se despliega.
    if (barView) {
        const double collapsedWidth = barView->geometry().width;
        check(collapsedWidth < window.size().width * 0.6, "en reposo el panel solo muestra el área central");
        hoverBar();
        const double expandedWidth = barView->geometry().width;
        check(expandedWidth > collapsedWidth + 100, "al pasar el puntero el panel se despliega");
        check(expandedWidth <= window.size().width - 200 - 32 + 1, "y ocupa el ancho disponible del contenido");
        TestInput::movePointer(window, {600, 300});
        pumpFrames(window, 40);
        check(std::abs(barView->geometry().width - collapsedWidth) < 1.5, "al salir el puntero se recoge");
    }
    // El buscador vive en la barra lateral, con la píldora de Configuración.
    {
        View* sidebarView = find(window.contentView(), "sidebar");
        View* searchView = find(window.contentView(), "search");
        check(sidebarView != nullptr && searchView != nullptr && searchView->parent() == sidebarView,
              "el buscador está en la barra lateral");
        if (sidebarView && searchView) {
            const RectF searchRect = searchView->geometry();
            check(searchRect.height == views::SideBar::kSearchHeight &&
                      searchRect.x == views::SideBar::kSearchInset &&
                      searchRect.width == sidebarView->geometry().width - 2 * views::SideBar::kSearchInset,
                  "el buscador de la barra usa el estilo del de Configuración");
        }
    }
    {
        auto* addButton = dynamic_cast<HeaderButton*>(find(window.contentView(), "add"));
        auto* backButton = dynamic_cast<HeaderButton*>(find(window.contentView(), "back"));
        auto* closeButton = dynamic_cast<HeaderButton*>(find(window.contentView(), "close-lyrics"));
        check(addButton != nullptr && addButton->artwork() == "add" && backButton != nullptr &&
                  dynamic_cast<NavigationButtons*>(backButton->parent()) != nullptr && closeButton != nullptr,
              "los botones de cabecera usan HeaderButton y NavigationButtons del toolkit");
    }
    // El contenido se desenfoca al pasar bajo la barra superior.
    {
        auto* songsTable = static_cast<views::TrackTable*>(find(window.contentView(), "songs"));
        const Image rest = window.grab();
        const auto headerRange = [&](const Image& image) {
            int low = 255;
            int high = 0;
            for (int y = 2; y < 50; ++y) {
                for (int x = 500; x < 800; ++x) {
                    const int level = image.pixel(x, y).r;
                    low = std::min(low, level);
                    high = std::max(high, level);
                }
            }
            return std::pair {low, high};
        };
        const auto [restLow, restHigh] = headerRange(rest);
        TestInput::click(window, rowAt(find(window.contentView(), "songs"), 15));
        TestInput::typeKey(window, key::End);
        window.grab();
        const Image scrolled = window.grab();
        scrolled.savePng(directory + "/1b-canciones-desplazado.png");
        const auto [scrollLow, scrollHigh] = headerRange(scrolled);
        check(restHigh - restLow <= 1, "en reposo la barra superior es lisa");
        check(scrollLow <= restLow - 4 && scrollHigh - scrollLow >= 2 && scrollLow > 180,
              "al desplazar, lo que pasa bajo la barra se desenfoca");
        main.open({Section::Songs});
        window.grab();
    }
    const PointF table = rowAt(find(window.contentView(), "songs"), 30 * 2 + 15);
    click(table);
    click(table);
    check(player.current() && player.current()->id == 3, "doble clic reproduce la fila");
    TestInput::typeKey(window, key::Down);
    TestInput::typeKey(window, key::Return);
    check(player.current()->id == 4, "flecha e Intro reproducen la siguiente fila");

    // El panel inferior.
    hoverBar();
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
    player.play({10}, 0);
    player.seek(42);
    hoverBar();
    capture("2-canciones");
    TestInput::movePointer(window, {50, 300});
    pumpFrames(window, 40);
    window.grab().savePng(directory + "/50-panel-recogido.png");

    // Me gusta desde el panel y desde la fila de la canción, y la página Favoritos.
    {
        View* recentLabel = findByText(window.contentView(), i18n::tr("Añadidas hace poco"));
        View* favouritesLabel = findByText(window.contentView(), i18n::tr("Favoritos"));
        check(favouritesLabel != nullptr && recentLabel != nullptr &&
                  favouritesLabel->mapToWindow({0, 0}).y > recentLabel->mapToWindow({0, 0}).y,
              "la barra lateral tiene Favoritos debajo de Añadidas hace poco");
        if (favouritesLabel) {
            TestInput::click(window, favouritesLabel->mapToWindow({favouritesLabel->geometry().width / 2,
                                                                    favouritesLabel->geometry().height / 2}));
            window.grab();
            auto* favouritesTable = static_cast<views::TrackTable*>(find(window.contentView(), "songs"));
            check(main.destination().section == Section::Favourites && favouritesTable->isVisible() &&
                      favouritesTable->tracks().empty(),
                  "Favoritos se abre desde la barra lateral y empieza vacía");
        }
        main.open({Section::Songs});
        window.grab();
        auto* songsTable = static_cast<views::TrackTable*>(find(window.contentView(), "songs"));
        const core::TrackId playing = player.current()->id;
        hoverBar();
        auto* panelLike = dynamic_cast<views::LikeButton*>(find(window.contentView(), "player-like"));
        check(panelLike != nullptr && panelLike->track() == playing && panelLike->isVisible(),
              "el panel tiene corazón para la canción que suena");
        if (panelLike) {
            const PointF heart = panelLike->mapToWindow({panelLike->geometry().width / 2, panelLike->geometry().height / 2});
            TestInput::click(window, heart);
            window.grab();
            check(library.track(playing)->liked && panelLike->isLiked(), "se puede marcar con me gusta desde el panel");
            auto* sameRowLike = findLike(find(window.contentView(), "songs"), playing);
            check(sameRowLike != nullptr && sameRowLike->isLiked(), "la fila de esa canción refleja el me gusta");
            TestInput::click(window, heart);
            window.grab();
            check(!library.track(playing)->liked && !panelLike->isLiked(), "y desmarcar desde el panel");
        }
        const core::TrackId other = songsTable->tracks().at(1);
        auto* otherLike = findLike(find(window.contentView(), "songs"), other);
        auto* playingRowLike = findLike(find(window.contentView(), "songs"), playing);
        check(otherLike != nullptr && playingRowLike != nullptr, "cada fila tiene su corazón");
        if (otherLike && playingRowLike) {
            check(std::abs(otherLike->mapToWindow({0, 0}).x - playingRowLike->mapToWindow({0, 0}).x) < 1,
                  "el corazón ocupa el mismo sitio en todas las filas");
            TestInput::movePointer(window, {50, 300});
            window.grab();
            check(!otherLike->isVisible(), "el corazón de la fila se oculta sin el puntero encima");
            TestInput::movePointer(window, rowAt(find(window.contentView(), "songs"), 30.0 * 1 + 15, 100));
            window.grab();
            check(otherLike->isVisible(), "y aparece al pasar el puntero por la fila");
            TestInput::click(window, otherLike->mapToWindow({otherLike->geometry().width / 2, otherLike->geometry().height / 2}));
            window.grab();
            check(library.track(other)->liked && otherLike->isLiked(), "se marca desde la fila");
            window.grab().savePng(directory + "/49-canciones-like.png");
        }
        if (favouritesLabel) {
            TestInput::click(window, favouritesLabel->mapToWindow({favouritesLabel->geometry().width / 2,
                                                                    favouritesLabel->geometry().height / 2}));
            window.grab();
            auto* favouritesTable = static_cast<views::TrackTable*>(find(window.contentView(), "songs"));
            check(main.destination().section == Section::Favourites &&
                      favouritesTable->tracks() == std::vector<core::TrackId> {other},
                  "Favoritos muestra las canciones marcadas");
            window.grab().savePng(directory + "/47-favoritos.png");
            auto* favouriteLike = findLike(find(window.contentView(), "songs"), other);
            if (favouriteLike) {
                TestInput::movePointer(window, rowAt(find(window.contentView(), "songs"), 15, 100));
                window.grab();
                TestInput::click(window, favouriteLike->mapToWindow({favouriteLike->geometry().width / 2,
                                                                     favouriteLike->geometry().height / 2}));
                window.grab();
                check(!library.track(other)->liked && favouritesTable->tracks().empty(),
                      "quitar el me gusta la saca de Favoritos");
            }
        }
        main.open({Section::Songs});
        window.grab();
    }

    // Buscar.
    main.setSearch("deep house");
    capture("3-busqueda");
    check(core::filterTracks(library, library.allTracks(), "deep house").size() == 6,
          "busca sin distinguir mayúsculas");
    check(core::filterTracks(library, library.allTracks(), "boue").size() == 1, "ni acentos");
    main.setSearch("zzz");
    capture("4-sin-resultados");
    TestInput::typeKey(window, key::Escape);
    window.grab();

    // Las demás pantallas.
    main.open({Section::Albums});
    capture("5-albumes");
    click(find(window.contentView(), "albums")->mapToWindow({100, 100}));
    check(find(window.contentView(), "album")->isVisible(), "un clic abre el álbum");
    click(at("back"));
    check(find(window.contentView(), "albums")->isVisible(), "volver a los álbumes");
    {
        core::Album shown;
        for (const core::Album& candidate : core::groupAlbums(library, library.allTracks())) {
            if (candidate.title == "CHILD OF GOD II")
                shown = candidate;
        }
        if (!shown.title.empty()) {
            main.openAlbum(shown);
            window.grab();
            settle(app);
            settle(app);
            capture("6-album");
            click(at("back"));
            check(find(window.contentView(), "albums")->isVisible(), "volver a los álbumes");
        }
    }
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
        return rowAt(find(window.contentView(), "songs"), 30.0 * index + 15);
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
    waitForToasts(app, window);

    // Un álbum con imagen: sirve cualquiera, como la primera captura.
    main.open({Section::Albums});
    core::Album album = core::groupAlbums(library, library.allTracks()).front();
    album.cover = directory + "/1-inicio.png";
    main.openAlbum(album);
    window.grab();
    settle(app);
    settle(app);
    capture("18-caratula");
    {
        View* albumPage = find(window.contentView(), "album");
        auto* albumLike = dynamic_cast<views::LikeButton*>(find(albumPage, "album-like"));
        View* shuffleButton = find(albumPage, "album-shuffle");
        check(albumLike != nullptr && shuffleButton != nullptr &&
                  albumLike->geometry().x > shuffleButton->geometry().x,
              "el álbum tiene corazón después de Aleatorio");
        if (albumLike && player.current()) {
            const core::TrackId playing = player.current()->id;
            check(albumLike->track() == playing, "y marca la canción que suena");
            TestInput::click(window, albumLike->mapToWindow({albumLike->geometry().width / 2, albumLike->geometry().height / 2}));
            window.grab();
            check(library.track(playing)->liked && albumLike->isLiked(), "se marca desde el álbum");
            TestInput::click(window, albumLike->mapToWindow({albumLike->geometry().width / 2, albumLike->geometry().height / 2}));
            window.grab();
            check(!library.track(playing)->liked, "y se desmarca");
        }
    }
    main.open({Section::Songs});

    check(std::string(version::kName) == "Music" && std::string(version::kVersion) == "1.0.7" &&
              std::string(version::kAuthor) == "Nathaniel4JC",
          "nombre Music, versión 1.0.7 y autor Nathaniel4JC");
    main.showAbout();
    settle(app);
    Window* aboutWindow = nullptr;
    for (Window* candidate : app.windows())
        if (find(candidate->contentView(), "about"))
            aboutWindow = candidate;
    check(aboutWindow != nullptr, "se abre Acerca de");
    if (aboutWindow) {
        aboutWindow->grab().savePng(directory + "/19-acerca-de.png");
        TestInput::typeKey(*aboutWindow, key::Escape);
    }
    settle(app);
    aboutWindow = nullptr;
    for (Window* candidate : app.windows())
        if (find(candidate->contentView(), "about"))
            aboutWindow = candidate;
    check(aboutWindow == nullptr, "Escape cierra Acerca de");

    // El ecualizador: Ctrl+Mayús+E y menú Controles > Ecualizador, ventana
    // emergente de toolkit con nueve bandas, de 62 Hz a 16 kHz.
    auto equalizerWindow = [&]() -> Window* {
        for (Window* candidate : app.windows())
            if (find(candidate->contentView(), "equalizer"))
                return candidate;
        return nullptr;
    };
    TestInput::typeKey(window, key::letter('e'), ControlModifier | ShiftModifier);
    settle(app);
    Window* shortcutWindow = equalizerWindow();
    check(shortcutWindow != nullptr, "Ctrl+Mayús+E abre el ecualizador");
    if (shortcutWindow) {
        TestInput::typeKey(*shortcutWindow, key::letter('e'), ControlModifier | ShiftModifier);
        settle(app);
        check(equalizerWindow() == nullptr, "Ctrl+Mayús+E otra vez lo cierra");
        TestInput::typeKey(window, key::letter('e'), ControlModifier | ShiftModifier);
        settle(app);
        shortcutWindow = equalizerWindow();
        check(shortcutWindow != nullptr, "y vuelve a abrirlo");
        if (shortcutWindow) {
            TestInput::typeKey(*shortcutWindow, key::Escape);
            settle(app);
            check(equalizerWindow() == nullptr, "Escape también lo cierra");
        }
    }

    check(window.mainMenu() && window.mainMenu()->submenu(2), "existe el menú Controles");
    Menu* controls = window.mainMenu()->submenu(2);
    controls->popup(&window, {120, 40});
    settle(app);
    check(controls->isOpen() && controls->window(), "se abre el menú Controles");
    if (controls->window()) {
        controls->window()->grab();
        View* eqItem = findByText(controls->window()->contentView(), i18n::tr("Ecualizador"));
        check(eqItem != nullptr && eqItem->geometry().width > 0, "el menú Controles tiene la opción Ecualizador");
        // Play/Pause, Next, Previous, Shuffle, Repeat, Mute, Notify, Equalizer.
        for (int i = 0; i < 8; ++i)
            TestInput::typeKey(*controls->window(), key::Down);
        TestInput::typeKey(*controls->window(), key::Return);
    } else {
        check(false, "el menú Controles tiene la opción Ecualizador");
    }
    settle(app);
    Window* eqWindow = equalizerWindow();
    check(eqWindow != nullptr && eqWindow != &window, "abre el ecualizador como ventana emergente");
    if (eqWindow) {
        check(eqWindow->size().width > 0 && eqWindow->size().height > 0, "la ventana del ecualizador tiene tamaño");
        eqWindow->grab();
        bool allBands = true;
        bool inside = true;
        View* content = find(eqWindow->contentView(), "equalizer");
        for (size_t i = 0; i < core::Equalizer::kBands; ++i) {
            View* band = find(eqWindow->contentView(), "eq-band-" + std::to_string(i));
            allBands = allBands && band != nullptr;
            if (band && content) {
                const RectF g = band->geometry();
                inside = inside && g.y >= 0 && g.y + g.height <= content->geometry().height && g.width >= 36;
                if (i > 0) {
                    View* prev = find(eqWindow->contentView(), "eq-band-" + std::to_string(i - 1));
                    inside = inside && prev && g.x >= prev->geometry().x + prev->geometry().width;
                }
            }
        }
        check(allBands, "con sus nueve bandas");
        check(inside, "las nueve bandas caben en la ventana sin solaparse");

        // Presets en un desplegable arriba a la derecha.
        View* preset = find(eqWindow->contentView(), "eq-preset");
        auto* combo = dynamic_cast<ComboBox*>(preset);
        check(preset != nullptr && combo != nullptr, "tiene selector de presets");
        if (preset && combo && content) {
            const RectF presetRect = preset->geometry();
            check(presetRect.x > content->geometry().width / 2 &&
                      presetRect.x + presetRect.width >= content->geometry().width - 1 && presetRect.y <= 1,
                  "el selector de presets está arriba a la derecha");
            check(combo->currentText() == i18n::tr("Plano"), "empieza en Plano");
            TestInput::click(*eqWindow,
                             preset->mapToWindow({presetRect.width / 2, presetRect.height / 2}));
            settle(app);
            Window* presetMenu = nullptr;
            for (Window* candidate : app.windows())
                if (findByText(candidate->contentView(), i18n::tr("Graves")))
                    presetMenu = candidate;
            check(presetMenu != nullptr, "el desplegable abre la lista de presets");
            if (presetMenu) {
                presetMenu->grab();
                // El desplegable abre con el preset actual (Plano) resaltado.
                TestInput::typeKey(*presetMenu, key::Down);
                TestInput::typeKey(*presetMenu, key::Return);
                settle(app);
                const auto& presets = core::Equalizer::presets();
                const auto bass = std::find_if(presets.begin(), presets.end(),
                                               [](const core::EqualizerPreset& preset) {
                                                   return std::string_view(preset.name) == "Graves";
                                               });
                check(bass != presets.end() && player.equalizer().gains() == bass->gains,
                      "elegir Graves aplica el preset de graves");
                check(combo->currentText() == i18n::tr("Graves"), "y el selector muestra Graves");
            }
        }
        eqWindow->grab().savePng(directory + "/43-ecualizador.png");
        if (View* band = find(eqWindow->contentView(), "eq-band-0")) {
            TestInput::click(*eqWindow, band->mapToWindow({band->geometry().width / 2, 40}));
            const double clicked = player.equalizer().gain(0);
            check(clicked > 0, "subir una banda cambia su ganancia");
            TestInput::typeKey(*eqWindow, key::Down);
            check(std::abs(player.equalizer().gain(0) - (clicked - 1)) < 0.01, "la flecha Abajo resta 1 dB");
            TestInput::typeKey(*eqWindow, key::Up);
            TestInput::typeKey(*eqWindow, key::letter('0'));
            check(player.equalizer().gain(0) == 0, "la tecla 0 centra la banda");
            if (combo)
                check(combo->currentText() == i18n::tr("Personalizado"), "al mover una banda pasa a Personalizado");
        }
        if (View* band = find(eqWindow->contentView(), "eq-band-8")) {
            TestInput::click(*eqWindow, band->mapToWindow({band->geometry().width / 2, band->geometry().height - 30}));
            check(player.equalizer().gain(8) < 0, "bajar la última la resta");
        }
        eqWindow->grab().savePng(directory + "/44-ecualizador-ajustado.png");
        if (View* reset = find(eqWindow->contentView(), "eq-reset")) {
            clickIn(*eqWindow, reset);
            check(!player.equalizer().active(), "Restablecer deja las bandas planas");
            if (combo)
                check(combo->currentText() == i18n::tr("Plano"), "y el selector vuelve a Plano");
        }

        // Guardar un preset propio desde el panel y recuperarlo del desplegable.
        if (View* band0 = find(eqWindow->contentView(), "eq-band-0"))
            TestInput::click(*eqWindow, band0->mapToWindow({band0->geometry().width / 2, 40}));
        if (View* band8 = find(eqWindow->contentView(), "eq-band-8"))
            TestInput::click(*eqWindow, band8->mapToWindow({band8->geometry().width / 2, band8->geometry().height - 30}));
        const auto customGains = player.equalizer().gains();
        check(customGains[0] > 0 && customGains[8] < 0, "prepara unas bandas propias");
        View* savePreset = find(eqWindow->contentView(), "eq-save");
        check(savePreset != nullptr, "el ecualizador permite guardar un preset");
        if (savePreset) {
            const double normalHeight = eqWindow->size().height;
            clickIn(*eqWindow, savePreset);
            eqWindow->grab();
            View* nameField = find(eqWindow->contentView(), "eq-preset-name");
            check(nameField != nullptr && nameField->isVisible(), "pide un nombre dentro del panel");
            check(eqWindow->size().height > normalHeight, "el panel crece para pedir el nombre");
            TestInput::typeText(*eqWindow, "Mi preset");
            eqWindow->grab().savePng(directory + "/48-ecualizador-guardar.png");
            TestInput::typeKey(*eqWindow, key::Return);
            eqWindow->grab();
            check(main.equalizerPresets.size() == 1 && main.equalizerPresets[0].name == "Mi preset" &&
                      main.equalizerPresets[0].custom && main.equalizerPresets[0].gains == customGains,
                  "guarda el preset propio con sus bandas");
            if (combo)
                check(combo->currentText() == "Mi preset", "y lo elige en el desplegable");
            if (nameField)
                check(!nameField->isVisible(), "el campo se cierra tras guardar");
            if (View* band0 = find(eqWindow->contentView(), "eq-band-0")) {
                TestInput::click(*eqWindow, band0->mapToWindow({band0->geometry().width / 2, band0->geometry().height - 30}));
                TestInput::typeKey(*eqWindow, key::letter('0'));
            }
            check(player.equalizer().gains() != customGains, "al mover una banda deja de coincidir");
            View* presetCombo = find(eqWindow->contentView(), "eq-preset");
            if (presetCombo) {
                TestInput::click(*eqWindow,
                                 presetCombo->mapToWindow({presetCombo->geometry().width / 2, presetCombo->geometry().height / 2}));
                settle(app);
                Window* presetMenu = nullptr;
                for (Window* candidate : app.windows())
                    if (findByText(candidate->contentView(), "Mi preset"))
                        presetMenu = candidate;
                check(presetMenu != nullptr, "el desplegable incluye el preset propio");
                if (presetMenu) {
                    presetMenu->grab();
                    TestInput::typeKey(*presetMenu, key::End);
                    TestInput::typeKey(*presetMenu, key::Up);
                    TestInput::typeKey(*presetMenu, key::Return);
                    settle(app);
                }
            }
            check(player.equalizer().gains() == customGains, "elegirlo recupera sus bandas");
        }
        if (View* close = find(eqWindow->contentView(), "eq-close"))
            clickIn(*eqWindow, close);
        settle(app);
        check(equalizerWindow() == nullptr, "Cerrar cierra el ecualizador");
        main.showEqualizer();
        settle(app);
        eqWindow = equalizerWindow();
        check(eqWindow != nullptr, "se vuelve a abrir el ecualizador");
        if (eqWindow) {
            if (auto* reopened = dynamic_cast<ComboBox*>(find(eqWindow->contentView(), "eq-preset")))
                check(std::find(reopened->items().begin(), reopened->items().end(), "Mi preset") != reopened->items().end(),
                      "el preset propio sigue en el desplegable al reabrir");
            TestInput::typeKey(*eqWindow, key::Escape);
            settle(app);
            check(equalizerWindow() == nullptr, "Escape cierra el ecualizador");
        }
    }

    // Con compositor que dibuja cristal, el ecualizador pide el mismo
    // desenfoque que los diálogos del toolkit y deja el fondo transparente.
    TestInput::setGlassAvailable(true);
    main.showEqualizer();
    settle(app);
    Window* glassWindow = equalizerWindow();
    check(glassWindow != nullptr, "el ecualizador abre con cristal del compositor");
    if (glassWindow) {
        const Image glassImage = glassWindow->grab();
        const auto glass = TestInput::backgroundGlass(*glassWindow);
        check(glass.has_value() && std::abs(glass->tintAlpha - 0.8) < 0.01,
              "pide el cristal de los diálogos con su tinte");
        check(glassImage.pixel(4, 4).a < 255, "el fondo deja pasar el desenfoque del compositor");
        glassWindow->grab().savePng(directory + "/46-ecualizador-cristal.png");
        TestInput::typeKey(*glassWindow, key::Escape);
        settle(app);
    }
    // Con «Reducir transparencia» en Apariencia, nada pide cristal ni
    // desenfoque: el fondo es opaco. Se puede cambiar con el panel abierto.
    views::setReduceTransparency(true);
    main.showEqualizer();
    settle(app);
    Window* flatWindow = equalizerWindow();
    check(flatWindow != nullptr, "el ecualizador abre con la transparencia reducida");
    if (flatWindow) {
        const Image flatImage = flatWindow->grab();
        check(!TestInput::backgroundGlass(*flatWindow).has_value(), "no pide cristal al compositor");
        check(flatImage.pixel(4, 4).a == 255, "y el fondo es opaco");
        views::setReduceTransparency(false);
        flatWindow->grab();
        settle(app);
        check(TestInput::backgroundGlass(*flatWindow).has_value(), "al quitar la reducción vuelve el cristal");
        views::setReduceTransparency(true);
        flatWindow->grab();
        settle(app);
        check(!TestInput::backgroundGlass(*flatWindow).has_value(), "y al activarla vuelve el fondo opaco");
        TestInput::typeKey(*flatWindow, key::Escape);
        settle(app);
        check(equalizerWindow() == nullptr, "Escape cierra el ecualizador reducido");
    }
    views::setReduceTransparency(false);
    TestInput::setGlassAvailable(false);
    // Cierra el menú si la prueba no llegó a elegir la opción.
    if (controls->isOpen())
        controls->close();
    settle(app);

    // Fundido cruzado en Controles, debajo del Ecualizador y con submenú.
    {
        controls->popup(&window, {120, 40});
        settle(app);
        check(controls->isOpen() && controls->window(), "se abre Controles para el fundido cruzado");
        if (controls->window()) {
            View* eqItem = findByText(controls->window()->contentView(), i18n::tr("Ecualizador"));
            View* crossItem = findByText(controls->window()->contentView(), i18n::tr("Fundido cruzado"));
            check(eqItem && crossItem && controls->submenu(9) == nullptr && controls->submenu(10) != nullptr,
                  "Fundido cruzado está debajo de Ecualizador");
            for (int i = 0; i < 9; ++i)
                TestInput::typeKey(*controls->window(), key::Down);
            TestInput::typeKey(*controls->window(), key::Right);
            settle(app);
            Window* submenu = &top();
            check(submenu != controls->window() && submenu != &window &&
                      findByText(submenu->contentView(), std::string("2 ") + i18n::tr("segundos")) != nullptr,
                  "al pasar por Fundido cruzado se abre el submenú");
            if (submenu != controls->window() && submenu != &window) {
                // El submenú abre en Desactivado; dos abajo elige 2 segundos.
                for (int i = 0; i < 2; ++i)
                    TestInput::typeKey(*submenu, key::Down);
                TestInput::typeKey(*submenu, key::Return);
            }
        }
        settle(app);
        if (controls->isOpen())
            controls->close();
        settle(app);
        check(player.crossfadeSeconds() == 2, "elegir 2 segundos activa el fundido cruzado");
        player.setCrossfadeSeconds(9);
        check(player.crossfadeSeconds() == 5, "el fundido cruzado admite de 0 a 5 segundos");
        player.setCrossfadeSeconds(2);
    }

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
    const PointF first = online->mapToWindow({100, online->topInset() + 28 + 4 + 15});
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
        View* searchView = find(window.contentView(), "search");
        check(searchView && list->geometry().x == searchView->geometry().x &&
                  list->geometry().y > searchView->geometry().y + searchView->geometry().height,
              "las sugerencias salen bajo el buscador de la barra lateral");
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
        View* bar = find(window.contentView(), "player-bar");
        const double songsBarCenter = bar->mapToWindow({bar->geometry().width / 2, 0}).x;
        player.play({3, 4}, 0);
        const double coverRadius = [&] {
            auto* panelCover = dynamic_cast<views::CoverView*>(find(window.contentView(), "player-cover"));
            return panelCover ? panelCover->radius() : 0.0;
        }();
        check(std::abs(coverRadius - 10.0) < 0.01, "la carátula del panel tiene el radio concéntrico con la placa");
        click(at("cover"));
        check(page->isVisible() && backend.lyrics.size() == 1, "la carátula del panel abre la letra y la pide");
        View* flying = find(page, "lyrics-cover");
        pumpFrames(window, 5);
        const double flyingWidth = flying ? flying->geometry().width : 0;
        check(flyingWidth > 50 && flyingWidth < 200, "la carátula crece desde el panel al abrir la letra");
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
        pumpFrames(window, 60);
        capture("33-letra");
        check(flying && flying->geometry().width > 150, "la carátula termina en su sitio de la letra");
        check(std::abs(bar->mapToWindow({bar->geometry().width / 2, 0}).x - window.size().width / 2.0) < 1.5,
              "el panel queda centrado en la ventana en la letra");
        auto* lyricsLike = dynamic_cast<views::LikeButton*>(find(page, "lyrics-like"));
        check(lyricsLike != nullptr && lyricsLike->track() == player.current()->id,
              "la letra tiene corazón para la canción");
        if (lyricsLike) {
            TestInput::click(window, lyricsLike->mapToWindow({18, 18}));
            window.grab();
            check(library.track(3)->liked && lyricsLike->isLiked(), "se marca desde la letra");
            TestInput::click(window, lyricsLike->mapToWindow({18, 18}));
            window.grab();
            check(!library.track(3)->liked && !lyricsLike->isLiked(), "y se desmarca");
        }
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
        pumpFrames(window, 90);
        check(std::abs(top(4) - place) < 2 && views[4]->opacity() == 1, "avanza con la música");
        click(views[6]->mapToWindow({30, 10}));
        check(std::abs(player.position() - 60) < 0.5, "pulsar una línea salta a ella");
        pumpFrames(window, 90);
        ScrollEvent wheel;
        wheel.value120Y = -240;
        wheel.deltaY = -120;
        const double before = top(6);
        TestInput::scroll(window, text->mapToWindow({50, 200}), wheel);
        pumpFrames(window, 40);
        check(top(6) > before + 20, "la rueda la mueve");
        capture("34-letra-a-mano");
        player.seek(14);
        hoverBar();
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
        pumpFrames(window, 50);
        check(!page->isVisible() && find(window.contentView(), "search")->parent()->isVisible(), "el botón la cierra");
        check(std::abs(bar->mapToWindow({bar->geometry().width / 2, 0}).x - songsBarCenter) < 1.5,
              "al cerrar la letra el panel vuelve a su sitio");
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
        pumpFrames(window, 40);
        check(!page->isVisible(), "Escape la cierra");
        TestInput::typeKey(window, key::letter('l'), ControlModifier);
        check(backend.lyrics.size() == 3, "y ya no se vuelve a pedir");
        pumpFrames(window, 40);
        main.open({Section::Albums});
        pumpFrames(window, 40);
        check(!page->isVisible(), "abrir otra sección la cierra");
    }

    // Artistas, álbumes y playlists de YouTube.
    {
        const auto json = [](const std::string& text) { return *cutefish::base::json::Value::parse(text); };
        const auto song = [](const std::string& id, const std::string& title) {
            return R"({"id":")" + id + R"(","title":")" + title
                   + R"(","artists":[{"name":"Soda Stereo","id":"UCsoda"}],"album":{"name":"Signos"},"duration":200})";
        };
        const auto card = [](const std::string& kind, const std::string& id, const std::string& title) {
            return R"({"kind":")" + kind + R"(","id":")" + id + R"(","title":")" + title + R"(","subtitle":"Texto"})";
        };
        const auto tracksOf = [&](const char* name) {
            return static_cast<views::TrackTable*>(find(window.contentView(), name))->tracks();
        };
        const auto videos = [&](const std::vector<core::TrackId>& ids) {
            std::string all;
            for (core::TrackId track : ids)
                all += library.track(track)->videoId + " ";
            return all;
        };
        const auto visible = [&](const char* name) { return find(window.contentView(), name)->isVisible(); };
        player.setShuffle(false);
        while (player.repeat() != core::Repeat::Off)
            player.cycleRepeat();
        backend.catalog.clear();

        // Una canción de la búsqueda sigue solo con su artista.
        main.open({Section::Online});
        main.setSearch("soda");
        backend.answers.back()(json(R"({"tracks":[)" + song("s1", "Signos") + "," + song("s2", "Prófugos") + "]}"), {});
        window.grab();
        const PointF firstResult = online->mapToWindow({200, online->topInset() + 28 + 4 + 22});
        click(firstResult);
        click(firstResult);
        check(player.current()->videoId == "s1" && backend.catalog.size() == 1 && backend.catalog[0].method == "artistSongs"
                      && backend.catalog[0].params["id"].toString() == "UCsoda",
              "una de la búsqueda suena y pide las de su artista");
        backend.catalog[0].answer(json(R"({"tracks":[)" + song("x", "SIGNOS") + "," + song("s1", "Signos") + "," + song("s3", "Final caja negra")
                                       + "," + song("s4", "El rito") + "]}"), {});
        player.next();
        check(player.current()->videoId == "s3", "sigue con el artista, sin repetirla ni pasar a los resultados");
        player.next();
        player.next();
        check(player.current()->videoId == "s4" && !player.isPlaying(), "y termina con él");
        click(firstResult);
        click(firstResult);
        player.play({1, 2}, 0);
        backend.catalog.back().answer(json(R"({"tracks":[)" + song("s3", "Final caja negra") + "]}"), {});
        player.next();
        player.next();
        check(player.current()->id == 2, "si mientras tanto se puso otra cosa, no se le añaden");

        // Los filtros.
        const size_t asked = backend.queries.size();
        click(at("online-filters", 0.375));
        check(backend.queries.size() == asked + 1 && backend.queries.back() == "soda" && backend.kinds.back() == "album",
              "el filtro de álbumes busca álbumes");
        backend.answers.back()(json(R"({"cards":[)" + card("album", "MPREb_1", "Signos") + "," + card("album", "MPREb_2", "Doble vida") + "]}"), {});
        capture("37-filtro-albumes");
        check(visible("online-cards") && !visible("online-songs"), "y los muestra en cuadrícula");
        click(at("online-filters", 0.625));
        check(backend.kinds.back() == "artist", "el de artistas");
        backend.answers.back()(json(R"({"cards":[)" + card("artist", "UCsoda", "Soda Stereo") + "]}"), {});
        click(at("online-filters", 0.875));
        check(backend.kinds.back() == "playlist", "el de playlists");
        backend.answers.back()({}, "Sin conexión a internet");
        capture("38-filtro-error");
        click(at("online-filters", 0.125));
        check(visible("online-songs") && backend.queries.size() == asked + 3, "volver a las canciones no busca otra vez");
        click(at("online-filters", 0.875));
        check(backend.queries.size() == asked + 4, "uno que falló se reintenta");
        backend.answers.back()(json(R"({"cards":[)" + card("playlist", "VL1", "Lo mejor") + "]}"), {});

        // El canal.
        click(at("online-filters", 0.625));
        backend.catalog.clear();
        click(cardAt(find(window.contentView(), "online-cards")));
        check(visible("artist") && backend.catalog.size() == 1 && backend.catalog[0].method == "artist", "un clic en el artista abre su canal");
        capture("39-artista-cargando");
        backend.catalog[0].answer(json(R"({"id":"UCsoda","name":"Soda Stereo","subscribers":"3 M","tracks":[)" + song("s1", "Signos")
                                       + R"(],"albums":[)" + card("album", "MPREb_1", "Signos") + R"(],"playlists":[)"
                                       + card("playlist", "VL1", "Lo mejor") + R"(],"similar":[)" + card("artist", "UCotro", "Virus") + "]}"), {});
        check(videos(tracksOf("artist-songs")) == "s1 " && backend.catalog.size() == 2, "enseña las más escuchadas y pide las demás");
        backend.catalog[1].answer(json(R"({"tracks":[)" + song("s1", "Signos") + "," + song("s4", "El rito") + "]}"), {});
        capture("40-artista");
        check(videos(tracksOf("artist-songs")) == "s1 s4 ", "que llegan después");
        click(at("artist-play"));
        player.next();
        check(player.current()->videoId == "s4", "Reproducir pone sus temas");
        click(at("artist-filters", 0.375));
        check(visible("artist-cards"), "también se filtra por álbumes");
        capture("41-artista-albumes");
        click(cardAt(find(window.contentView(), "artist-cards")));
        check(visible("collection") && backend.catalog.back().method == "collection" && backend.catalog.back().params["id"].toString() == "MPREb_1"
                      && backend.catalog.back().params["kind"].toString() == "album",
              "y se abre uno");
        backend.catalog.back().answer(json(R"({"title":"Signos","subtitle":"Álbum • 1986","artists":[{"name":"Soda Stereo","id":"UCsoda"}],"tracks":[)"
                                           + song("s1", "Signos") + "," + song("s2", "Prófugos") + "]}"), {});
        capture("42-album-youtube");
        check(videos(tracksOf("collection-songs")) == "s1 s2 ", "con sus canciones");
        click(at("back"));
        check(visible("artist") && visible("artist-cards"), "volver regresa al canal, en el mismo filtro");
        click(at("artist-filters", 0.875));
        click(cardAt(find(window.contentView(), "artist-cards")));
        check(backend.catalog.back().params["id"].toString() == "UCotro", "un artista parecido abre el suyo");
        const FakeBackend::Call late = backend.catalog.back();
        TestInput::typeKey(window, key::Escape);
        TestInput::typeKey(window, key::Escape);
        window.grab();
        check(visible("online-cards") && find(window.contentView(), "search")->isVisible(), "Escape vuelve hasta la búsqueda");
        late.answer(json(R"({"id":"UCotro","name":"Virus","tracks":[]})"), {});
        check(!visible("artist"), "lo que llega de una página cerrada no la abre");

        // Desde la música del disco, por el nombre.
        main.open({Section::Albums});
        main.openAlbum(core::groupAlbums(library, library.allTracks()).front());
        window.grab();
        View* localAlbum = find(window.contentView(), "album");
        click(find(localAlbum, "album-artist")->mapToWindow({10, 8}));
        check(visible("artist") && backend.catalog.back().params["id"].toString().empty()
                      && !backend.catalog.back().params["name"].toString().empty(),
              "el artista de un álbum del disco también se abre");
        backend.catalog.back().answer({}, "No se encontró en YouTube");
        capture("43-artista-error");
        click(at("back"));
        check(localAlbum->isVisible(), "y se vuelve al álbum");
        main.open({Section::Songs});
        window.grab();
        main.openCard({core::Card::Kind::Artist, "UCsoda", "Soda Stereo", {}, {}});
        main.open({Section::Songs});
        window.grab();
        check(!visible("artist") && visible("songs"), "la barra lateral sale del canal");
        main.open({Section::Online});
        click(at("online-filters", 0.125));
        main.open({Section::Songs});

        // Con el modo aleatorio, lo añadido también suena y al quitarlo hay orden.
        player.play({1, 2}, 0);
        player.setShuffle(true);
        player.append({2, 3, 4});
        player.setShuffle(false);
        std::vector<int> order;
        for (int i = 0; i < 4; ++i, player.next())
            order.push_back(player.current()->id);
        check(order == std::vector {1, 2, 3, 4}, "añadir a la cola respeta el orden y no repite");
        player.setRepeat(core::Repeat::All);
    }

    // Una biblioteca vacía.
    {
        core::SampleLibrary none(false);
        core::Player silent(none, std::make_unique<core::SimulatedEngine>());
        core::OnlineCovers noCovers(none, backend, data + "/caratulas");
        core::Downloads noDownloads(none, backend, data + "/descargas");
        views::MainWindow second(none, silent, backend, noCovers, noDownloads, preferences, updater, youtubeAuth);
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
        // Aquí ningún aviso tapa el panel.
        backend.answers.back()(*cutefish::base::json::Value::parse(
                R"({"tracks":[{"id":"e","title":"Eres","artists":[{"name":"Café Tacvba","id":"UCcafe"}],"duration":269}]})"), {});
        silent.play({-1}, 0);
        second.window().grab();
        View* link = find(second.window().contentView(), "player-artist");
        TestInput::click(second.window(), link->mapToWindow({20, 8}));
        check(find(second.window().contentView(), "artist")->isVisible() && backend.catalog.back().params["id"].toString() == "UCcafe",
              "el nombre en el panel de abajo lleva al artista");
        backend.catalog.back().answer(*cutefish::base::json::Value::parse(
                R"({"id":"UCcafe","name":"Café Tacvba","tracks":[{"id":"e","title":"Eres","artists":[{"name":"Café Tacvba","id":"UCcafe"}]}]})"), {});
        check(none.track(-1)->duration == 269, "una página sin duraciones no borra las que ya se sabían");
    }

    // Guardar y descargar de YouTube, con la biblioteca de verdad.
    {
        core::LocalLibrary real(data + "/biblioteca.db", data + "/locales");
        core::OnlineCovers images(real, backend, data + "/caratulas");
        core::Downloads files(real, backend, data + "/descargas");
        files.start();
        core::Player silent(real, std::make_unique<core::SimulatedEngine>());
        views::MainWindow third(real, silent, backend, images, files, preferences, updater, youtubeAuth);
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
        const PointF row = list->mapToWindow({400, list->topInset() + 28 + 4 + 22});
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

    // El panel de la barra superior y el menú del dock.
    {
        player.play({1, 2, 3}, 0);
        Window popup;
        popup.resize(views::NowPlayingPanel::kSize);
        auto content = std::make_unique<views::NowPlayingPanel>(player);
        popup.setContentView(std::move(content));
        popup.show();
        popup.grab().savePng(directory + "/40-panel-barra.png");
        View* cover = find(popup.contentView(), "panel-cover");
        View* play = find(popup.contentView(), "panel-play");
        check(cover != nullptr && play != nullptr && cover->geometry().x < play->geometry().x &&
                  cover->geometry().y <= play->geometry().y,
              "el panel de la barra pone la carátula a la izquierda y los controles a la derecha");
        check(find(popup.contentView(), "panel-lyrics") == nullptr && find(popup.contentView(), "panel-open") == nullptr,
              "el panel de la barra ya no tiene los botones de letra ni de abrir Music");
        const auto press = [&](const std::string& name) {
            View* view = find(popup.contentView(), name);
            TestInput::click(popup, view->mapToWindow({view->geometry().width / 2, view->geometry().height / 2}));
            popup.grab();
        };
        press("panel-play");
        check(!player.isPlaying(), "el panel de la barra pausa");
        press("panel-play");
        press("panel-next");
        check(player.isPlaying() && player.current()->id != 1, "reanuda y pasa a la siguiente");
        press("panel-previous");
        check(player.current()->id == 1, "y vuelve a la anterior");
        press("panel-seek");
        check(player.position() > 1, "su línea de tiempo salta");

        // El mini reproductor y el menú contextual son excluyentes.
        {
            views::NowPlayingItem item(player);
            settle(app);
            Window* itemWindow = nullptr;
            for (Window* candidate : app.windows())
                if (find(candidate->contentView(), "now-playing"))
                    itemWindow = candidate;
            check(itemWindow != nullptr, "hay elemento en la barra superior");
            const auto panels = [&] {
                int count = 0;
                for (Window* candidate : app.windows())
                    if (find(candidate->contentView(), "panel-cover"))
                        ++count;
                return count;
            };
            const auto menus = [&] {
                int count = 0;
                for (Window* candidate : app.windows())
                    if (candidate != itemWindow && findByText(candidate->contentView(), i18n::tr("Salir")))
                        ++count;
                return count;
            };
            const int basePanels = panels();
            const int baseMenus = menus();
            if (itemWindow) {
                View* label = find(itemWindow->contentView(), "now-playing");
                const PointF center = label->mapToWindow({label->geometry().width / 2, label->geometry().height / 2});
                itemWindow->grab();
                TestInput::click(*itemWindow, center);
                itemWindow->grab();
                check(panels() == basePanels + 1 && menus() == baseMenus,
                      "clic izquierdo abre solo el mini reproductor");
                TestInput::click(*itemWindow, center, MouseButton::Right);
                itemWindow->grab();
                check(panels() == basePanels && menus() == baseMenus + 1,
                      "clic derecho cierra el panel y abre solo el menú");
                TestInput::click(*itemWindow, center);
                settle(app);
                itemWindow->grab();
                check(panels() == basePanels + 1 && menus() == baseMenus,
                      "clic izquierdo con el menú abierto deja solo el panel");
                TestInput::click(*itemWindow, center);
                settle(app);
                itemWindow->grab();
                check(panels() == basePanels && menus() == baseMenus,
                      "otro clic izquierdo cierra el panel");
            }
        }

        Window bar;
        bar.resize({200, 28});
        auto label = std::make_unique<views::NowPlayingLabel>();
        label->set("Un título demasiado largo para caber en la barra superior", true);
        check(label->preferredWidth() <= 200, "el título largo se corta en la barra");
        bar.setContentView(std::move(label));
        bar.show();
        bar.grab().savePng(directory + "/41-barra.png");

        views::PlayerMenu dock(player);
        dock.menu().popup(&window, {300, 200});
        top().grab().savePng(directory + "/42-menu-dock.png");
        TestInput::typeKey(top(), key::Down);
        TestInput::typeKey(top(), key::Return);
        settle(app);
        check(!player.isPlaying(), "la primera opción del menú del dock pausa");
    }

    // Ajustes: se abre con Ctrl+, y cada opción cambia su preferencia.
    auto settingsWindow = [&]() -> Window* {
        for (Window* candidate : app.windows())
            if (find(candidate->contentView(), "settings"))
                return candidate;
        return nullptr;
    };
    TestInput::typeKey(window, key::letter(','), ControlModifier);
    settle(app);
    Window* settingsWin = settingsWindow();
    check(settingsWin != nullptr, "Ctrl+, abre Ajustes");
    if (settingsWin) {
        settingsWin->grab();
        const auto toggled = [&](const char* name) {
            View* view = find(settingsWin->contentView(), name);
            check(view != nullptr, "Ajustes tiene el control");
            if (view)
                TestInput::click(*settingsWin, view->mapToWindow({view->geometry().width / 2, view->geometry().height / 2}));
            settle(app);
        };
        check(preferences.gapless() && !preferences.monoAudio() && !preferences.normalizeVolume(),
              "Ajustes empieza con los valores de fábrica");
        toggled("settings-mono");
        check(preferences.monoAudio(), "Audio mono se enciende desde Ajustes");
        toggled("settings-gapless");
        check(!preferences.gapless(), "Reproducción sin cortes se apaga desde Ajustes");
        toggled("settings-normalize");
        check(preferences.normalizeVolume(), "Normalizar el volumen se enciende desde Ajustes");
        // El menú Controles ya pudo encenderlo antes: se pulsa y cambia.
        const bool crossfadeBefore = preferences.crossfade();
        toggled("settings-crossfade");
        check(preferences.crossfade() != crossfadeBefore
                      && (!preferences.crossfade()
                          || preferences.effectiveCrossfadeSeconds() == preferences.crossfadeSeconds()),
              "Fundido cruzado se enciende o apaga desde Ajustes");
        if (!preferences.crossfade())
            toggled("settings-crossfade");
        check(preferences.crossfade() && preferences.effectiveCrossfadeSeconds() >= 1
                      && preferences.effectiveCrossfadeSeconds() <= 5,
              "Fundido cruzado encendido aplica sus segundos");
        if (auto* slider = dynamic_cast<Slider*>(find(settingsWin->contentView(), "settings-crossfade-seconds"))) {
            slider->setValue(2);
            if (slider->onMoved)
                slider->onMoved(2);
            settle(app);
            check(preferences.effectiveCrossfadeSeconds() == 2, "el deslizador ajusta los segundos de fundido");
        }
        if (auto* policy = dynamic_cast<ComboBox*>(find(settingsWin->contentView(), "settings-update-policy"))) {
            policy->setCurrentIndex(1);
            if (policy->onActivated)
                policy->onActivated(1);
            settle(app);
            check(preferences.updatePolicy() == core::UpdatePolicy::Automatic,
                  "la política de actualizaciones se elige en el desplegable");
            policy->setCurrentIndex(0);
            if (policy->onActivated)
                policy->onActivated(0);
        }
        toggled("settings-menubar-player");
        check(!preferences.menubarPlayer(), "el reproductor de la barra superior se apaga desde Ajustes");
        toggled("settings-youtube");
        check(!preferences.youtubeMusic(), "YouTube Music se apaga desde Ajustes");
        toggled("settings-youtube");
        settingsWin->grab().savePng(directory + "/51-ajustes.png");
        TestInput::typeKey(*settingsWin, key::Escape);
        settle(app);
        check(settingsWindow() == nullptr, "Escape cierra Ajustes");
    }
    main.setYouTubeEnabled(false);
    if (View* online = find(window.contentView(), "online"))
        check(!online->isVisible(), "con YouTube Music apagado desaparece su sección");
    main.setYouTubeEnabled(true);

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
