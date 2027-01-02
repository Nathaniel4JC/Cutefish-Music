#include "views/mainwindow.h"

#include "i18n.h"

#include "core/backend.h"
#include "core/onlinecovers.h"
#include "core/player.h"
#include "core/preferences.h"
#include "core/updater.h"
#include "core/youtubeauth.h"
#include "version.h"
#include "views/aboutdialog.h"
#include "views/albumpage.h"
#include "views/browserpage.h"
#include "views/equalizerdialog.h"
#include "views/settingsdialog.h"
#include "views/transparency.h"
#include "views/lyricspage.h"
#include "views/namedialog.h"
#include "views/nowplaying.h"
#include "views/onlinepages.h"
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
#include "ui/header_button.h"
#include "ui/keys.h"
#include "ui/menu.h"
#include "ui/navigation_buttons.h"
#include "ui/painter.h"
#include "ui/segmented_control.h"
#include "ui/sidebar_divider.h"
#include "ui/theme.h"
#include "ui/toast.h"
#include "ui/window_header.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

using namespace cutefish::ui;

namespace views {

static constexpr double kHeaderHeight = kWindowHeaderHeight;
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
        : navigation(addChild<NavigationButtons>())
        , back(navigation->back())
        , forward(navigation->forward())
        , title(addLabel(this, 16, 600))
        , summary(addLabel(this, 12))
        , add(addChild<HeaderButton>("add", 30))
    {
        add->setName("add");
        add->setToolTip(i18n::tr("Añadir música"));
        back->setName("back");
        back->setToolTip(i18n::tr("Volver"));
        forward->setVisible(false);
        navigation->setVisible(false);
        summary->setColor(textAlpha(0.55));
    }

    double sidebarWidth = 0;
    NavigationButtons* navigation;
    HeaderButton* back;
    HeaderButton* forward;
    Label* title;
    Label* summary;
    HeaderButton* add;

protected:
    void layout() override
    {
        const double height = geometry().height;
        double x = sidebarWidth + 20;
        if (navigation->isVisible()) {
            const SizeF plate = navigation->sizeHint();
            navigation->setGeometry({sidebarWidth + 10, rounding::centeredStart(height, plate.height), plate.width,
                                     plate.height});
            x = sidebarWidth + 10 + plate.width + 12;
        }
        double right = geometry().width - 16;
        add->setGeometry({right - 30, rounding::centeredStart(height, 30), 30, 30});
        right -= 42;
        const double titleWidth = std::min(std::ceil(title->sizeHint().width), std::max(0.0, right - x));
        placeLabel(title, x, 0, titleWidth, height);
        placeLabel(summary, x + titleWidth + 12, 1, right - x - titleWidth - 12, height);
    }
};

// El encabezado de las páginas o, con la letra abierta, solo cómo cerrarla.
class HeaderContent : public View
{
public:
    HeaderContent()
        : row(addChild<HeaderRow>())
        , close(addChild<HeaderButton>(std::string(), 30))
    {
        close->setGlyph("chevron-down", 16);
        close->setName("close-lyrics");
        close->setToolTip(i18n::tr("Ocultar la letra"));
        close->setVisible(false);
    }

    HeaderRow* row;
    HeaderButton* close;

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
        , folder(addChild<ActionButton>("folder", i18n::tr("Añadir carpeta…"), true))
        , files(addChild<ActionButton>("song", i18n::tr("Añadir archivos…"), false))
    {
        folder->setName("add-folder");
        files->setName("add-files");
        m_icon->setColor(textAlpha(0.25));
        m_title->setText(i18n::tr("Todavía no hay música"));
        m_text->setText(i18n::tr("Elige dónde la guardas, o arrástrala hasta esta ventana."));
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
        const double body = std::max(0.0, geometry().height - kWindowHeaderHeight);
        const double top = kWindowHeaderHeight + std::max(0.0, std::round((body - 200) / 2) - 20);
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
        // Las páginas ocupan todo el alto, por debajo de la barra superior, para
        // que su contenido se desplace bajo ella y se desenfoque.
        for (const auto& page : children())
            page->setGeometry({0, 0, geometry().width, geometry().height});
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
        , lyrics(addChild<LyricsPage>(player, backend))
        , divider(addChild<SidebarDivider>(SideBar::kMinimumWidth, SideBar::kMaximumWidth, SideBar::kDefaultWidth))
        , bar(addChild<PlayerBar>(player))
        , header(addChild<WindowHeader>(kHeaderHeight))
        , headerContent(header->setContent<HeaderContent>())
        , row(headerContent->row)
        , shield(addChild<SuggestionShield>())
        , suggestions(addChild<SuggestionList>())
        , songs(pages->addChild<TrackTable>(library, player,
                                            std::vector<Column> {Column::Number, Column::Title, Column::Duration,
                                                                 Column::Artist, Column::Album, Column::Genre}))
        , onlinePage(pages->addChild<FilteredPage>(library, player,
                                                   std::vector<Column> {Column::Number, Column::Title, Column::Duration,
                                                                        Column::Artist, Column::Album},
                                                   std::vector<std::string> {i18n::tr("Canciones"), i18n::tr("Álbumes"), i18n::tr("Artistas"), i18n::tr("Playlists")}))
        , online(onlinePage->table())
        , accountPage(pages->addChild<FilteredPage>(library, player,
                                                    std::vector<Column> {Column::Number, Column::Title, Column::Duration,
                                                                         Column::Artist, Column::Album},
                                                    std::vector<std::string> {}))
        , account(accountPage->table())
        , albums(pages->addChild<AlbumGrid>())
        , album(pages->addChild<AlbumDetail>(library, player,
                                             std::vector<Column> {Column::Number, Column::Title, Column::Duration}))
        , collection(pages->addChild<AlbumDetail>(library, player,
                                                  std::vector<Column> {Column::Number, Column::Title, Column::Duration,
                                                                       Column::Artist}))
        , artist(pages->addChild<ArtistPage>(library, player))
        , artists(pages->addChild<BrowserPage>(library, player, BrowserPage::Field::Artist))
        , genres(pages->addChild<BrowserPage>(library, player, BrowserPage::Field::Genre))
        , empty(pages->addChild<EmptyPage>())
    {
        songs->setName("songs");
        online->setName("online-songs");
        onlinePage->filters()->setName("online-filters");
        onlinePage->grid()->setName("online-cards");
        account->setName("account-songs");
        accountPage->grid()->setName("account-cards");
        accountPage->setFiltersVisible(false);
        album->table()->setShowsTrackNumbers(true);
        collection->setName("collection");
        collection->table()->setName("collection-songs");
        collection->table()->setShowsCovers(true);
        artist->setName("artist");
        artist->content()->filters()->setName("artist-filters");
        artist->content()->table()->setName("artist-songs");
        artist->content()->grid()->setName("artist-cards");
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
    LyricsPage* lyrics;
    SidebarDivider* divider;
    PlayerBar* bar;
    WindowHeader* header;
    HeaderContent* headerContent;
    HeaderRow* row;
    SuggestionShield* shield;
    SuggestionList* suggestions;
    TrackTable* songs;
    FilteredPage* onlinePage;
    TrackTable* online;
    FilteredPage* accountPage;
    TrackTable* account;
    AlbumGrid* albums;
    AlbumDetail* album;
    AlbumDetail* collection;
    ArtistPage* artist;
    BrowserPage* artists;
    BrowserPage* genres;
    EmptyPage* empty;
    Destination destination;
    // El álbum abierto.
    core::Album openedAlbum;
    // La búsqueda en YouTube, que se conserva al cambiar de sección, con lo
    // que hay en cada filtro.
    struct Results
    {
        bool requested = false;
        bool searching = false;
        std::string error;
        std::vector<core::TrackId> tracks;
        std::vector<core::Card> cards;
    };
    std::string onlineQuery;
    std::array<Results, 4> results;
    // La biblioteca de la cuenta de YouTube Music.
    bool accountRequested = false;
    bool accountLoading = false;
    std::string accountError;
    std::vector<core::TrackId> accountTracks;
    std::vector<core::Card> accountCards;
    int filter = 0;
    // Lo abierto sobre la página del destino: un artista, un álbum suyo…
    struct Place
    {
        int id = 0;
        core::Card card;
        bool loading = true;
        // Un artista cuyos discos aún se están leyendo.
        bool collecting = false;
        std::string error;
        std::vector<core::TrackId> tracks;
        // De un álbum.
        core::Card artist;
        // De un artista: álbumes, playlists y parecidos.
        std::array<std::vector<core::Card>, 3> cards;
        int filter = 0;
    };
    std::vector<Place> places;
    // Debajo de ellas está abierto un álbum de la biblioteca.
    bool placesOverAlbum = false;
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
        if (destination.section == Section::Favourites) {
            std::vector<core::TrackId> tracks;
            for (const core::Track& track : library.tracks()) {
                if (track.liked)
                    tracks.push_back(track.id);
            }
            return tracks;
        }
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
        case Section::Songs: return i18n::tr("Canciones");
        case Section::Albums: return i18n::tr("Álbumes");
        case Section::Artists: return i18n::tr("Artistas");
        case Section::Genres: return i18n::tr("Géneros");
        case Section::Recent: return i18n::tr("Añadidas hace poco");
        case Section::Favourites: return i18n::tr("Favoritos");
        case Section::Online: return "YouTube";
        case Section::YouTubeAccount: return i18n::tr("Tu biblioteca");
        case Section::Saved: return i18n::tr("Guardadas de YouTube");
        case Section::Downloaded: return i18n::tr("Descargadas");
        case Section::Playlist: break;
        }
        const core::Playlist* playlist = m_owner->m_library.playlist(destination.playlist);
        return playlist ? playlist->name : std::string();
    }

