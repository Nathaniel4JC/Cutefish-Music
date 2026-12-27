#include "views/mainwindow.h"

#include "core/backend.h"
#include "core/onlinecovers.h"
#include "core/player.h"
#include "version.h"
#include "views/aboutdialog.h"
#include "views/albumpage.h"
#include "views/browserpage.h"
#include "views/lyricspage.h"
#include "views/namedialog.h"
#include "views/playerbar.h"
#include "views/suggestionlist.h"
#include "views/tracktable.h"

#include "base/paths.h"
#include "base/url.h"
#include "ui/application.h"
#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/dialog_window.h"
#include "ui/file_chooser.h"
#include "ui/file_drop_area.h"
#include "ui/keys.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/sidebar_divider.h"
#include "ui/theme.h"
#include "ui/toast.h"
#include "ui/window_header.h"

#include <algorithm>
#include <chrono>
#include <cmath>

using namespace cutefish::ui;

namespace views {

static constexpr double kHeaderHeight = 52;
// El de YouTube es más ancho: las sugerencias son largas.
static constexpr double kOnlineSearchWidth = 300;
static constexpr double kMinimumContentWidth = 560;
static constexpr std::chrono::milliseconds kSuggestDelay {150};
static constexpr std::chrono::milliseconds kCoverDelay {100};

// El encabezado sobre el contenido: volver, título, resumen y búsqueda.
class HeaderRow : public View
{
public:
    HeaderRow()
        : back(addChild<IconButton>("back", 30, 18))
        , title(addLabel(this, 16, 600))
        , summary(addLabel(this, 12))
        , add(addChild<IconButton>("add", 30, 18))
        , search(addChild<SuggestingField>("Buscar"))
    {
        add->setName("add");
        add->setToolTip("Añadir música");
        back->setName("back");
        back->setToolTip("Volver");
        back->setVisible(false);
        summary->setColor(textAlpha(0.55));
        search->setName("search");
        search->setFill(textAlpha(0.06));
    }

    double sidebarWidth = 0;
    IconButton* back;
    Label* title;
    Label* summary;
    IconButton* add;
    SuggestingField* search;
    double searchWidth = 200;

protected:
    void layout() override
    {
        const double height = geometry().height;
        double x = sidebarWidth + 20;
        if (back->isVisible()) {
            back->setGeometry({sidebarWidth + 10, rounding::centeredStart(height, 30), 30, 30});
            x = sidebarWidth + 48;
        }
        double right = geometry().width - 16;
        if (search->isVisible()) {
            const double own = std::ceil(search->sizeHint().height);
            search->setGeometry({right - searchWidth, rounding::centeredStart(height, own), searchWidth, own});
            right -= searchWidth + 8;
        }
        add->setGeometry({right - 30, rounding::centeredStart(height, 30), 30, 30});
        right -= 42;
        const double titleWidth = std::min(std::ceil(title->sizeHint().width), std::max(0.0, right - x));
        placeLabel(title, x, 0, titleWidth, height);
        placeLabel(summary, x + titleWidth + 12, 1, right - x - titleWidth - 12, height);
    }
};

// Cierra la letra, sobre su fondo oscuro.
class CloseLyricsButton : public Clickable
{
public:
    CloseLyricsButton()
        : m_icon(addChild<Icon>("rp-down", 18))
    {
        setName("close-lyrics");
        setToolTip("Ocultar la letra");
        m_icon->setColor(ColorRecipe(Color {255, 255, 255, 255}));
    }

protected:
    void layout() override
    {
        const double place = rounding::centeredStart(geometry().width, 18);
        m_icon->setGeometry({place, place, 18, 18});
    }

    void paint(Painter& painter) override
    {
        painter.fillEllipse(localRect(), Color {255, 255, 255, uint8_t(m_pressed ? 80 : m_hovered ? 60 : 36)});
    }

private:
    Icon* m_icon;
};

// El encabezado de las páginas o, con la letra abierta, solo cómo cerrarla.
class HeaderContent : public View
{
public:
    HeaderContent()
        : row(addChild<HeaderRow>())
        , close(addChild<CloseLyricsButton>())
    {
        close->setVisible(false);
    }

