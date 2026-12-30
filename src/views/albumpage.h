#pragma once

#include "views/covergrid.h"
#include "views/tracktable.h"

#include <functional>
#include <vector>

namespace core {
class Player;
}

namespace views {

// Los álbumes de la biblioteca.
class AlbumGrid : public CoverGrid
{
public:
    AlbumGrid();

    // `keepPosition` si son los mismos, con cambios.
    void setAlbums(std::vector<core::Album> albums, bool keepPosition);

    std::function<void(const core::Album& album)> onOpened;
    std::function<void(const core::Album& album, cutefish::ui::PointF windowPosition)> onMenu;

private:
    std::vector<core::Album> m_albums;
};

// Un álbum o una playlist abiertos: carátula, datos y canciones.
class AlbumDetail : public cutefish::ui::View
{
public:
    AlbumDetail(const core::Library& library, core::Player& player, std::vector<Column> columns);

    void setAlbum(const core::Album& album, bool keepPosition);
    TrackTable* table() const { return m_table; }

    // Se pulsó el nombre del artista.
    std::function<void()> onArtist;

protected:
    void layout() override;

private:
    void updateLike();

    const core::Library& m_library;
    core::Player& m_player;
    CoverView* m_cover;
    cutefish::ui::Label* m_title;
    cutefish::ui::Label* m_artist;
    cutefish::ui::Label* m_details;
    ActionButton* m_play;
    ActionButton* m_shuffle;
    LikeButton* m_like;
    TrackTable* m_table;
    LinkArea* m_artistLink;
    cutefish::base::Subscription m_playerChanged;
};

} // namespace views
