#include "views/albumpage.h"

#include "core/player.h"
#include "views/tracktable.h"

#include "ui/cell_layout.h"
#include "ui/list_view.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <cmath>

using namespace cutefish::ui;

namespace views {

static constexpr double kMargin = 24;
static constexpr double kGap = 20;
static constexpr double kMinimumTile = 144;
static constexpr double kTextHeight = 48;

class AlbumGrid::Tile : public Clickable
{
public:
    Tile()
        : m_cover(addChild<CoverView>(8))
        , m_title(addLabel(this, 0, 500))
        , m_artist(addLabel(this))
    {
        m_artist->setColor(textAlpha(0.6));
    }

    void setAlbum(const core::Album& album)
    {
        m_cover->setAlbum(album.artist, album.title, album.cover);
        m_title->setText(album.title);
        m_artist->setText(album.artist);
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        m_cover->setGeometry({0, 0, width, width});
        placeLabel(m_title, 2, width + 6, width - 4, 18);
        placeLabel(m_artist, 2, width + 24, width - 4, 18);
    }

    void paint(Painter& painter) override
    {
        if (m_hovered || m_pressed)
            painter.fillRoundedRect(localRect().adjusted(-8, -8, 8, 2), 12, textAlphaColor(m_pressed ? 0.09 : 0.05));
    }

    RectF visualRect() const override { return localRect().adjusted(-8, -8, 8, 2); }

private:
    CoverView* m_cover;
    Label* m_title;
    Label* m_artist;
};

class AlbumGrid::TileRow : public View
{
public:
    explicit TileRow(AlbumGrid* owner)
        : m_owner(owner)
    {
    }

    void bind(size_t row)
    {
        const size_t first = row * m_owner->m_columns;
        const size_t count = std::min(m_owner->m_columns, m_owner->m_albums.size() - first);
        while (m_tiles.size() < count)
            m_tiles.push_back(addChild<Tile>());
        for (size_t i = 0; i < m_tiles.size(); ++i) {
            m_tiles[i]->setVisible(i < count);
            if (i >= count)
                continue;
            const size_t index = first + i;
            m_tiles[i]->setAlbum(m_owner->m_albums[index]);
            m_tiles[i]->onClicked = [this, index] { m_owner->onOpened(m_owner->m_albums[index]); };
            m_tiles[i]->onMenu = [this, index](PointF position) { m_owner->onMenu(m_owner->m_albums[index], position); };
        }
        requestLayout();
    }

protected:
    void layout() override
    {
        const double width = m_owner->tileWidth();
        for (size_t i = 0; i < m_tiles.size(); ++i)
            m_tiles[i]->setGeometry({kMargin + double(i) * (width + kGap), 0, width, width + kTextHeight});
    }

private:
    AlbumGrid* m_owner;
    std::vector<Tile*> m_tiles;
};

AlbumGrid::AlbumGrid()
    : m_list(addChild<ListView>())
    , m_empty(addLabel(this, 14))
{
    m_empty->setText("No hay álbumes");
    m_empty->setColor(textAlpha(0.5));
    m_empty->setTextAlignment(Label::TextAlignment::Center);
    m_list->setMargins({0, 12, 0, 8});
    m_list->setSpacing(14);
    m_list->createItem = [this] { return std::make_unique<TileRow>(this); };
    m_list->bindItem = [this](View* item, size_t row) { static_cast<TileRow*>(item)->bind(row); };
}

double AlbumGrid::tileWidth() const
{
    const double inner = geometry().width - 2 * kMargin - double(m_columns - 1) * kGap;
    return std::max(1.0, std::floor(inner / double(m_columns)));
}

void AlbumGrid::setAlbums(std::vector<core::Album> albums, bool keepPosition)
{
    const PointF position = keepPosition ? m_list->scrollPosition() : PointF {};
    // Vacía primero: ninguna fila queda apuntando a los álbumes de antes.
    m_list->setRowCount(0);
    m_albums = std::move(albums);
    m_empty->setVisible(m_albums.empty());
    m_list->setRowCount((m_albums.size() + m_columns - 1) / m_columns);
    m_list->setScrollPosition(position);
    m_list->reload();
}

void AlbumGrid::layout()
{
    const double width = geometry().width;
    const size_t columns = size_t(std::max(1.0, std::floor((width - 2 * kMargin + kGap) / (kMinimumTile + kGap))));
    const bool reflow = columns != m_columns;
    if (reflow) {
        m_list->setRowCount(0);
        m_columns = columns;
    }
    m_list->setRowHeight(tileWidth() + kTextHeight);
    m_list->setGeometry(localRect());
    if (reflow) {
        m_list->setRowCount((m_albums.size() + m_columns - 1) / m_columns);
        m_list->reload();
    }
    placeLabel(m_empty, 0, 0, width, std::min(200.0, geometry().height));
}

AlbumDetail::AlbumDetail(const core::Library& library, core::Player& player)
    : m_library(library)
    , m_cover(addChild<CoverView>(12))
    , m_title(addLabel(this, 24, 700))
    , m_artist(addLabel(this, 16))
    , m_details(addLabel(this))
    , m_play(addChild<ActionButton>("play", "Reproducir", true))
    , m_shuffle(addChild<ActionButton>("shuffle", "Aleatorio", false))
    , m_table(addChild<TrackTable>(library, player,
                                   std::vector<Column> {Column::Number, Column::Title, Column::Duration}))
{
    m_artist->setColor(ColorId::Highlight);
    m_details->setColor(textAlpha(0.6));
    m_table->setShowsTrackNumbers(true);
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
    m_details->setText((details.empty() ? "" : details + " · ") + core::formatSummary(m_library, album.tracks));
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
    placeLabel(m_details, x, 84, textWidth, 20);
    const SizeF play = m_play->sizeHint();
    m_play->setGeometry({x, 124, play.width, play.height});
    const SizeF shuffle = m_shuffle->sizeHint();
    m_shuffle->setGeometry({x + play.width + 10, 124, shuffle.width, shuffle.height});
    const double top = 8 + kCover + 20;
    m_table->setGeometry({kMargin - 10, top, width - 2 * (kMargin - 10), std::max(0.0, geometry().height - top)});
}

} // namespace views