    HeaderRow* row;
    CloseLyricsButton* close;

protected:
    void layout() override
    {
        row->setGeometry(localRect());
        close->setGeometry({geometry().width - 46, rounding::centeredStart(geometry().height, 30), 30, 30});
    }
};

// Tapa la ventana mientras hay sugerencias: una pulsación fuera las cierra.
class SuggestionShield : public View
{
public:
    bool acceptsPointer() const override { return true; }
    std::function<void()> onPressed;

protected:
    void pointerPress(const PointerEvent&) override { onPressed(); }
};

// La biblioteca sin canciones: cómo empezar.
class EmptyPage : public View
{
public:
    EmptyPage()
        : m_icon(addChild<Icon>("rp-song", 56))
        , m_title(addLabel(this, 18, 600))
        , m_text(addLabel(this))
        , folder(addChild<ActionButton>("folder", "Añadir carpeta…", true))
        , files(addChild<ActionButton>("song", "Añadir archivos…", false))
    {
        folder->setName("add-folder");
        files->setName("add-files");
        m_icon->setColor(textAlpha(0.25));
        m_title->setText("Todavía no hay música");
        m_text->setText("Elige dónde la guardas, o arrástrala hasta esta ventana.");
        m_text->setColor(textAlpha(0.6));
        for (Label* label : {m_title, m_text})
            label->setTextAlignment(Label::TextAlignment::Center);
    }

private:
    Icon* m_icon;
    Label* m_title;
    Label* m_text;

public:
    ActionButton* folder;
    ActionButton* files;

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double top = std::max(0.0, std::round((geometry().height - 200) / 2) - 20);
        m_icon->setGeometry({rounding::centeredStart(width, 56), top, 56, 56});
        placeLabel(m_title, 0, top + 72, width, 26);
        placeLabel(m_text, 0, top + 102, width, 20);
        const SizeF first = folder->sizeHint();
        const SizeF second = files->sizeHint();
        const double x = rounding::centeredStart(width, first.width + 10 + second.width);
        folder->setGeometry({x, top + 144, first.width, first.height});
        files->setGeometry({x + first.width + 10, top + 144, second.width, second.height});
    }
};

// Las páginas sobre un fondo opaco.
class PageArea : public View
{
protected:
    void layout() override
    {
        for (const auto& page : children())
            page->setGeometry({0, kHeaderHeight, geometry().width, std::max(0.0, geometry().height - kHeaderHeight)});
    }

    void paint(Painter& painter) override { painter.fillRect(localRect(), Theme::current().secondBackground); }
};

class MainWindow::Root : public View
{
public:
    Root(MainWindow* owner, core::Library& library, core::Player& player, core::Backend& backend)
        : m_owner(owner)
        , sidebar(addChild<SideBar>(kHeaderHeight))
        , pages(addChild<PageArea>())
        , bar(addChild<PlayerBar>(player))
        , divider(addChild<SidebarDivider>(SideBar::kMinimumWidth, SideBar::kMaximumWidth, SideBar::kDefaultWidth))
        , lyrics(addChild<LyricsPage>(player, backend))
        , header(addChild<WindowHeader>(kHeaderHeight))
        , headerContent(header->setContent<HeaderContent>())
        , row(headerContent->row)
        , shield(addChild<SuggestionShield>())
        , suggestions(addChild<SuggestionList>())
        , songs(pages->addChild<TrackTable>(library, player,
                                            std::vector<Column> {Column::Number, Column::Title, Column::Duration,
                                                                 Column::Artist, Column::Album, Column::Genre}))
        , online(pages->addChild<TrackTable>(library, player,
                                             std::vector<Column> {Column::Number, Column::Title, Column::Duration,
                                                                  Column::Artist, Column::Album}))
        , albums(pages->addChild<AlbumGrid>())
        , album(pages->addChild<AlbumDetail>(library, player))
        , artists(pages->addChild<BrowserPage>(library, player, BrowserPage::Field::Artist))
        , genres(pages->addChild<BrowserPage>(library, player, BrowserPage::Field::Genre))
        , empty(pages->addChild<EmptyPage>())
    {
        songs->setName("songs");
        online->setName("online-songs");
        online->setShowsCovers(true);
        albums->setName("albums");
        album->setName("album");
        empty->setName("empty");
        suggestions->setName("suggestions");
        shield->setVisible(false);
        suggestions->setVisible(false);
        header->setContentUnderButtons(true);
        header->setButtonsCentered(true);
        header->setButtonMargin(12);
        divider->onResized = [this](double width) {
            sidebarWidth = width;
            requestLayout();
        };
        divider->onFinished = divider->onResized;
    }

    void showPage(View* page)
    {
        for (const auto& child : pages->children())
            child->setVisible(child.get() == page);
    }

    bool isAlbumOpen() const { return album->isVisible(); }

private:
    MainWindow* m_owner;

public:
    SideBar* sidebar;
    PageArea* pages;
    PlayerBar* bar;
    SidebarDivider* divider;
    LyricsPage* lyrics;
    WindowHeader* header;
    HeaderContent* headerContent;
    HeaderRow* row;
    SuggestionShield* shield;
    SuggestionList* suggestions;
    TrackTable* songs;
    TrackTable* online;
    AlbumGrid* albums;
    AlbumDetail* album;
    BrowserPage* artists;
    BrowserPage* genres;
    EmptyPage* empty;
    Destination destination;
    // El álbum abierto.
    std::string albumTitle;
    std::string albumArtist;
    // La búsqueda en YouTube, que se conserva al cambiar de sección.
    std::string onlineQuery;
    std::vector<core::TrackId> onlineTracks;
    std::string onlineError;
    bool onlineSearching = false;
    double sidebarWidth = SideBar::kDefaultWidth;

    // Se ven con carátulas y tienen algo que decir aunque no haya música.
    bool isSavedOnline() const
    {
        return destination.section == Section::Saved || destination.section == Section::Downloaded;
    }

