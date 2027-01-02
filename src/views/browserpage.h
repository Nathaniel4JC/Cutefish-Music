#pragma once

#include "views/widgets.h"

#include <functional>
#include <string>
#include <vector>

namespace cutefish::ui {
class HeaderBackdrop;
class ListView;
}

namespace core {
class Player;
}

namespace views {

class TrackTable;

// Dos paneles, para artistas y géneros: los nombres a la izquierda y las
// canciones del elegido a la derecha.
class BrowserPage : public cutefish::ui::View
{
public:
    enum class Field {
        Artist,
        Genre,
    };

    BrowserPage(const core::Library& library, core::Player& player, Field field);

    void setTracks(const std::vector<core::TrackId>& tracks, bool keepPosition);
    TrackTable* table() const { return m_table; }

    // Sobre un nombre, con sus canciones.
    std::function<void(const std::vector<core::TrackId>& tracks, cutefish::ui::PointF windowPosition)> onMenu;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    class Row;
    struct Group
    {
        std::string name;
        std::vector<core::TrackId> tracks;
    };

    double listWidth() const;
    // El primer grupo es "Todos".
    void select(size_t index, bool keepPosition);

    const core::Library& m_library;
    Field m_field;
    std::vector<Group> m_groups;
    size_t m_selected = 0;
    cutefish::ui::ListView* m_list;
    cutefish::ui::HeaderBackdrop* m_backdrop;
    HeaderFill* m_headerFill;
    TrackTable* m_table;
    cutefish::base::Subscription m_transparency;
};

} // namespace views
