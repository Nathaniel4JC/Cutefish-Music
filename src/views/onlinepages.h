#pragma once

#include "views/covergrid.h"
#include "views/tracktable.h"

#include <functional>
#include <string>
#include <vector>

namespace cutefish::ui {
class SegmentedControl;
}

namespace views {

// Unos filtros y, debajo, las canciones o las tarjetas del elegido.
class FilteredPage : public cutefish::ui::View
{
public:
    FilteredPage(const core::Library& library, core::Player& player, std::vector<Column> columns,
                 std::vector<std::string> filters);

    void setFiltersVisible(bool visible);
    // No llama a onFilter.
    void setFilter(int index);
    // Alto de las barras fijas sobre la página; 0 si va bajo otra cabecera.
    void setTopInset(double inset);
    // `empty` se lee cuando no hay ninguna.
    void showTracks(std::vector<core::TrackId> tracks, const std::string& empty, bool keepPosition);
    void showCards(std::vector<CoverGrid::Item> cards, const std::string& empty, bool keepPosition);

    cutefish::ui::SegmentedControl* filters() const { return m_filters; }
    TrackTable* table() const { return m_table; }
    CoverGrid* grid() const { return m_grid; }

    std::function<void(int index)> onFilter;

protected:
    void layout() override;

private:
    cutefish::ui::SegmentedControl* m_filters;
    TrackTable* m_table;
    CoverGrid* m_grid;
    double m_topInset = kWindowHeaderHeight;
};

// El canal de un artista de YouTube: sus canciones, álbumes, playlists y los
// que se le parecen.
class ArtistPage : public cutefish::ui::View
{
public:
    ArtistPage(const core::Library& library, core::Player& player);

    void setArtist(const std::string& name, const std::string& details, const std::string& cover);
    // Hay canciones que reproducir.
    void setPlayable(bool playable);
    FilteredPage* content() const { return m_content; }

    std::function<void()> onPlay;
    std::function<void()> onShuffle;

protected:
    void layout() override;

private:
    CoverView* m_cover;
    cutefish::ui::Label* m_name;
    cutefish::ui::Label* m_details;
    ActionButton* m_play;
    ActionButton* m_shuffle;
    FilteredPage* m_content;
};

} // namespace views