    // Las canciones del destino, sin filtrar.
    std::vector<core::TrackId> source() const
    {
        const core::Library& library = m_owner->m_library;
        if (destination.section == Section::Recent)
            return library.recentlyAdded();
        if (isSavedOnline()) {
            std::vector<core::TrackId> tracks;
            for (const core::Track& track : library.tracks()) {
                // Las que se están bajando también, para verlas llegar.
                if (track.isOnline() && (destination.section == Section::Saved || track.offline))
                    tracks.push_back(track.id);
            }
            return tracks;
        }
        if (destination.section == Section::Playlist)
            return library.playlist(destination.playlist) ? library.playlist(destination.playlist)->tracks
                                                          : std::vector<core::TrackId>();
        return library.allTracks();
    }

    std::string titleText() const
    {
        switch (destination.section) {
        case Section::Songs: return "Canciones";
        case Section::Albums: return "Álbumes";
        case Section::Artists: return "Artistas";
        case Section::Genres: return "Géneros";
        case Section::Recent: return "Añadidas hace poco";
        case Section::Online: return "YouTube";
        case Section::Saved: return "Guardadas de YouTube";
        case Section::Downloaded: return "Descargadas";
        case Section::Playlist: break;
        }
        const core::Playlist* playlist = m_owner->m_library.playlist(destination.playlist);
        return playlist ? playlist->name : std::string();
    }

    void fillOnline(bool keepPosition)
    {
        row->back->setVisible(false);
        row->search->setVisible(true);
        row->title->setText(titleText());
        row->summary->setText(onlineSearching        ? "Buscando…"
                              : onlineTracks.empty() ? std::string()
                                                     : core::formatSummary(m_owner->m_library, onlineTracks));
        online->setEmptyText(onlineSearching          ? "Buscando…"
                             : !onlineError.empty()   ? onlineError
                             : onlineQuery.empty()    ? "Escribe arriba una canción o un artista"
                                                      : "Sin resultados para «" + onlineQuery + "»");
        online->setTracks(onlineTracks, keepPosition);
        showPage(online);
        row->requestLayout();
    }

    // Llena la página del destino con lo que pasa el filtro de búsqueda.
    // `keepPosition` si solo cambiaron los datos.
    void fill(bool keepPosition = false)
    {
        if (destination.section == Section::Online) {
            fillOnline(keepPosition);
            return;
        }
        const core::Library& library = m_owner->m_library;
        const std::string& query = row->search->text();
        const std::vector<core::TrackId> tracks = core::filterTracks(library, source(), query);
        row->back->setVisible(false);
        row->search->setVisible(true);
        row->title->setText(titleText());
        row->summary->setText(library.isImporting() ? core::formatSummary(library, tracks) + " · Leyendo música…"
                                                    : core::formatSummary(library, tracks));
        if (library.tracks().empty() && !library.isImporting() && destination.section != Section::Playlist
            && !isSavedOnline()) {
            row->search->setVisible(false);
            row->summary->setText({});
            row->requestLayout();
            showPage(empty);
            return;
        }
        switch (destination.section) {
        case Section::Albums: {
            std::vector<core::Album> groups = core::groupAlbums(library, tracks);
            row->summary->setText(std::to_string(groups.size()) + (groups.size() == 1 ? " álbum" : " álbumes"));
            albums->setAlbums(std::move(groups), keepPosition);
            showPage(albums);
            break;
        }
        case Section::Artists:
            artists->setTracks(tracks, keepPosition);
            showPage(artists);
            break;
        case Section::Genres:
            genres->setTracks(tracks, keepPosition);
            showPage(genres);
            break;
        case Section::Saved:
        case Section::Downloaded:
            online->setEmptyText(!query.empty() ? "Sin resultados para «" + query + "»"
                                 : destination.section == Section::Saved
                                         ? "Busca una canción en YouTube y pulsa + para guardarla aquí"
                                         : "Pulsa la nube de una canción guardada para tenerla sin conexión");
            online->setTracks(tracks, keepPosition);
            showPage(online);
            break;
        default:
            songs->setEmptyText(!query.empty()          ? "Sin resultados para «" + query + "»"
                                : library.isImporting() ? "Leyendo música…"
                                : destination.section == Section::Playlist
                                        ? "Haz clic derecho en una canción y elige «Añadir a la lista»"
                                        : "No hay canciones");
            songs->setTracks(tracks, keepPosition);
            showPage(songs);
        }
        row->requestLayout();
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double bodyHeight = std::max(0.0, geometry().height - PlayerBar::kHeight);
        const double widest = std::clamp(width - kMinimumContentWidth, SideBar::kMinimumWidth, SideBar::kMaximumWidth);
        const double left = std::min(sidebarWidth, widest);
        sidebar->setGeometry({0, 0, left, bodyHeight});
        pages->setGeometry({left, 0, std::max(0.0, width - left), bodyHeight});
        bar->setGeometry({0, bodyHeight, width, PlayerBar::kHeight});
        header->setGeometry({0, 0, width, kHeaderHeight});
        lyrics->setGeometry({0, 0, width, bodyHeight});
        shield->setGeometry({0, kHeaderHeight, width, std::max(0.0, geometry().height - kHeaderHeight)});
        suggestions->setGeometry({width - 16 - kOnlineSearchWidth, kHeaderHeight - 4, kOnlineSearchWidth, suggestions->height()});
        row->sidebarWidth = left;
        row->requestLayout();
        divider->setSidebarWidth(left);
        divider->setGeometry({left - SidebarDivider::kWidth / 2, 0, SidebarDivider::kWidth, bodyHeight});
        // El contenido opaco tapa el desenfoque fuera de la barra lateral.
        m_owner->m_window.setBackgroundBlur({0, 0, width, geometry().height}, Theme::current().windowRadius);
    }
};

