#pragma once

#include "views/widgets.h"

#include <functional>
#include <memory>
#include <set>
#include <vector>

namespace cutefish::ui {
class HeaderBackdrop;
class ListView;
class Menu;
}

namespace core {
class Player;
}

namespace views {

enum class Column {
    Number,
    Title,
    Duration,
    Artist,
    Album,
    Genre,
};

// La lista de canciones por columnas: se ordena por sus títulos, se recorre
// con el teclado, se eligen varias con Ctrl y Mayús, y un doble clic reproduce.
class TrackTable : public cutefish::ui::View
{
public:
    TrackTable(const core::Library& library, core::Player& player, std::vector<Column> columns);
    ~TrackTable() override;

    // `keepPosition` si es la misma lista, con cambios: conserva la
    // selección y el desplazamiento.
    void setTracks(std::vector<core::TrackId> tracks, bool keepPosition = false);
    // El número de la canción en su álbum, en vez de su puesto en la lista.
    void setShowsTrackNumbers(bool shows) { m_trackNumbers = shows; }
    // La carátula de cada canción, con filas más altas.
    void setShowsCovers(bool shows);
    void setEmptyText(const std::string& text);
    // La canción que suena, o si está en pausa, cambió.
    void refresh();
    // Alto de las barras fijas sobre la lista, desde la que se desplaza.
    // 0 para una tabla incrustada bajo una cabecera propia.
    void setTopInset(double inset);
    double topInset() const { return m_topInset; }

    // En el orden en que se ven.
    const std::vector<core::TrackId>& tracks() const { return m_tracks; }
    // Las filas elegidas, de arriba abajo.
    std::vector<core::TrackId> selectedTracks() const;

    // Al reproducir una fila. Si no se ocupa (falso), suena la lista entera
    // desde ella.
    std::function<bool(core::TrackId track)> onPlay;
    // Al abrir el menú de las canciones elegidas, para completarlo.
    std::function<void(cutefish::ui::Menu& menu, const std::vector<core::TrackId>& tracks)> onMenu;
    // El botón de las canciones de YouTube, según cómo están: guardarla,
    // descargarla o cancelar la descarga.
    std::function<void(core::TrackId track)> onStateClicked;
    // La tecla Suprimir.
    std::function<void(const std::vector<core::TrackId>& tracks)> onDelete;

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

protected:
    void layout() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    bool keyPress(const cutefish::ui::KeyEvent& event) override;

private:
    class Header;
    class Row;
    struct Cell
    {
        Column column;
        double x;
        double width;
    };

    std::vector<Cell> cells(double width) const;
    void select(int row);
    // Desde la última fila elegida sola hasta esta.
    void selectRange(int row);
    void toggle(int row);
    void selectAll();
    void setSelection(std::set<int> rows, int cursor);
    void playRow(size_t row);
    void showMenu(size_t row, cutefish::ui::PointF windowPosition);
    void sortBy(Column column);
    void applySort();

    const core::Library& m_library;
    core::Player& m_player;
    std::vector<Column> m_columns;
    // Como llegaron, y ordenadas.
    std::vector<core::TrackId> m_source;
    std::vector<core::TrackId> m_tracks;
    bool m_trackNumbers = false;
    bool m_covers = false;
    Column m_sortColumn = Column::Number;
    bool m_descending = false;
    std::set<int> m_selection;
    // La fila que mueven las flechas, y desde la que se extiende con Mayús.
    int m_cursor = -1;
    int m_anchor = -1;

    cutefish::ui::ListView* m_list;
    cutefish::ui::HeaderBackdrop* m_backdrop;
    HeaderFill* m_headerFill;
    Header* m_header;
    cutefish::ui::Label* m_empty;
    std::unique_ptr<cutefish::ui::Menu> m_menu;
    cutefish::base::Subscription m_transparency;
    double m_topInset = kWindowHeaderHeight;
};

} // namespace views
