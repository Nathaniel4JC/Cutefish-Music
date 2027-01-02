#pragma once

#include "views/widgets.h"

#include <functional>
#include <string>
#include <vector>

namespace cutefish::ui {
class HeaderBackdrop;
class ListView;
}

namespace views {

// Carátulas en cuadrícula, con dos líneas de texto. Solo existen las filas a
// la vista, así que aguanta bibliotecas grandes.
class CoverGrid : public cutefish::ui::View
{
public:
    struct Item
    {
        std::string title;
        std::string subtitle;
        std::string cover;
        // En un círculo, para artistas.
        bool round = false;
    };

    CoverGrid();

    // `keepPosition` si son los mismos, con cambios.
    void setItems(std::vector<Item> items, bool keepPosition);
    void setEmptyText(const std::string& text);
    // Alto de las barras fijas sobre la cuadrícula, desde la que se desplaza.
    void setTopInset(double inset);
    double topInset() const { return m_topInset; }

    std::function<void(size_t index)> onOpened;
    std::function<void(size_t index, cutefish::ui::PointF windowPosition)> onMenu;

protected:
    void layout() override;

private:
    class Tile;
    class TileRow;

    double tileWidth() const;

    std::vector<Item> m_items;
    size_t m_columns = 1;
    cutefish::ui::ListView* m_list;
    cutefish::ui::HeaderBackdrop* m_backdrop;
    HeaderFill* m_headerFill;
    cutefish::ui::Label* m_empty;
    cutefish::base::Subscription m_transparency;
    double m_topInset = kWindowHeaderHeight;
};

} // namespace views