MainWindow::MainWindow(core::Library& library, core::Player& player, core::Backend& backend, core::OnlineCovers& covers,
                       core::Downloads& downloads)
    : m_library(library)
    , m_player(player)
    , m_backend(backend)
    , m_covers(covers)
{
    m_window.setTitle(version::kName);
    m_window.setMinimumSize({820, 520});
    m_window.resize({1100, 700});
    m_window.setRestoresSize("reproductor");

    auto dropArea = std::make_unique<FileDropArea>();
    dropArea->filter = [](const std::string& url) { return cutefish::base::url::isLocalFile(url); };
    dropArea->onDropped = [this](const std::vector<std::string>& urls) {
        std::vector<std::string> paths;
        for (const std::string& url : urls) {
            if (const auto path = cutefish::base::url::toLocalFile(url))
                paths.push_back(*path);
        }
        m_library.import(paths);
    };
    m_root = dropArea->addChild<Root>(this, library, player, backend);
    m_window.setContentView(std::move(dropArea));
    m_toast = std::make_unique<Toast>(&m_window);

    m_root->sidebar->setPlaylists(library.playlists());
    m_root->sidebar->onSelected = [this](const Destination& destination) { open(destination); };
    m_root->albums->onOpened = [this](const core::Album& album) { openAlbum(album); };
    m_root->row->back->onClicked = [this] { open(m_root->destination); };
    m_root->row->search->onTextChanged = [this] {
        if (m_root->destination.section != Section::Online)
            m_root->fill();
        else if (m_root->row->search->text().empty())
            hideSuggestions();
    };
    m_root->row->search->onTextEdited = [this] {
        if (m_root->destination.section == Section::Online && !m_root->row->search->text().empty())
            m_suggestDelay.start();
    };
    m_root->row->search->onKey = [this](const KeyEvent& event) { return searchKey(event); };
    m_root->row->search->onAccepted = [this] {
        if (m_root->destination.section != Section::Online)
            return;
        hideSuggestions();
        // La misma solo se repite si falló.
        if (m_root->row->search->text() != m_root->onlineQuery || !m_root->onlineError.empty())
            searchOnline();
    };
    m_root->suggestions->onChosen = [this](const std::string& text) { setSearch(text); };
    m_root->shield->onPressed = [this] { hideSuggestions(); };
    m_suggestDelay.setSingleShot(true);
    m_suggestDelay.setInterval(kSuggestDelay);
    m_suggestDelay.onTimeout = [this] { suggest(); };
    m_root->bar->onCover = [this] { toggleLyrics(); };
    m_root->headerContent->close->onClicked = [this] { toggleLyrics(); };
    m_root->lyrics->onToggled = [this] { lyricsToggled(); };
    m_coverDelay.setSingleShot(true);
    m_coverDelay.setInterval(kCoverDelay);
    m_coverDelay.onTimeout = [this] { refreshCovers(); };
    m_root->row->add->onClicked = [this] { showAddMenu(); };
    m_root->empty->folder->onClicked = [this] { chooseMusic(true); };
    m_root->empty->files->onClicked = [this] { chooseMusic(false); };
    m_root->sidebar->onNewPlaylist = [this] { newPlaylist({}); };
    m_root->sidebar->onPlaylistMenu = [this](core::PlaylistId id, PointF position) { showPlaylistMenu(id, position); };
    m_root->albums->onMenu = [this](const core::Album& album, PointF position) { showTracksMenu(album.tracks, position); };
    for (BrowserPage* page : {m_root->artists, m_root->genres})
        page->onMenu = [this](const Tracks& tracks, PointF position) { showTracksMenu(tracks, position); };
    for (TrackTable* table : tables()) {
        table->onMenu = [this](Menu& menu, const Tracks& tracks) { addTrackItems(menu, tracks); };
        table->onStateClicked = [this](core::TrackId track) { stateClicked(track); };
        table->onDelete = [this](const Tracks& tracks) { removeTracks(tracks); };
    }

    m_window.onActiveChanged = [this] { updateBackground(); };
    updateBackground();
    buildMenu();
    addShortcuts();

    m_libraryChanged = library.changed.connect([this] { libraryChanged(); });
    m_importFinished = library.importFinished.connect([this](const core::ImportResult& result) { importFinished(result); });
    m_coverChanged = library.coverChanged.connect([this](const std::string&) {
        if (!m_coverDelay.isActive())
            m_coverDelay.start();
    });
    m_downloadsFinished = downloads.finished.connect([this](const core::Downloads::Result& result) { downloadsFinished(result); });
    m_playbackFailed = player.failed.connect([this](const core::Track& track) {
        m_toast->show("No se pudo reproducir «" + track.title + "»");
    });
    m_playerChanged = player.changed.connect([this] {
        for (TrackTable* table : tables())
            table->refresh();
        const core::Track* track = m_player.current();
        m_window.setTitle(track && m_player.isPlaying() ? track->title + " — " + track->artist : version::kName);
    });
    open({Section::Songs});
}

