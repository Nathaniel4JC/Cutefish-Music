#include "views/albumpage.h"

#include "i18n.h"

#include "core/player.h"
#include "views/tracktable.h"

#include "ui/theme.h"

#include <algorithm>
#include <utility>

using namespace cutefish::ui;

namespace views {

static constexpr double kMargin = 24;

AlbumGrid::AlbumGrid()
{
    setEmptyText(i18n::tr("No hay álbumes"));
    CoverGrid::onOpened = [this](size_t index) { onOpened(m_albums[index]); };
    CoverGrid::onMenu = [this](size_t index, PointF position) { onMenu(m_albums[index], position); };
}

void AlbumGrid::setAlbums(std::vector<core::Album> albums, bool keepPosition)
{
    std::vector<Item> items;
    items.reserve(albums.size());
    for (const core::Album& album : albums)
        items.push_back({album.title, album.artist, album.cover});
    m_albums = std::move(albums);
    setItems(std::move(items), keepPosition);
}

AlbumDetail::AlbumDetail(const core::Library& library, core::Player& player, std::vector<Column> columns)
    : m_library(library)
    , m_player(player)
    , m_cover(addChild<CoverView>(12))
    , m_title(addLabel(this, 24, 700))
    , m_artist(addLabel(this, 16))
    , m_details(addLabel(this))
    , m_play(addChild<ActionButton>("play", i18n::tr("Reproducir"), true))
    , m_shuffle(addChild<ActionButton>("shuffle", i18n::tr("Aleatorio"), false))
    , m_like(addChild<LikeButton>(player.library(), 32, 18))
    , m_table(addChild<TrackTable>(library, player, std::move(columns)))
    , m_artistLink(addChild<LinkArea>())
{
    m_like->setName("album-like");
    m_play->setName("album-play");
    m_shuffle->setName("album-shuffle");
    m_artistLink->setName("album-artist");
    m_artistLink->setToolTip(i18n::tr("Ir al artista"));
    m_artistLink->onClicked = [this] { onArtist(); };
    m_artist->setColor(ColorId::Highlight);
    m_details->setColor(textAlpha(0.6));
    // La tabla va bajo la cabecera del álbum, no bajo la de la ventana.
    m_table->setTopInset(0);
    m_play->onClicked = [this, &player] { player.play(m_table->tracks(), 0); };
    m_shuffle->onClicked = [this, &player] { player.playShuffled(m_table->tracks()); };
    m_playerChanged = player.changed.connect([this] { updateLike(); });
    updateLike();
}

void AlbumDetail::updateLike()
{
    const core::Track* current = m_player.current();
    m_like->setTrack(current ? current->id : 0);
}

void AlbumDetail::setAlbum(const core::Album& album, bool keepPosition)
{
    m_cover->setAlbum(album.artist, album.title, album.cover);
    m_title->setText(album.title);
    m_artist->setText(album.artist);
    std::string details = album.genre;
    if (album.year > 0)
        details += (details.empty() ? "" : " · ") + std::to_string(album.year);
    if (!album.tracks.empty())
        details += (details.empty() ? "" : " · ") + core::formatSummary(m_library, album.tracks);
    m_details->setText(details);
    m_artistLink->setVisible(!album.artist.empty());
    for (ActionButton* button : {m_play, m_shuffle})
        button->setVisible(!album.tracks.empty());
    m_table->setTracks(album.tracks, keepPosition);
    requestLayout();
}

void AlbumDetail::layout()
{
    static constexpr double kCover = 168;
    const double width = geometry().width;
    const double offset = kWindowHeaderHeight;
    m_cover->setGeometry({kMargin, offset + 8, kCover, kCover});
    const double x = kMargin + kCover + 24;
    const double textWidth = width - x - kMargin;
    placeLabel(m_title, x, offset + 22, textWidth, 34);
    placeLabel(m_artist, x, offset + 58, textWidth, 24);
    m_artistLink->placeOver(m_artist);
    placeLabel(m_details, x, offset + 84, textWidth, 20);
    const SizeF play = m_play->sizeHint();
    m_play->setGeometry({x, offset + 124, play.width, play.height});
    const SizeF shuffle = m_shuffle->sizeHint();
    m_shuffle->setGeometry({x + play.width + 10, offset + 124, shuffle.width, shuffle.height});
    m_like->setGeometry({x + play.width + 10 + shuffle.width + 10, offset + 124, 32, 32});
    const double top = offset + 8 + kCover + 20;
    m_table->setGeometry({kMargin - 10, top, width - 2 * (kMargin - 10), std::max(0.0, geometry().height - top)});
}

} // namespace views
