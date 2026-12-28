#include "views/albumpage.h"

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
    setEmptyText("No hay álbumes");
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
    , m_cover(addChild<CoverView>(12))
    , m_title(addLabel(this, 24, 700))
    , m_artist(addLabel(this, 16))
    , m_details(addLabel(this))
    , m_play(addChild<ActionButton>("play", "Reproducir", true))
    , m_shuffle(addChild<ActionButton>("shuffle", "Aleatorio", false))
    , m_table(addChild<TrackTable>(library, player, std::move(columns)))
    , m_artistLink(addChild<LinkArea>())
{
    m_artistLink->setName("album-artist");
    m_artistLink->setToolTip("Ir al artista");
    m_artistLink->onClicked = [this] { onArtist(); };
    m_artist->setColor(ColorId::Highlight);
    m_details->setColor(textAlpha(0.6));
    m_play->onClicked = [this, &player] { player.play(m_table->tracks(), 0); };
    m_shuffle->onClicked = [this, &player] { player.playShuffled(m_table->tracks()); };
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
    m_cover->setGeometry({kMargin, 8, kCover, kCover});
    const double x = kMargin + kCover + 24;
    const double textWidth = width - x - kMargin;
    placeLabel(m_title, x, 22, textWidth, 34);
    placeLabel(m_artist, x, 58, textWidth, 24);
    m_artistLink->placeOver(m_artist);
    placeLabel(m_details, x, 84, textWidth, 20);
    const SizeF play = m_play->sizeHint();
    m_play->setGeometry({x, 124, play.width, play.height});
    const SizeF shuffle = m_shuffle->sizeHint();
    m_shuffle->setGeometry({x + play.width + 10, 124, shuffle.width, shuffle.height});
    const double top = 8 + kCover + 20;
    m_table->setGeometry({kMargin - 10, top, width - 2 * (kMargin - 10), std::max(0.0, geometry().height - top)});
}

} // namespace views