MainWindow::~MainWindow()
{
    m_window.setMainMenu(nullptr);
}

void MainWindow::open(const Destination& destination)
{
    m_root->lyrics->close();
    const bool sameDestination = destination == m_root->destination;
    m_root->destination = destination;
    m_root->sidebar->setCurrent(destination);
    // La búsqueda es de cada sección; al volver de un álbum se conserva.
    if (!sameDestination) {
        const bool online = destination.section == Section::Online;
        hideSuggestions();
        m_root->row->searchWidth = online ? kOnlineSearchWidth : 200;
        m_root->row->search->setPlaceholder(online ? "Buscar en YouTube" : "Buscar");
        m_root->row->search->setText(online ? m_root->onlineQuery : std::string());
    }
    m_root->fill();
    // Ya visible: sin música local estaba oculto.
    if (!sameDestination && destination.section == Section::Online)
        m_root->row->search->setFocus(FocusReason::Other);
}

void MainWindow::openAlbum(const core::Album& album)
{
    m_root->albumTitle = album.title;
    m_root->albumArtist = album.artist;
    m_root->album->setAlbum(album, false);
    m_root->row->back->setVisible(true);
    m_root->row->search->setVisible(false);
    m_root->row->title->setText("Álbumes");
    m_root->row->summary->setText({});
    m_root->row->requestLayout();
    m_root->showPage(m_root->album);
}

void MainWindow::setSearch(const std::string& text)
{
    m_root->row->search->setText(text);
    if (m_root->destination.section == Section::Online)
        searchOnline();
    else
        m_root->fill();
}

void MainWindow::searchOnline()
{
    hideSuggestions();
    const int request = ++m_searchRequest;
    m_root->onlineQuery = m_root->row->search->text();
    m_root->onlineTracks.clear();
    m_root->onlineError.clear();
    m_root->onlineSearching = m_root->onlineQuery.find_first_not_of(' ') != std::string::npos;
    m_root->fillOnline(false);
    if (!m_root->onlineSearching)
        return;
    using cutefish::base::json::Value;
    m_backend.call("search", Value::object({{"query", m_root->onlineQuery}}),
                   [this, request, alive = std::weak_ptr(m_alive)](const Value& result, const std::string& error) {
                       if (alive.expired() || request != m_searchRequest)
                           return;
                       m_root->onlineSearching = false;
                       m_root->onlineError = error;
                       m_root->onlineTracks = core::addOnlineTracks(m_library, result["tracks"]);
                       m_covers.request(m_root->onlineTracks);
                       if (m_root->destination.section == Section::Online)
                           m_root->fillOnline(false);
                   });
}

void MainWindow::suggest()
{
    const std::string typed = m_root->row->search->text();
    const int request = ++m_suggestRequest;
    using cutefish::base::json::Value;
    m_backend.call("suggest", Value::object({{"query", typed}}),
                   [this, typed, request, alive = std::weak_ptr(m_alive)](const Value& result, const std::string&) {
                       // Sin respuesta se sigue pudiendo buscar con Intro.
                       if (alive.expired() || request != m_suggestRequest)
                           return;
                       std::vector<std::string> texts;
                       for (const Value& text : result["texts"].toArray())
                           texts.push_back(text.toString());
                       m_root->suggestions->set(typed, texts);
                       m_root->suggestions->setVisible(!texts.empty());
                       m_root->shield->setVisible(!texts.empty());
                       m_root->requestLayout();
                   });
}

void MainWindow::hideSuggestions()
{
    m_suggestDelay.stop();
    ++m_suggestRequest;
    m_root->suggestions->setVisible(false);
    m_root->shield->setVisible(false);
}

bool MainWindow::searchKey(const KeyEvent& event)
{
    if (!m_root->suggestions->isVisible())
        return false;
    if (event.key == key::Escape || event.key == key::Tab) {
        hideSuggestions();
        return event.key == key::Escape;
    }
    if (event.key != key::Down && event.key != key::Up)
        return false;
    // Lo elegido se ve en el buscador, y se puede seguir escribiendo.
    m_root->row->search->setText(m_root->suggestions->move(event.key == key::Down ? 1 : -1));
    return true;
}

void MainWindow::toggleLyrics()
{
    if (m_root->lyrics->isOpen())
        m_root->lyrics->close();
    else
        m_root->lyrics->open();
}

void MainWindow::lyricsToggled()
{
    const bool open = m_root->lyrics->isOpen();
    hideSuggestions();
    m_root->headerContent->row->setVisible(!open);
    m_root->headerContent->close->setVisible(open);
    m_root->bar->setLyricsOpen(open);
    // Los botones de la ventana quedan sobre el fondo oscuro.
    m_window.setHeaderDarkMode(open ? std::optional(true) : std::nullopt);
}

std::vector<TrackTable*> MainWindow::tables() const
{
    return {m_root->songs, m_root->online, m_root->album->table(), m_root->artists->table(), m_root->genres->table()};
}