    std::vector<CoverGrid::Item> cardItems(const std::vector<core::Card>& cards) const
    {
        std::vector<CoverGrid::Item> items;
        items.reserve(cards.size());
        for (const core::Card& card : cards)
            items.push_back({card.title, card.subtitle, m_owner->m_covers.find(card.coverUrl),
                             card.kind == core::Card::Kind::Artist});
        return items;
    }

    void fillOnline(bool keepPosition)
    {
        const Results& found = results[size_t(filter)];
        row->navigation->setVisible(false);
        row->title->setText(titleText());
        row->summary->setText(found.searching        ? i18n::tr("Buscando…")
                              : found.tracks.empty() ? std::string()
                                                     : core::formatSummary(m_owner->m_library, found.tracks));
        const std::string text = found.searching        ? i18n::tr("Buscando…")
                                 : !found.error.empty() ? found.error
                                 : onlineQuery.empty()  ? i18n::tr("Escribe en el buscador una canción o un artista")
                                                        : i18n::tr("Sin resultados para «") + onlineQuery + i18n::tr("»");
        onlinePage->setFiltersVisible(!onlineQuery.empty());
        onlinePage->setFilter(filter);
        if (filter == 0)
            onlinePage->showTracks(found.tracks, text, keepPosition);
        else
            onlinePage->showCards(cardItems(found.cards), text, keepPosition);
        showPage(onlinePage);
        row->requestLayout();
    }

    void fillAccount(bool keepPosition)
    {
        row->navigation->setVisible(false);
        row->title->setText(titleText());
        row->summary->setText(accountLoading ? i18n::tr("Cargando…") : std::string());
        accountPage->setFiltersVisible(false);
        const std::string text = accountLoading ? i18n::tr("Cargando…")
                : !accountError.empty()        ? accountError
                : accountCards.empty() && accountTracks.empty()
                        ? i18n::tr("No hay nada en tu biblioteca de YouTube Music")
                        : std::string();
        if (accountCards.empty())
            accountPage->showTracks(accountTracks, text, keepPosition);
        else
            accountPage->showCards(cardItems(accountCards), text, keepPosition);
        showPage(accountPage);
        row->requestLayout();
    }

