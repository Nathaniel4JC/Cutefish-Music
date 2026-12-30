#pragma once

#include "views/widgets.h"

#include <functional>
#include <string>
#include <vector>

namespace cutefish::ui {
class ScrollView;
}

namespace views {

class SuggestingField;

enum class Section {
    Songs,
    Albums,
    Artists,
    Genres,
    Recent,
    // Canciones marcadas con «me gusta».
    Favourites,
    // De YouTube: la búsqueda, las de la biblioteca y las que no necesitan internet.
    Online,
    Saved,
    Downloaded,
    Playlist,
};

// A dónde lleva una fila de la barra lateral.
struct Destination
{
    Section section = Section::Songs;
    // Para Section::Playlist.
    core::PlaylistId playlist = 0;

    bool operator==(const Destination&) const = default;
};

class SideBar : public cutefish::ui::View
{
public:
    static constexpr double kDefaultWidth = 200;
    static constexpr double kMinimumWidth = 160;
    static constexpr double kMaximumWidth = 320;
    // El buscador de la barra lateral sigue las medidas de Configuración.
    static constexpr double kSearchInset = 12;
    static constexpr double kSearchTopMargin = 8;
    static constexpr double kSearchHeight = 28;
    static constexpr double kSearchSpacing = 4;

    // `headerHeight` queda libre arriba para los botones de la ventana.
    explicit SideBar(double headerHeight);

    SuggestingField* search() const { return m_search; }
    void setPlaylists(const std::vector<core::Playlist>& playlists);
    void setCurrent(const Destination& destination);

    std::function<void(const Destination& destination)> onSelected;
    std::function<void(core::PlaylistId id, cutefish::ui::PointF windowPosition)> onPlaylistMenu;
    std::function<void()> onNewPlaylist;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    class Content;

    double m_headerHeight;
    SuggestingField* m_search;
    cutefish::ui::ScrollView* m_scroll;
    Content* m_content;
};

} // namespace views