void MainWindow::libraryChanged()
{
    m_root->sidebar->setPlaylists(m_library.playlists());
    const Destination destination = m_root->destination;
    if (destination.section == Section::Playlist && !m_library.playlist(destination.playlist)) {
        open({Section::Songs});
        return;
    }
    m_root->sidebar->setCurrent(destination);
    if (m_root->isAlbumOpen()) {
        for (const core::Album& album : core::groupAlbums(m_library, m_library.allTracks())) {
            if (album.title == m_root->albumTitle && album.artist == m_root->albumArtist) {
                m_root->album->setAlbum(album, true);
                return;
            }
        }
    }
    m_root->fill(true);
}

static std::string countText(size_t count, const char* one, const char* many)
{
    return std::to_string(count) + " " + (count == 1 ? one : many);
}

void MainWindow::refreshCovers()
{
    if (m_root->destination.section == Section::Albums) {
        libraryChanged();
        return;
    }
    for (TrackTable* table : tables())
        table->refresh();
}

void MainWindow::downloadsFinished(const core::Downloads::Result& result)
{
    std::string text;
    if (result.downloaded > 0)
        text = countText(result.downloaded, "canción descargada", "canciones descargadas");
    if (result.failed > 0) {
        text += (text.empty() ? "" : ". ") + std::string("No se pudieron descargar ")
                + countText(result.failed, "canción", "canciones") + ": " + result.error;
    }
    m_toast->show(text, Toast::Short);
}

void MainWindow::importFinished(const core::ImportResult& result)
{
    if (!result.requested)
        return;
    std::string text = result.added == 0 ? "No hay canciones nuevas"
                       : result.added == 1 ? "Se añadió 1 canción"
                                           : "Se añadieron " + std::to_string(result.added) + " canciones";
    if (result.failed > 0)
        text += ". No se pudieron leer " + countText(result.failed, "archivo", "archivos");
    m_toast->show(text, Toast::Short);
}

void MainWindow::chooseMusic(bool folders)
{
    m_chooser = std::make_unique<FileChooser>(&m_window);
    m_chooser->setMode(folders ? FileChooser::Mode::OpenFolder : FileChooser::Mode::OpenFiles);
    m_chooser->setTitle(folders ? "Añadir carpeta" : "Añadir archivos");
    m_chooser->setAcceptLabel("Añadir");
    if (!folders)
        m_chooser->setFilters({{"Música", {}, {"audio/*"}}, {"Todos los archivos", {"*"}, {}}});
    m_chooser->setCurrentFolder(cutefish::base::paths::userDirectory(cutefish::base::paths::UserDirectory::Music));
    m_chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) { m_library.import(paths); };
    m_chooser->open();
}

void MainWindow::fillLibraryMenu(Menu& menu)
{
    menu.addItem("Añadir carpeta…", [this] { chooseMusic(true); }, "Ctrl+O");
    menu.addItem("Añadir archivos…", [this] { chooseMusic(false); }, "Ctrl+Shift+O");
    menu.addItem("Nueva lista…", [this] { newPlaylist({}); }, "Ctrl+N");
    if (m_library.folders().empty())
        return;
    menu.addSeparator();
    menu.addItem("Buscar cambios en las carpetas", [this] { m_library.rescan(true); });
    Menu* folders = menu.addSubmenu("Quitar carpeta");
    for (const std::string& folder : m_library.folders()) {
        folders->addItem(folder, [this, folder] {
            confirm("¿Quitar la carpeta?",
                    "Sus canciones saldrán de la biblioteca y de tus listas. Los archivos de " + folder + " no se borran.",
                    "Quitar", [this, folder] { m_library.removeFolder(folder); });
        });
    }
}

void MainWindow::showAddMenu()
{
    m_contextMenu = std::make_unique<Menu>();
    fillLibraryMenu(*m_contextMenu);
    m_contextMenu->popupFor(m_root->row->add);
}

void MainWindow::newPlaylist(const Tracks& tracks)
{
    m_nameDialog = std::make_unique<NameDialog>(&m_window, "Nueva lista", std::string(), "Crear");
    m_nameDialog->onAccepted = [this, tracks](const std::string& name) {
        const core::PlaylistId id = m_library.createPlaylist(name, tracks);
        // Con canciones se sigue donde se estaba, para elegir más.
        if (tracks.empty())
            open({Section::Playlist, id});
        else
            m_toast->show("«" + name + "»: " + countText(tracks.size(), "canción", "canciones"), Toast::Short);
    };
    m_nameDialog->show();
}

void MainWindow::renamePlaylist(core::PlaylistId id)
{
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    m_nameDialog = std::make_unique<NameDialog>(&m_window, "Cambiar nombre", playlist->name, "Guardar");
    m_nameDialog->onAccepted = [this, id](const std::string& name) { m_library.renamePlaylist(id, name); };
    m_nameDialog->show();
}

void MainWindow::removePlaylist(core::PlaylistId id)
{
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    confirm("¿Eliminar «" + playlist->name + "»?", "Las canciones siguen en la biblioteca.", "Eliminar",
            [this, id] { m_library.removePlaylist(id); });
}

void MainWindow::addToPlaylist(core::PlaylistId id, const Tracks& tracks)
{
    const size_t added = m_library.addToPlaylist(id, tracks);
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    m_toast->show(added == 0 ? "Ya estaba en «" + playlist->name + "»"
                             : countText(added, "canción añadida", "canciones añadidas") + " a «" + playlist->name + "»",
                  Toast::Short);
}