    // La última de `places`.
    void fillPlace(bool keepPosition)
    {
        const Place& place = places.back();
        const core::Card& card = place.card;
        const std::string cover = m_owner->m_covers.find(card.coverUrl);
        const std::string waiting = place.loading ? i18n::tr("Cargando…") : place.error;
        row->navigation->setVisible(true);
        row->summary->setText({});
        if (card.kind == core::Card::Kind::Artist) {
            row->title->setText(i18n::tr("Artista"));
            if (place.collecting)
                row->summary->setText(i18n::tr("Reuniendo sus discos…"));
            else if (!place.tracks.empty())
                row->summary->setText(core::formatSummary(m_owner->m_library, place.tracks));
            artist->setArtist(card.title, card.subtitle, cover);
            artist->setPlayable(!place.tracks.empty());
            FilteredPage* content = artist->content();
            content->setFilter(place.filter);
            static const char* const kEmpty[] = {i18n::tr("No hay canciones"), i18n::tr("No hay álbumes"), i18n::tr("No hay playlists"),
                                                     i18n::tr("No hay artistas parecidos")};
            const std::string text = waiting.empty() ? kEmpty[place.filter] : waiting;
            if (place.filter == 0)
                content->showTracks(place.tracks, text, keepPosition);
            else
                content->showCards(cardItems(place.cards[size_t(place.filter) - 1]), text, keepPosition);
            showPage(artist);
        } else {
            row->title->setText(card.kind == core::Card::Kind::Album ? i18n::tr("Álbum") : i18n::tr("Playlist"));
            core::Album shown;
            shown.title = card.title;
            shown.artist = place.artist.title;
            shown.genre = card.subtitle;
            shown.cover = cover;
            shown.tracks = place.tracks;
            collection->table()->setEmptyText(waiting.empty() ? i18n::tr("No hay canciones") : waiting);
            collection->setAlbum(shown, keepPosition);
            showPage(collection);
        }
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
        if (destination.section == Section::YouTubeAccount) {
            fillAccount(keepPosition);
            return;
        }
        const core::Library& library = m_owner->m_library;
        const std::string& query = sidebar->search()->text();
        const std::vector<core::TrackId> tracks = core::filterTracks(library, source(), query);
        row->navigation->setVisible(false);
        row->title->setText(titleText());
        row->summary->setText(library.isImporting() ? core::formatSummary(library, tracks) + i18n::tr(" · Leyendo música…")
                                                    : core::formatSummary(library, tracks));
        if (library.tracks().empty() && !library.isImporting() && destination.section != Section::Playlist
            && !isSavedOnline()) {
            row->summary->setText({});
            row->requestLayout();
            showPage(empty);
            return;
        }
        switch (destination.section) {
        case Section::Albums: {
            std::vector<core::Album> groups = core::groupAlbums(library, tracks);
            row->summary->setText(std::to_string(groups.size()) + (groups.size() == 1 ? i18n::tr(" álbum") : i18n::tr(" álbumes")));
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
            onlinePage->setFiltersVisible(false);
            onlinePage->showTracks(tracks,
                                   !query.empty() ? i18n::tr("Sin resultados para «") + query + i18n::tr("»")
                                   : destination.section == Section::Saved
                                           ? i18n::tr("Busca una canción en YouTube y pulsa + para guardarla aquí")
                                           : i18n::tr("Pulsa la nube de una canción guardada para tenerla sin conexión"),
                                   keepPosition);
            showPage(onlinePage);
            break;
        default:
            songs->setEmptyText(!query.empty()          ? i18n::tr("Sin resultados para «") + query + i18n::tr("»")
                                : library.isImporting() ? i18n::tr("Leyendo música…")
                                : destination.section == Section::Favourites
                                        ? i18n::tr("Aún no tienes favoritos")
                                : destination.section == Section::Playlist
                                        ? i18n::tr("Haz clic derecho en una canción y elige «Añadir a la lista»")
                                        : i18n::tr("No hay canciones"));
            songs->setTracks(tracks, keepPosition);
            showPage(songs);
        }
        row->requestLayout();
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double height = geometry().height;
        const double widest = std::clamp(width - kMinimumContentWidth, SideBar::kMinimumWidth, SideBar::kMaximumWidth);
        const double left = std::min(sidebarWidth, widest);
        // La barra lateral y las páginas ocupan todo el alto de la ventana.
        sidebar->setGeometry({0, 0, left, height});
        pages->setGeometry({left, 0, std::max(0.0, width - left), height});
        lyrics->setGeometry({0, 0, width, height});
        // El panel de reproducción flota sobre el contenido, con márgenes.
        const double contentWidth = std::max(0.0, width - left);
        const double barWidth = std::min(std::max(0.0, contentWidth - 2 * PlayerBar::kFloatingMargin), 920.0);
        const double barX = left + std::round((contentWidth - barWidth) / 2);
        const double barY = height - PlayerBar::kFloatingMargin - PlayerBar::kHeight;
        bar->setAvailableRect({barX, barY, barWidth, PlayerBar::kHeight});
        bar->setLyricsCentered(width / 2.0, lyrics->isOpen());
        header->setGeometry({0, 0, width, kHeaderHeight});
        const double searchX = SideBar::kSearchInset;
        const double searchBottom = kHeaderHeight + SideBar::kSearchTopMargin + SideBar::kSearchHeight;
        const double dropdownTop = searchBottom + SideBar::kSearchSpacing;
        shield->setGeometry({0, dropdownTop, width, std::max(0.0, height - dropdownTop)});
        const double dropdownWidth = std::min(kOnlineSearchWidth, std::max(120.0, width - searchX - 12));
        suggestions->setGeometry({searchX, dropdownTop, dropdownWidth, suggestions->height()});
        row->sidebarWidth = left;
        row->requestLayout();
        divider->setSidebarWidth(left);
        divider->setGeometry({left - SidebarDivider::kWidth / 2, 0, SidebarDivider::kWidth, height});
        // El contenido opaco tapa el desenfoque fuera de la barra lateral. Con
        // la transparencia reducida no se pide desenfoque al compositor.
        if (reduceTransparency())
            m_owner->m_window.setBackgroundBlur({}, 0);
        else
            m_owner->m_window.setBackgroundBlur({0, 0, width, height}, Theme::current().windowRadius);
    }
};

MainWindow::MainWindow(core::Library& library, core::Player& player, core::Backend& backend, core::OnlineCovers& covers,
                       core::Downloads& downloads, core::Preferences& preferences, core::Updater& updater,
                       core::YouTubeAuth& youtubeAuth)
    : m_library(library)
    , m_player(player)
    , m_backend(backend)
    , m_covers(covers)
    , m_preferences(preferences)
    , m_updater(updater)
    , m_youtubeAuth(youtubeAuth)
{
    m_window.setTitle(version::kName);
    m_window.setMinimumSize({820, 520});
    m_window.resize({1100, 700});
    m_window.setRestoresSize("cutefish-music");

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

    // La carátula de la letra sale (y vuelve) de la del panel de reproducción.
    m_root->lyrics->coverOrigin = [this] {
        const RectF local = m_root->bar->coverRect();
        const PointF point = m_root->bar->mapToWindow({local.x, local.y});
        return RectF {point.x, point.y, local.width, local.height};
    };
    m_root->sidebar->setPlaylists(library.playlists());
    m_root->sidebar->onSelected = [this](const Destination& destination) { open(destination); };
    m_root->albums->onOpened = [this](const core::Album& album) { openAlbum(album); };
    m_root->row->back->onClicked = [this] { back(); };
    m_root->sidebar->search()->onTextChanged = [this] {
        if (m_root->destination.section != Section::Online)
            m_root->fill();
        else if (m_root->sidebar->search()->text().empty())
            hideSuggestions();
    };
    m_root->sidebar->search()->onTextEdited = [this] {
        if (m_root->destination.section == Section::Online && !m_root->sidebar->search()->text().empty())
            m_suggestDelay.start();
    };
    m_root->sidebar->search()->onKey = [this](const KeyEvent& event) { return searchKey(event); };
    m_root->sidebar->search()->onAccepted = [this] {
        if (m_root->destination.section != Section::Online)
            return;
        hideSuggestions();
        // La misma solo se repite si falló.
        if (m_root->sidebar->search()->text() != m_root->onlineQuery || !m_root->results[size_t(m_root->filter)].error.empty())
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

    // De la búsqueda, una canción sigue con su artista y no con los resultados.
    m_root->online->onPlay = [this](core::TrackId track) {
        if (m_root->destination.section != Section::Online)
            return false;
        playArtistOf(track);
        return true;
    };
    m_root->onlinePage->onFilter = [this](int index) {
        m_root->filter = index;
        requestResults();
    };
    m_root->onlinePage->grid()->onOpened = [this](size_t index) {
        openCard(core::Card(m_root->results[size_t(m_root->filter)].cards.at(index)));
    };
    m_root->accountPage->grid()->onOpened = [this](size_t index) {
        if (index < m_root->accountCards.size())
            openCard(core::Card(m_root->accountCards.at(index)));
    };
    m_root->artist->content()->onFilter = [this](int index) {
        m_root->places.back().filter = index;
        m_root->fillPlace(false);
        requestCovers();
    };
    m_root->artist->content()->grid()->onOpened = [this](size_t index) {
        const Root::Place& place = m_root->places.back();
        openCard(core::Card(place.cards.at(size_t(place.filter) - 1).at(index)));
    };
    m_root->artist->onPlay = [this] { m_player.play(m_root->places.back().tracks, 0); };
    m_root->artist->onShuffle = [this] { m_player.playShuffled(m_root->places.back().tracks); };
    m_root->collection->onArtist = [this] { openCard(core::Card(m_root->places.back().artist)); };
    m_root->album->onArtist = [this] { openArtistOf(m_root->openedAlbum.tracks.front()); };
    m_root->bar->onArtist = [this] { openArtistOf(m_player.current()->id); };

    m_window.onActiveChanged = [this] { updateBackground(); };
    // Si cambia «Reducir transparencia» con la ventana abierta, todo se vuelve
    // a pintar: barra lateral, panel, cabeceras y el propio fondo de la ventana.
    m_transparency = transparencyChanged().connect([this] {
        updateBackground();
        // El panel cambia entre desenfoque y color liso en su layout.
        m_root->bar->requestLayout();
        m_root->requestLayout();
        m_root->requestPaint();
    });
    updateBackground();
    buildMenu();
    addShortcuts();

    m_libraryChanged = library.changed.connect([this] { libraryChanged(); });
    m_likesChanged = library.likedChanged.connect([this](core::TrackId) {
        if (m_root->destination.section == Section::Favourites && m_root->places.empty() && !m_root->isAlbumOpen())
            m_root->fill(true);
    });
    m_importFinished = library.importFinished.connect([this](const core::ImportResult& result) { importFinished(result); });
    m_coverChanged = library.coverChanged.connect([this](const std::string&) {
        if (!m_coverDelay.isActive())
            m_coverDelay.start();
    });
    m_downloadsFinished = downloads.finished.connect([this](const core::Downloads::Result& result) { downloadsFinished(result); });
    m_playbackFailed = player.failed.connect([this](const core::Track& track) {
        m_toast->show(i18n::tr("No se pudo reproducir «") + track.title + i18n::tr("»"));
    });
    m_playerChanged = player.changed.connect([this] {
        for (TrackTable* table : tables())
            table->refresh();
        updateTitle();
    });
    updateTitle();
    open({Section::Songs});
}

MainWindow::~MainWindow()
{
    m_window.setMainMenu(nullptr);
    if (Application::instance()->dockMenu() == &m_dockMenu->menu())
        Application::instance()->setDockMenu(nullptr);
}

void MainWindow::open(const Destination& destination)
{
    // Con YouTube Music apagado, esas secciones no existen.
    if (!m_youtubeEnabled && (destination.section == Section::Online || destination.section == Section::Saved
                              || destination.section == Section::Downloaded
                              || destination.section == Section::YouTubeAccount))
        return;
    if (destination.section == Section::YouTubeAccount && !m_youtubeAccount)
        return;
    m_root->lyrics->close();
    m_root->places.clear();
    const bool sameDestination = destination == m_root->destination;
    m_root->destination = destination;
    m_root->sidebar->setCurrent(destination);
    // La búsqueda es de cada sección; al volver de un álbum se conserva.
    if (!sameDestination) {
        const bool online = destination.section == Section::Online;
        hideSuggestions();
        m_root->sidebar->search()->setPlaceholder(online ? i18n::tr("Buscar en YouTube") : i18n::tr("Buscar"));
        m_root->sidebar->search()->setText(online ? m_root->onlineQuery : std::string());
    }
    m_root->fill();
    if (destination.section == Section::YouTubeAccount && !m_root->accountRequested)
        requestAccountLibrary();
    // Ya visible: sin música local estaba oculto.
    if (!sameDestination && destination.section == Section::Online)
        m_root->sidebar->search()->setFocus(FocusReason::Other);
}

const Destination& MainWindow::destination() const
{
    return m_root->destination;
}

void MainWindow::openAlbum(const core::Album& album)
{
    m_root->openedAlbum = album;
    m_root->album->setAlbum(album, false);
    m_root->row->navigation->setVisible(true);
    m_root->row->title->setText(i18n::tr("Álbumes"));
    m_root->row->summary->setText({});
    m_root->row->requestLayout();
    m_root->showPage(m_root->album);
}

void MainWindow::setSearch(const std::string& text)
{
    m_root->sidebar->search()->setText(text);
    if (m_root->destination.section == Section::Online)
        searchOnline();
    else
        m_root->fill();
}

void MainWindow::searchOnline()
{
    if (!m_youtubeEnabled)
        return;
    hideSuggestions();
    ++m_searchRequest;
    m_root->onlineQuery = m_root->sidebar->search()->text();
    if (m_root->onlineQuery.find_first_not_of(' ') == std::string::npos)
        m_root->onlineQuery.clear();
    m_root->results.fill({});
    requestResults();
}

void MainWindow::requestResults()
{
    const int filter = m_root->filter;
    Root::Results& results = m_root->results[size_t(filter)];
    if (results.requested && results.error.empty()) {
        m_root->fillOnline(false);
        requestCovers();
        return;
    }
    results = {};
    results.requested = results.searching = !m_root->onlineQuery.empty();
    m_root->fillOnline(false);
    if (!results.searching)
        return;
    using cutefish::base::json::Value;
    Value params = Value::object({{"query", m_root->onlineQuery}});
    static constexpr core::Card::Kind kKinds[] = {core::Card::Kind::Album, core::Card::Kind::Artist, core::Card::Kind::Playlist};
    if (filter > 0)
        params.insert("kind", core::kindName(kKinds[filter - 1]));
    m_backend.call("search", std::move(params),
                   [this, filter, request = m_searchRequest, alive = std::weak_ptr(m_alive)](const Value& result,
                                                                                            const std::string& error) {
                       if (alive.expired() || request != m_searchRequest)
                           return;
                       Root::Results& results = m_root->results[size_t(filter)];
                       results.searching = false;
                       results.error = error;
                       results.tracks = core::addOnlineTracks(m_library, result["tracks"]);
                       results.cards = core::readCards(result["cards"]);
                       m_covers.request(results.tracks);
                       if (m_root->destination.section != Section::Online || !m_root->places.empty() || filter != m_root->filter)
                           return;
                       m_root->fillOnline(false);
                       requestCovers();
                   });
}

void MainWindow::requestCovers()
{
    std::vector<std::string> urls;
    const auto add = [&urls](const std::vector<core::Card>& cards) {
        for (const core::Card& card : cards)
            urls.push_back(card.coverUrl);
    };
    if (!m_root->places.empty()) {
        const Root::Place& place = m_root->places.back();
        urls.push_back(place.card.coverUrl);
        if (place.filter > 0)
            add(place.cards[size_t(place.filter) - 1]);
    } else if (m_root->destination.section == Section::Online) {
        add(m_root->results[size_t(m_root->filter)].cards);
    }
    m_covers.requestUrls(urls);
}

void MainWindow::openCard(const core::Card& card)
{
    m_root->lyrics->close();
    hideSuggestions();
    if (!m_root->places.empty()) {
        // Ya se está viendo.
        const core::Card& open = m_root->places.back().card;
        if (open.kind == card.kind && (card.id.empty() || open.id.empty() ? open.title == card.title : open.id == card.id))
            return;
    } else {
        m_root->placesOverAlbum = m_root->isAlbumOpen();
    }
    Root::Place place;
    place.id = ++m_lastPlace;
    place.card = card;
    m_root->places.push_back(std::move(place));
    m_root->fillPlace(false);
    requestCovers();
    loadPlace();
}

void MainWindow::loadPlace()
{
    using cutefish::base::json::Value;
    const Root::Place& place = m_root->places.back();
    const bool artist = place.card.kind == core::Card::Kind::Artist;
    m_backend.call(artist ? "artist" : "collection",
                   artist ? core::artistParams(place.card)
                          : Value::object({{"id", place.card.id}, {"kind", core::kindName(place.card.kind)}}),
                   [this, id = place.id, alive = std::weak_ptr(m_alive)](const Value& result, const std::string& error) {
                       if (!alive.expired())
                           placeLoaded(id, result, error);
                   });
}

void MainWindow::placeLoaded(int id, const cutefish::base::json::Value& result, const std::string& error)
{
    using cutefish::base::json::Value;
    const auto found = std::ranges::find(m_root->places, id, &Root::Place::id);
    if (found == m_root->places.end())
        return;
    Root::Place& place = *found;
    core::Card& card = place.card;
    place.loading = false;
    place.error = error;
    if (error.empty()) {
        place.tracks = core::addOnlineTracks(m_library, result["tracks"]);
        m_covers.request(place.tracks);
        if (const std::string cover = core::largestCover(result["thumbs"]); card.coverUrl.empty())
            card.coverUrl = cover;
        if (card.kind == core::Card::Kind::Artist) {
            card.id = result["id"].toString();
            if (const std::string name = result["name"].toString(); !name.empty())
                card.title = name;
            const std::string subscribers = result["subscribers"].toString();
            card.subtitle = subscribers.empty() ? std::string() : subscribers + i18n::tr(" suscriptores");
            place.cards = {core::readCards(result["albums"]), core::readCards(result["playlists"]),
                           core::readCards(result["similar"])};
            // El canal solo enseña unas pocas; el resto está en sus discos.
            place.collecting = true;
            m_backend.call("artistSongs", core::artistParams(card),
                           [this, id, alive = std::weak_ptr(m_alive)](const Value& songs, const std::string& failure) {
                               if (alive.expired())
                                   return;
                               const auto open = std::ranges::find(m_root->places, id, &Root::Place::id);
                               if (open == m_root->places.end())
                                   return;
                               open->collecting = false;
                               if (failure.empty()) {
                                   open->tracks = core::addOnlineTracks(m_library, songs["tracks"]);
                                   m_covers.request(open->tracks);
                               }
                               if (m_root->places.back().id == id)
                                   m_root->fillPlace(true);
                           });
        } else {
            if (const std::string subtitle = result["subtitle"].toString(); !subtitle.empty())
                card.subtitle = subtitle;
            const Value& artist = result["artists"][0];
            place.artist = {core::Card::Kind::Artist, artist["id"].toString(), artist["name"].toString(), {}, {}};
        }
    }
    if (m_root->places.back().id != id)
        return;
    m_root->fillPlace(true);
    requestCovers();
}

void MainWindow::back()
{
    if (m_root->places.empty()) {
        open(m_root->destination);
        return;
    }
    m_root->places.pop_back();
    if (!m_root->places.empty()) {
        m_root->fillPlace(false);
        requestCovers();
    } else if (m_root->placesOverAlbum) {
        openAlbum(core::Album(m_root->openedAlbum));
        // Mientras tanto pudo cambiar.
        libraryChanged();
    } else {
        m_root->fill();
        requestCovers();
    }
}

void MainWindow::openArtistOf(core::TrackId id)
{
    const core::Track* track = m_library.track(id);
    if (track && !track->groupArtist().empty())
        openCard(core::artistOf(*track));
}

void MainWindow::playArtistOf(core::TrackId id)
{
    using cutefish::base::json::Value;
    const core::Track* track = m_library.track(id);
    if (!track)
        return;
    const core::Card artist = core::artistOf(*track);
    const std::string title = core::foldText(track->title);
    m_player.play({id}, 0);
    if (artist.title.empty())
        return;
    m_backend.call("artistSongs", core::artistParams(artist),
                   [this, title, queue = m_player.queueNumber(), alive = std::weak_ptr(m_alive)](const Value& result,
                                                                                               const std::string& error) {
                       if (alive.expired() || queue != m_player.queueNumber())
                           return;
                       if (!error.empty()) {
                           m_toast->show(i18n::tr("Solo sonará esta canción. ") + error);
                           return;
                       }
                       Tracks tracks = core::addOnlineTracks(m_library, result["tracks"]);
                       // La misma, de otro disco.
                       std::erase_if(tracks, [&](core::TrackId other) {
                           return core::foldText(m_library.track(other)->title) == title;
                       });
                       m_covers.request(tracks);
                       m_player.append(tracks);
                   });
}

void MainWindow::suggest()
{
    if (!m_youtubeEnabled)
        return;
    const std::string typed = m_root->sidebar->search()->text();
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
    m_root->sidebar->search()->setText(m_root->suggestions->move(event.key == key::Down ? 1 : -1));
    return true;
}

void MainWindow::toggleLyrics()
{
    if (m_root->lyrics->isOpen())
        m_root->lyrics->close();
    else
        m_root->lyrics->open();
}

void MainWindow::showLyrics()
{
    if (!m_root->lyrics->isOpen())
        m_root->lyrics->open();
    m_window.activate();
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
    // El panel se centra en toda la ventana (con transición) en la letra.
    m_root->requestLayout();
}

std::vector<TrackTable*> MainWindow::tables() const
{
    return {m_root->songs, m_root->online, m_root->account, m_root->album->table(), m_root->artists->table(),
            m_root->genres->table(), m_root->collection->table(), m_root->artist->content()->table()};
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
    if (!m_root->places.empty()) {
        m_root->fillPlace(true);
        return;
    }
    if (m_root->isAlbumOpen()) {
        for (const core::Album& album : core::groupAlbums(m_library, m_library.allTracks())) {
            if (album.title == m_root->openedAlbum.title && album.artist == m_root->openedAlbum.artist) {
                m_root->openedAlbum = album;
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
    if (!m_root->places.empty() || m_root->destination.section == Section::Albums
        || (m_root->destination.section == Section::Online && m_root->filter > 0)) {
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
        text = countText(result.downloaded, i18n::tr("canción descargada"), i18n::tr("canciones descargadas"));
    if (result.failed > 0) {
        text += (text.empty() ? "" : ". ") + std::string(i18n::tr("No se pudieron descargar "))
                + countText(result.failed, i18n::tr("canción"), i18n::tr("canciones")) + ": " + result.error;
    }
    m_toast->show(text, Toast::Short);
}

void MainWindow::importFinished(const core::ImportResult& result)
{
    if (!result.requested)
        return;
    std::string text = result.added == 0 ? i18n::tr("No hay canciones nuevas")
                       : result.added == 1 ? i18n::tr("Se añadió 1 canción")
                                           : i18n::tr("Se añadieron ") + std::to_string(result.added) + i18n::tr(" canciones");
    if (result.failed > 0)
        text += i18n::tr(". No se pudieron leer ") + countText(result.failed, "archivo", "archivos");
    m_toast->show(text, Toast::Short);
}

void MainWindow::chooseMusic(bool folders)
{
    m_chooser = std::make_unique<FileChooser>(&m_window);
    m_chooser->setMode(folders ? FileChooser::Mode::OpenFolder : FileChooser::Mode::OpenFiles);
    m_chooser->setTitle(folders ? i18n::tr("Añadir carpeta") : i18n::tr("Añadir archivos"));
    m_chooser->setAcceptLabel(i18n::tr("Añadir"));
    if (!folders)
        m_chooser->setFilters({{i18n::tr("Música"), {}, {"audio/*"}}, {i18n::tr("Todos los archivos"), {"*"}, {}}});
    m_chooser->setCurrentFolder(cutefish::base::paths::userDirectory(cutefish::base::paths::UserDirectory::Music));
    m_chooser->onAccepted = [this](const std::vector<std::string>& paths, const std::string&) { m_library.import(paths); };
    m_chooser->open();
}

void MainWindow::fillLibraryMenu(Menu& menu)
{
    menu.addItem(i18n::tr("Añadir carpeta…"), [this] { chooseMusic(true); }, "Ctrl+O");
    menu.addItem(i18n::tr("Añadir archivos…"), [this] { chooseMusic(false); }, "Ctrl+Shift+O");
    menu.addItem(i18n::tr("Nueva lista…"), [this] { newPlaylist({}); }, "Ctrl+N");
    if (m_library.folders().empty())
        return;
    menu.addSeparator();
    menu.addItem(i18n::tr("Buscar cambios en las carpetas"), [this] { m_library.rescan(true); });
    Menu* folders = menu.addSubmenu(i18n::tr("Quitar carpeta"));
    for (const std::string& folder : m_library.folders()) {
        folders->addItem(folder, [this, folder] {
            confirm(i18n::tr("¿Quitar la carpeta?"),
                    i18n::tr("Sus canciones saldrán de la biblioteca y de tus listas. Los archivos de ") + folder + i18n::tr(" no se borran."),
                    i18n::tr("Quitar"), [this, folder] { m_library.removeFolder(folder); });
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
    m_nameDialog = std::make_unique<NameDialog>(&m_window, i18n::tr("Nueva lista"), std::string(), i18n::tr("Crear"));
    m_nameDialog->onAccepted = [this, tracks](const std::string& name) {
        const core::PlaylistId id = m_library.createPlaylist(name, tracks);
        // Con canciones se sigue donde se estaba, para elegir más.
        if (tracks.empty())
            open({Section::Playlist, id});
        else
            m_toast->show("«" + name + i18n::tr("»: ") + countText(tracks.size(), i18n::tr("canción"), i18n::tr("canciones")), Toast::Short);
    };
    m_nameDialog->show();
}

void MainWindow::renamePlaylist(core::PlaylistId id)
{
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    m_nameDialog = std::make_unique<NameDialog>(&m_window, i18n::tr("Cambiar nombre"), playlist->name, i18n::tr("Guardar"));
    m_nameDialog->onAccepted = [this, id](const std::string& name) { m_library.renamePlaylist(id, name); };
    m_nameDialog->show();
}

void MainWindow::removePlaylist(core::PlaylistId id)
{
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    confirm(i18n::tr("¿Eliminar «") + playlist->name + i18n::tr("»?"), i18n::tr("Las canciones siguen en la biblioteca."), i18n::tr("Eliminar"),
            [this, id] { m_library.removePlaylist(id); });
}

void MainWindow::addToPlaylist(core::PlaylistId id, const Tracks& tracks)
{
    const size_t added = m_library.addToPlaylist(id, tracks);
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    m_toast->show(added == 0 ? i18n::tr("Ya estaba en «") + playlist->name + i18n::tr("»")
                             : countText(added, i18n::tr("canción añadida"), i18n::tr("canciones añadidas")) + i18n::tr(" a «") + playlist->name + i18n::tr("»"),
                  Toast::Short);
}

void MainWindow::saveOnline(const Tracks& tracks)
{
    m_library.saveOnline(tracks);
    m_toast->show(tracks.size() == 1 ? i18n::tr("Guardada en la biblioteca")
                                     : countText(tracks.size(), i18n::tr("canción"), i18n::tr("canciones")) + i18n::tr(" en la biblioteca"),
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
        menu.addItem(i18n::tr("Guardar en la biblioteca"), [this, unsaved] { saveOnline(unsaved); });
    if (!online.empty())
        menu.addItem(i18n::tr("Descargar"), [this, online] { m_library.setOffline(online, true); });
    if (!waiting.empty())
        menu.addItem(i18n::tr("Cancelar la descarga"), [this, waiting] { m_library.setOffline(waiting, false); });
    if (!downloaded.empty())
        menu.addItem(i18n::tr("Borrar la descarga"), [this, downloaded] { m_library.setOffline(downloaded, false); });
}

void MainWindow::showPlaylistMenu(core::PlaylistId id, PointF position)
{
    const core::Playlist* playlist = m_library.playlist(id);
    if (!playlist)
        return;
    m_contextMenu = std::make_unique<Menu>();
    const Tracks tracks = playlist->tracks;
    const size_t play = m_contextMenu->addItem(i18n::tr("Reproducir"), [this, tracks] { m_player.play(tracks, 0); });
    const size_t shuffle = m_contextMenu->addItem(i18n::tr("Reproducir en modo aleatorio"), [this, tracks] { m_player.playShuffled(tracks); });
    m_contextMenu->setItemEnabled(play, !tracks.empty());
    m_contextMenu->setItemEnabled(shuffle, !tracks.empty());
    addOnlineItems(*m_contextMenu, tracks);
    m_contextMenu->addSeparator();
    m_contextMenu->addItem(i18n::tr("Cambiar nombre…"), [this, id] { renamePlaylist(id); });
    m_contextMenu->addItem(i18n::tr("Eliminar lista…"), [this, id] { removePlaylist(id); });
    m_contextMenu->popup(&m_window, position);
}

void MainWindow::addTrackItems(Menu& menu, const Tracks& tracks)
{
    menu.addItem(i18n::tr("Reproducir a continuación"), [this, tracks] { m_player.playNext(tracks); });
    if (const core::Track* track = tracks.size() == 1 ? m_library.track(tracks[0]) : nullptr;
        track && !track->groupArtist().empty()) {
        menu.addItem(i18n::tr("Reproducir solo a este artista"), [this, id = tracks[0]] { playArtistOf(id); });
        menu.addItem(i18n::tr("Ir al artista"), [this, id = tracks[0]] { openArtistOf(id); });
    }
    menu.addSeparator();
    addOnlineItems(menu, tracks);
    Menu* lists = menu.addSubmenu(i18n::tr("Añadir a la lista"));
    lists->addItem(i18n::tr("Nueva lista…"), [this, tracks] { newPlaylist(tracks); });
    if (!m_library.playlists().empty())
        lists->addSeparator();
    for (const core::Playlist& playlist : m_library.playlists())
        lists->addItem(playlist.name, [this, tracks, id = playlist.id] { addToPlaylist(id, tracks); });
    if (m_root->destination.section == Section::Playlist && m_root->places.empty())
        menu.addItem(i18n::tr("Quitar de esta lista"), [this, tracks] { removeTracks(tracks); });
    Tracks saved = tracks;
    std::erase_if(saved, [this](core::TrackId id) { return !m_library.track(id) || !m_library.track(id)->isSaved(); });
    if (saved.empty())
        return;
    menu.addSeparator();
    menu.addItem(i18n::tr("Quitar de la biblioteca…"), [this, saved] { removeFromLibrary(saved); });
}

void MainWindow::showTracksMenu(const Tracks& tracks, PointF position)
{
    if (tracks.empty())
        return;
    m_contextMenu = std::make_unique<Menu>();
    m_contextMenu->addItem(i18n::tr("Reproducir"), [this, tracks] { m_player.play(tracks, 0); });
    m_contextMenu->addItem(i18n::tr("Reproducir en modo aleatorio"), [this, tracks] { m_player.playShuffled(tracks); });
    addTrackItems(*m_contextMenu, tracks);
    m_contextMenu->popup(&m_window, position);
}

void MainWindow::removeTracks(const Tracks& tracks)
{
    if (m_root->destination.section == Section::Online || !m_root->places.empty())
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
    confirm(i18n::tr("¿Quitar ") + countText(tracks.size(), i18n::tr("canción"), i18n::tr("canciones")) + "?",
            std::string(i18n::tr("Saldrán de la biblioteca y de tus listas. "))
                    + (downloaded ? i18n::tr("Se borrarán las descargas de YouTube, pero no tus archivos.") : i18n::tr("Los archivos no se borran.")),
            i18n::tr("Quitar"),
            [this, tracks] { m_library.removeTracks(tracks); });
}

void MainWindow::confirm(const std::string& title, const std::string& text, const std::string& action,
                         std::function<void()> accepted)
{
    m_confirm = std::make_unique<ConfirmDialog>(&m_window, title, text);
    m_confirm->setConfirmText(action);
    m_confirm->setCancelText(i18n::tr("Cancelar"));
    m_confirm->setDestructive(true);
    m_confirm->onAccepted = std::move(accepted);
    m_confirm->show();
}

void MainWindow::showAbout()
{
    m_about = std::make_unique<AboutDialog>(&m_window);
    m_about->show();
}

void MainWindow::showSettings()
{
    m_settings = std::make_unique<SettingsDialog>(&m_window, m_preferences, m_updater, m_youtubeAuth);
    m_settings->show();
}

void MainWindow::toggleSettings()
{
    if (m_settings && m_settings->isOpen())
        m_settings->close();
    else
        showSettings();
}

void MainWindow::setYouTubeAccount(bool signedIn)
{
    if (signedIn == m_youtubeAccount)
        return;
    m_youtubeAccount = signedIn;
    m_root->sidebar->setAccountVisible(signedIn);
    // Sin sesión, su biblioteca ya no está; y al entrar se vuelve a pedir.
    m_root->accountRequested = false;
    m_root->accountCards.clear();
    m_root->accountTracks.clear();
    if (!signedIn && m_root->destination.section == Section::YouTubeAccount)
        open({Section::Online});
}

void MainWindow::requestAccountLibrary()
{
    Root* root = m_root;
    root->accountRequested = true;
    root->accountLoading = true;
    root->accountError.clear();
    root->fillAccount(false);
    using cutefish::base::json::Value;
    std::weak_ptr<char> alive = m_alive;
    m_backend.call("library", Value::object(),
                   [this, alive, root](const Value& result, const std::string& error) {
                       if (alive.expired())
                           return;
                       root->accountLoading = false;
                       root->accountError = error;
                       root->accountCards = core::readCards(result["cards"]);
                       root->accountTracks = core::addOnlineTracks(m_library, result["tracks"]);
                       m_covers.request(root->accountTracks);
                       if (root->destination.section == Section::YouTubeAccount && root->places.empty()) {
                           root->fillAccount(false);
                           requestCovers();
                       }
                   });
}

void MainWindow::setYouTubeEnabled(bool enabled)
{
    if (enabled == m_youtubeEnabled)
        return;
    m_youtubeEnabled = enabled;
    m_root->sidebar->setOnlineVisible(enabled);
    const Section section = m_root->destination.section;
    if (!enabled && (section == Section::Online || section == Section::Saved
                     || section == Section::Downloaded || section == Section::YouTubeAccount))
        open({Section::Songs});
}

void MainWindow::showEqualizer()
{
    m_equalizer = std::make_unique<EqualizerDialog>(
            &m_window, m_player, equalizerPresets,
            [this](const std::vector<core::EqualizerPreset>& presets) {
                equalizerPresets = presets;
                if (onEqualizerPresets)
                    onEqualizerPresets(presets);
            });
    m_equalizer->show();
}

void MainWindow::toggleEqualizer()
{
    if (m_equalizer && m_equalizer->isOpen())
        m_equalizer->close();
    else
        showEqualizer();
}

void MainWindow::updateTitle()
{
    const core::Track* track = m_player.current();
    m_window.setTitle(track && m_player.isPlaying() ? track->title + " — " + track->artist : version::kName);
}

void MainWindow::updateBackground()
{
    // Con la transparencia reducida, el fondo de la ventana es opaco.
    if (reduceTransparency())
        m_window.setBackgroundColor(ColorId::Background);
    else
        m_window.setBackgroundColor(m_window.isActive() ? ColorId::TranslucentWindowBackground
                                                        : ColorId::TranslucentWindowBackgroundInactive);
}

void MainWindow::buildMenu()
{
    m_menu = std::make_unique<Menu>();
    Menu* application = m_menu->addSubmenu(version::kName);
    application->setRole(MenuRole::Application);
    // El menú de la aplicación: Ajustes, Acerca de y Salir.
    application->setItemKeyEquivalent(application->addItem(i18n::tr("Ajustes…"), [this] { showSettings(); }), ",",
                                      ControlModifier);
    application->addItem(std::string(i18n::tr("Acerca de ")) + version::kName, [this] { showAbout(); });
    application->addSeparator();
    application->setItemKeyEquivalent(application->addItem(i18n::tr("Salir"), [] { Application::instance()->quit(); }), "q",
                                      ControlModifier);

    // Se llena al abrirse: las carpetas cambian.
    Menu* file = m_menu->addSubmenu(i18n::tr("Archivo"));
    file->onAboutToShow = [this, file] {
        file->clear();
        fillLibraryMenu(*file);
    };

    Menu* controls = m_menu->addSubmenu(i18n::tr("Controles"));
    controls->setItemKeyEquivalent(controls->addItem(i18n::tr("Reproducir o pausar"), [this] { m_player.togglePlaying(); }), "Space",
                                   NoModifier);
    controls->setItemKeyEquivalent(controls->addItem(i18n::tr("Siguiente"), [this] { m_player.next(); }), "Right", ControlModifier);
    controls->setItemKeyEquivalent(controls->addItem(i18n::tr("Anterior"), [this] { m_player.previous(); }), "Left", ControlModifier);
    controls->addSeparator();
    const size_t shuffle = controls->addItem(i18n::tr("Aleatorio"), [this] { m_player.setShuffle(!m_player.shuffle()); });
    controls->addItem(i18n::tr("Cambiar repetición"), [this] { m_player.cycleRepeat(); });
    controls->addItem(i18n::tr("Silenciar"), [this] { m_root->bar->toggleMute(); });
    controls->addSeparator();
    const size_t notify = controls->addItem(i18n::tr("Avisar al cambiar de canción"), [this] {
        if (onNotifies)
            onNotifies(!notifies());
    });
    controls->setItemKeyEquivalent(controls->addItem(i18n::tr("Ecualizador"), [this] { showEqualizer(); }), "e",
                                   ControlModifier | ShiftModifier);
    Menu* crossfade = controls->addSubmenu(i18n::tr("Fundido cruzado"));
    std::array<size_t, 6> crossfadeItems {};
    for (int seconds = 0; seconds <= 5; ++seconds) {
        const std::string label = seconds == 0
                ? i18n::tr("Desactivado")
                : std::to_string(seconds) + " " + (seconds == 1 ? i18n::tr("segundo") : i18n::tr("segundos"));
        crossfadeItems[size_t(seconds)] = crossfade->addItem(label, [this, seconds] {
            if (seconds == 0) {
                m_preferences.setCrossfade(false);
            } else {
                m_preferences.setCrossfadeSeconds(seconds);
                m_preferences.setCrossfade(true);
            }
            // La sesión también lo lleva al reproductor al guardar; aquí se
            // aplica en el momento, sin ella.
            m_player.setCrossfadeSeconds(m_preferences.effectiveCrossfadeSeconds());
        });
    }
    crossfade->onAboutToShow = [this, crossfade, crossfadeItems] {
        for (int seconds = 0; seconds <= 5; ++seconds)
            crossfade->setItemChecked(crossfadeItems[size_t(seconds)], seconds == m_preferences.effectiveCrossfadeSeconds());
    };
    controls->onAboutToShow = [this, controls, shuffle, notify] {
        controls->setItemChecked(shuffle, m_player.shuffle());
        controls->setItemChecked(notify, notifies && notifies());
    };

    Menu* view = m_menu->addSubmenu(i18n::tr("Visualización"));
    view->setItemKeyEquivalent(view->addItem(i18n::tr("Letra de la canción"), [this] { toggleLyrics(); }), "l", ControlModifier);
    view->addSeparator();
    static const std::pair<const char*, Section> kSections[] = {
        {i18n::tr("Canciones"), Section::Songs}, {i18n::tr("Álbumes"), Section::Albums},           {i18n::tr("Artistas"), Section::Artists},
        {i18n::tr("Géneros"), Section::Genres},  {i18n::tr("Añadidas hace poco"), Section::Recent},
        {i18n::tr("Buscar en YouTube"), Section::Online}, {i18n::tr("Guardadas de YouTube"), Section::Saved},
        {i18n::tr("Descargadas"), Section::Downloaded}, {i18n::tr("Favoritos"), Section::Favourites},
    };
    char digit = '1';
    for (const auto& [text, section] : kSections)
        view->setItemKeyEquivalent(view->addItem(text, [this, section] { open({section}); }), std::string(1, digit++),
                                   ControlModifier);
    m_window.setMainMenu(m_menu.get());
    m_dockMenu = std::make_unique<PlayerMenu>(m_player);
    Application::instance()->setDockMenu(&m_dockMenu->menu());
}

void MainWindow::addShortcuts()
{
    m_window.addShortcut(ControlModifier, key::letter('q'), [] { Application::instance()->quit(); });
    m_window.addShortcut(ControlModifier, key::letter('o'), [this] { chooseMusic(true); });
    m_window.addShortcut(ControlModifier | ShiftModifier, key::letter('o'), [this] { chooseMusic(false); });
    m_window.addShortcut(ControlModifier, key::letter('n'), [this] { newPlaylist({}); });
    m_window.addShortcut(ControlModifier, key::letter('f'), [this] {
        m_root->lyrics->close();
        if (m_root->sidebar->search()->isVisible())
            m_root->sidebar->search()->setFocus(FocusReason::Keyboard);
    });
    m_window.addShortcut(ControlModifier, key::letter('l'), [this] { toggleLyrics(); });
    m_window.addShortcut(ControlModifier | ShiftModifier, key::letter('e'), [this] { toggleEqualizer(); });
    m_window.addShortcut(ControlModifier, key::letter(','), [this] { toggleSettings(); });
    m_window.addShortcut(NoModifier, key::Space, [this] { m_player.togglePlaying(); });
    m_window.addShortcut(ControlModifier, key::Right, [this] { m_player.next(); });
    m_window.addShortcut(ControlModifier, key::Left, [this] { m_player.previous(); });
    m_window.addShortcut(NoModifier, key::Escape, [this] {
        if (m_root->lyrics->isOpen())
            m_root->lyrics->close();
        else if (!m_root->places.empty() || m_root->isAlbumOpen())
            back();
        else if (!m_root->sidebar->search()->text().empty())
            setSearch({});
    });
    static constexpr Section kSections[] = {Section::Songs, Section::Albums, Section::Artists, Section::Genres,
                                            Section::Recent, Section::Online, Section::Saved, Section::Downloaded,
                                            Section::Favourites};
    for (uint32_t i = 0; i < std::size(kSections); ++i)
        m_window.addShortcut(ControlModifier, uint32_t('1') + i, [this, i] { open({kSections[i]}); });
}

} // namespace views
