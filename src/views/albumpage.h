#pragma once

#include "views/widgets.h"

#include <functional>
#include <vector>

namespace cutefish::ui {
class ListView;
}

namespace core {
class Player;
}

namespace views {

class TrackTable;

// Las carátulas en cuadrícula. Solo existen las filas a la vista, así que
// aguanta bibliotecas grandes.
class AlbumGrid : public cutefish::ui::View
{
public:
    AlbumGrid();

    // `keepPosition` si son los mismos, con cambios.
    void setAlbums(std::vector<core::Album> albums, bool keepPosition);

    std::function<void(const core::Album& album)> onOpened;
    std::function<void(const core::Album& album, cutefish::ui::PointF windowPosition)> onMenu;

protected:
    void layout() override;

private:
    class Tile;
    class TileRow;

    double tileWidth() const;

    std::vector<core::Album> m_albums;
    size_t m_columns = 1;
    cutefish::ui::ListView* m_list;
    cutefish::ui::Label* m_empty;
};

// Un álbum abierto: carátula, datos y canciones.
class AlbumDetail : public cutefish::ui::View
{
public:
    AlbumDetail(const core::Library& library, core::Player& player);

    void setAlbum(const core::Album& album, bool keepPosition);
    TrackTable* table() const { return m_table; }

protected:
    void layout() override;

private:
    const core::Library& m_library;
    CoverView* m_cover;
    cutefish::ui::Label* m_title;
    cutefish::ui::Label* m_artist;
    cutefish::ui::Label* m_details;
    ActionButton* m_play;
    ActionButton* m_shuffle;
    TrackTable* m_table;
};

} // namespace views