void MainWindow::saveOnline(const Tracks& tracks)
{
    m_library.saveOnline(tracks);
    m_toast->show(tracks.size() == 1 ? "Guardada en la biblioteca"
                                     : countText(tracks.size(), "canción", "canciones") + " en la biblioteca",
                  Toast::Short);
}

void MainWindow::stateClicked(core::TrackId id)
{
    const core::Track* track = m_library.track(id);
    if (!track)
        return;
    if (!track->isSaved())
        m_library.saveOnline({id});
    else if (!track->isDownloaded())
        m_library.setOffline({id}, !track->offline);
}

void MainWindow::addOnlineItems(Menu& menu, const Tracks& tracks)
{
    Tracks unsaved, online, waiting, downloaded;
    for (core::TrackId id : tracks) {
        const core::Track* track = m_library.track(id);
        if (!track || !track->isOnline())
            continue;
        if (!track->isSaved())
            unsaved.push_back(id);
        (track->isDownloaded() ? downloaded : track->offline ? waiting : online).push_back(id);
    }
    if (!unsaved.empty())
        menu.addItem("Guardar en la biblioteca", [this, unsaved] { saveOnline(unsaved); });
    if (!online.empty())
        menu.addItem("Descargar", [this, online] { m_library.setOffline(online, true); });
    if (!waiting.empty())
        menu.addItem("Cancelar la descarga", [this, waiting] { m_library.setOffline(waiting, false); });
    if (!downloaded.empty())
        menu.addItem("Borrar la descarga", [this, downloaded] { m_library.setOffline(downloaded, false); });
}

void MainWindow::showPlaylistMenu(core::PlaylistId id, PointF position)
{
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    m_contextMenu = std::make_unique<Menu>();
    const Tracks tracks = playlist->tracks;
    const size_t play = m_contextMenu->addItem("Reproducir", [this, tracks] { m_player.play(tracks, 0); });
    const size_t shuffle = m_contextMenu->addItem("Reproducir en modo aleatorio", [this, tracks] { m_player.playShuffled(tracks); });
    m_contextMenu->setItemEnabled(play, !tracks.empty());
    m_contextMenu->setItemEnabled(shuffle, !tracks.empty());
    addOnlineItems(*m_contextMenu, tracks);
    m_contextMenu->addSeparator();
    m_contextMenu->addItem("Cambiar nombre…", [this, id] { renamePlaylist(id); });
    m_contextMenu->addItem("Eliminar lista…", [this, id] { removePlaylist(id); });
    m_contextMenu->popup(&m_window, position);
}

void MainWindow::addTrackItems(Menu& menu, const Tracks& tracks)
{
    menu.addItem("Reproducir a continuación", [this, tracks] { m_player.playNext(tracks); });
    menu.addSeparator();
    addOnlineItems(menu, tracks);
    Menu* lists = menu.addSubmenu("Añadir a la lista");
    lists->addItem("Nueva lista…", [this, tracks] { newPlaylist(tracks); });
    if (!m_library.playlists().empty())
        lists->addSeparator();
    for (const core::Playlist& playlist : m_library.playlists())
        lists->addItem(playlist.name, [this, tracks, id = playlist.id] { addToPlaylist(id, tracks); });
    if (m_root->destination.section == Section::Playlist)
        menu.addItem("Quitar de esta lista", [this, tracks] { removeTracks(tracks); });
    Tracks saved = tracks;
    std::erase_if(saved, [this](core::TrackId id) { return !m_library.track(id) || !m_library.track(id)->isSaved(); });
    if (saved.empty())
        return;
    menu.addSeparator();
    menu.addItem("Quitar de la biblioteca…", [this, saved] { removeFromLibrary(saved); });
}

void MainWindow::showTracksMenu(const Tracks& tracks, PointF position)
{
    if (tracks.empty())
        return;
    m_contextMenu = std::make_unique<Menu>();
    m_contextMenu->addItem("Reproducir", [this, tracks] { m_player.play(tracks, 0); });
    m_contextMenu->addItem("Reproducir en modo aleatorio", [this, tracks] { m_player.playShuffled(tracks); });
    addTrackItems(*m_contextMenu, tracks);
    m_contextMenu->popup(&m_window, position);
}

void MainWindow::removeTracks(const Tracks& tracks)
{
    if (m_root->destination.section == Section::Online)
        return;
    if (m_root->destination.section == Section::Playlist)
        m_library.removeFromPlaylist(m_root->destination.playlist, tracks);
    else
        removeFromLibrary(tracks);
}

void MainWindow::removeFromLibrary(const Tracks& tracks)
{
    const bool downloaded = std::ranges::any_of(tracks, [this](core::TrackId id) {
        const core::Track* track = m_library.track(id);
        return track && track->isDownloaded();
    });
    confirm("¿Quitar " + countText(tracks.size(), "canción", "canciones") + "?",
            std::string("Saldrán de la biblioteca y de tus listas. ")
                    + (downloaded ? "Se borrarán las descargas de YouTube, pero no tus archivos." : "Los archivos no se borran."),
            "Quitar",
            [this, tracks] { m_library.removeTracks(tracks); });
}

