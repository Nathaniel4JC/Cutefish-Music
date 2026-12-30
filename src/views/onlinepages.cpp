#include "views/onlinepages.h"

#include "i18n.h"

#include "ui/segmented_control.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace cutefish::ui;

namespace views {

static constexpr double kMargin = 24;

FilteredPage::FilteredPage(const core::Library& library, core::Player& player, std::vector<Column> columns,
                           std::vector<std::string> filters)
    : m_filters(addChild<SegmentedControl>(std::move(filters)))
    , m_table(addChild<TrackTable>(library, player, std::move(columns)))
    , m_grid(addChild<CoverGrid>())
{
    m_table->setShowsCovers(true);
    m_grid->setVisible(false);
    m_filters->onCurrentChanged = [this](int index) { onFilter(index); };
}

void FilteredPage::setFiltersVisible(bool visible)
{
    if (m_filters->isVisible() == visible)
        return;
    m_filters->setVisible(visible);
    requestLayout();
}

void FilteredPage::setFilter(int index)
{
    if (m_filters->currentIndex() != index)
        m_filters->setCurrentIndex(index);
}

void FilteredPage::showTracks(std::vector<core::TrackId> tracks, const std::string& empty, bool keepPosition)
{
    m_table->setEmptyText(empty);
    m_table->setTracks(std::move(tracks), keepPosition);
    m_table->setVisible(true);
    m_grid->setVisible(false);
}

void FilteredPage::showCards(std::vector<CoverGrid::Item> cards, const std::string& empty, bool keepPosition)
{
    m_grid->setEmptyText(empty);
    m_grid->setItems(std::move(cards), keepPosition);
    m_grid->setVisible(true);
    m_table->setVisible(false);
}

void FilteredPage::setTopInset(double inset)
{
    inset = std::max(0.0, inset);
    if (inset == m_topInset)
        return;
    m_topInset = inset;
    requestLayout();
}

void FilteredPage::layout()
{
    const double width = geometry().width;
    const double height = geometry().height;
    double top = m_topInset;
    if (m_filters->isVisible()) {
        const SizeF size = m_filters->sizeHint();
        const double filterHeight = std::ceil(size.height);
        // Todos iguales y con aire, sin pasarse del ancho.
        const double own = std::min(std::max(std::ceil(size.width), double(m_filters->count()) * 104), width - 2 * kMargin);
        m_filters->setGeometry({kMargin - 4, m_topInset + 4, std::max(0.0, own), filterHeight});
        top = m_topInset + filterHeight + 12;
        raiseChild(m_filters);
    }
    // La tabla o la cuadrícula llenan la página y su contenido empieza bajo las
    // barras (filtros y cabecera de la ventana) para desenfocarse al pasar.
    const RectF full {0, 0, width, height};
    m_table->setGeometry(full);
    m_grid->setGeometry(full);
    m_table->setTopInset(top);
    m_grid->setTopInset(top);
}

ArtistPage::ArtistPage(const core::Library& library, core::Player& player)
    : m_cover(addChild<CoverView>(64))
    , m_name(addLabel(this, 26, 700))
    , m_details(addLabel(this))
    , m_play(addChild<ActionButton>("play", i18n::tr("Reproducir"), true))
    , m_shuffle(addChild<ActionButton>("shuffle", i18n::tr("Aleatorio"), false))
    , m_content(addChild<FilteredPage>(library, player,
                                       std::vector<Column> {Column::Number, Column::Title, Column::Duration, Column::Album},
                                       std::vector<std::string> {i18n::tr("Canciones"), i18n::tr("Álbumes"), i18n::tr("Playlists"), i18n::tr("Parecidos")}))
{
    m_content->setTopInset(0);
    m_play->setName("artist-play");
    m_shuffle->setName("artist-shuffle");
    m_details->setColor(textAlpha(0.6));
    m_play->onClicked = [this] { onPlay(); };
    m_shuffle->onClicked = [this] { onShuffle(); };
}

void ArtistPage::setArtist(const std::string& name, const std::string& details, const std::string& cover)
{
    m_cover->setAlbum(details, name, cover);
    m_name->setText(name);
    m_details->setText(details);
    requestLayout();
}

void ArtistPage::setPlayable(bool playable)
{
    m_play->setVisible(playable);
    m_shuffle->setVisible(playable);
}

void ArtistPage::layout()
{
    static constexpr double kCover = 128;
    const double width = geometry().width;
    const double offset = kWindowHeaderHeight;
    m_cover->setGeometry({kMargin, offset + 8, kCover, kCover});
    const double x = kMargin + kCover + 24;
    placeLabel(m_name, x, offset + 14, width - x - kMargin, 36);
    placeLabel(m_details, x, offset + 52, width - x - kMargin, 20);
    const SizeF play = m_play->sizeHint();
    m_play->setGeometry({x, offset + 88, play.width, play.height});
    const SizeF shuffle = m_shuffle->sizeHint();
    m_shuffle->setGeometry({x + play.width + 10, offset + 88, shuffle.width, shuffle.height});
    const double top = offset + 8 + kCover + 16;
    m_content->setGeometry({0, top, width, std::max(0.0, geometry().height - top)});
}

} // namespace views