void MainWindow::confirm(const std::string& title, const std::string& text, const std::string& action,
                         std::function<void()> accepted)
{
    m_confirm = std::make_unique<ConfirmDialog>(&m_window, title, text);
    m_confirm->setConfirmText(action);
    m_confirm->setCancelText("Cancelar");
    m_confirm->setDestructive(true);
    m_confirm->onAccepted = std::move(accepted);
    m_confirm->show();
}

void MainWindow::showAbout()
{
    m_about = std::make_unique<AboutDialog>(&m_window);
    m_about->show();
}

void MainWindow::updateBackground()
{
    m_window.setBackgroundColor(m_window.isActive() ? ColorId::TranslucentWindowBackground
                                                    : ColorId::TranslucentWindowBackgroundInactive);
}

void MainWindow::buildMenu()
{
    m_menu = std::make_unique<Menu>();
    Menu* application = m_menu->addSubmenu(version::kName);
    application->setRole(MenuRole::Application);
    application->addItem(std::string("Acerca de ") + version::kName, [this] { showAbout(); });
    application->addSeparator();
    application->setItemKeyEquivalent(application->addItem("Salir", [] { Application::instance()->quit(); }), "q",
                                      ControlModifier);

    // Se llena al abrirse: las carpetas cambian.
    Menu* file = m_menu->addSubmenu("Archivo");
    file->onAboutToShow = [this, file] {
        file->clear();
        fillLibraryMenu(*file);
    };

    Menu* controls = m_menu->addSubmenu("Controles");
    controls->setItemKeyEquivalent(controls->addItem("Reproducir o pausar", [this] { m_player.togglePlaying(); }), "Space",
                                   NoModifier);
    controls->setItemKeyEquivalent(controls->addItem("Siguiente", [this] { m_player.next(); }), "Right", ControlModifier);
    controls->setItemKeyEquivalent(controls->addItem("Anterior", [this] { m_player.previous(); }), "Left", ControlModifier);
    controls->addSeparator();
    const size_t shuffle = controls->addItem("Aleatorio", [this] { m_player.setShuffle(!m_player.shuffle()); });
    controls->addItem("Cambiar repetición", [this] { m_player.cycleRepeat(); });
    controls->addItem("Silenciar", [this] { m_root->bar->toggleMute(); });
    controls->onAboutToShow = [this, controls, shuffle] { controls->setItemChecked(shuffle, m_player.shuffle()); };

    Menu* view = m_menu->addSubmenu("Visualización");
    view->setItemKeyEquivalent(view->addItem("Letra de la canción", [this] { toggleLyrics(); }), "l", ControlModifier);
    view->addSeparator();
    static constexpr std::pair<const char*, Section> kSections[] = {
        {"Canciones", Section::Songs}, {"Álbumes", Section::Albums},           {"Artistas", Section::Artists},
        {"Géneros", Section::Genres},  {"Añadidas hace poco", Section::Recent},
        {"Buscar en YouTube", Section::Online}, {"Guardadas de YouTube", Section::Saved},
        {"Descargadas", Section::Downloaded},
    };
    char digit = '1';
    for (const auto& [text, section] : kSections)
        view->setItemKeyEquivalent(view->addItem(text, [this, section] { open({section}); }), std::string(1, digit++),
                                   ControlModifier);
    m_window.setMainMenu(m_menu.get());
}

void MainWindow::addShortcuts()
{
    m_window.addShortcut(ControlModifier, key::letter('q'), [] { Application::instance()->quit(); });
    m_window.addShortcut(ControlModifier, key::letter('o'), [this] { chooseMusic(true); });
    m_window.addShortcut(ControlModifier | ShiftModifier, key::letter('o'), [this] { chooseMusic(false); });
    m_window.addShortcut(ControlModifier, key::letter('n'), [this] { newPlaylist({}); });
    m_window.addShortcut(ControlModifier, key::letter('f'), [this] {
        m_root->lyrics->close();
        if (m_root->row->search->isVisible())
            m_root->row->search->setFocus(FocusReason::Keyboard);
    });
    m_window.addShortcut(ControlModifier, key::letter('l'), [this] { toggleLyrics(); });
    m_window.addShortcut(NoModifier, key::Space, [this] { m_player.togglePlaying(); });
    m_window.addShortcut(ControlModifier, key::Right, [this] { m_player.next(); });
    m_window.addShortcut(ControlModifier, key::Left, [this] { m_player.previous(); });
    m_window.addShortcut(NoModifier, key::Escape, [this] {
        if (m_root->lyrics->isOpen())
            m_root->lyrics->close();
        else if (m_root->isAlbumOpen())
            open(m_root->destination);
        else if (!m_root->row->search->text().empty())
            setSearch({});
    });
    static constexpr Section kSections[] = {Section::Songs, Section::Albums, Section::Artists, Section::Genres,
                                            Section::Recent, Section::Online, Section::Saved, Section::Downloaded};
    for (uint32_t i = 0; i < std::size(kSections); ++i)
        m_window.addShortcut(ControlModifier, uint32_t('1') + i, [this, i] { open({kSections[i]}); });
}

} // namespace views
