#include "views/tracktable.h"
#include "views/transparency.h"

#include "i18n.h"
#include "views/playerbar.h"

#include "core/player.h"

#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/header_backdrop.h"
#include "ui/keys.h"
#include "ui/list_view.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_set>

using namespace cutefish::ui;
using core::Track;
using core::TrackId;

namespace views {

static constexpr double kHeaderHeight = 28;
static constexpr double kRowHeight = 30;
static constexpr double kCoverRowHeight = 44;
static constexpr double kCover = 34;
static constexpr double kStateButton = 24;
static constexpr double kCellPadding = 8;
static constexpr double kSideMargin = 10;
static constexpr size_t kColumnCount = 6;
static constexpr double kLikeSize = 22;
static constexpr double kLikeIcon = 15;

static const char* columnTitle(Column column)
{
    switch (column) {
    case Column::Number: return "#";
    case Column::Title: return i18n::tr("Título");
    case Column::Duration: return i18n::tr("Duración");
    case Column::Artist: return i18n::tr("Artista");
    case Column::Album: return i18n::tr("Álbum");
    case Column::Genre: return i18n::tr("Género");
    }
    return "";
}

static bool isRightAligned(Column column)
{
    return column == Column::Number || column == Column::Duration;
}

class TrackTable::Header : public View
{
public:
    explicit Header(TrackTable* owner)
        : m_owner(owner)
        , m_arrow(addChild<Icon>("chevron-down", 10))
    {
        m_arrow->setColor(textAlpha(0.6));
        for (Column column : owner->m_columns) {
            Label* label = addLabel(this, 11.5, 500);
            label->setText(columnTitle(column));
            label->setColor(textAlpha(0.6));
            if (isRightAligned(column))
                label->setTextAlignment(Label::TextAlignment::Right);
            m_labels.push_back(label);
        }
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const std::vector<Cell> cells = m_owner->cells(geometry().width);
        m_arrow->setVisible(false);
        for (size_t i = 0; i < cells.size(); ++i) {
            const Cell& cell = cells[i];
            const double width = cell.width - 2 * kCellPadding;
            placeLabel(m_labels[i], cell.x + kCellPadding, 0, width, geometry().height);
            if (cell.column != m_owner->m_sortColumn || cell.column == Column::Number)
                continue;
            const double text = std::ceil(m_labels[i]->sizeHint().width);
            const double x = isRightAligned(cell.column) ? cell.x + cell.width - kCellPadding - text - 14
                                                         : cell.x + kCellPadding + std::min(text + 4, width - 10);
            m_arrow->setIconName(m_owner->m_descending ? "chevron-down" : "chevron-up");
            m_arrow->setGeometry({x, rounding::centeredStart(geometry().height, 10), 10, 10});
            m_arrow->setVisible(true);
        }
    }

    void paint(Painter& painter) override
    {
        const Color line = color(ColorId::Separator);
        painter.drawHorizontalLine(0, geometry().height - 1 / painter.scale(), geometry().width, line);
        const std::vector<Cell> cells = m_owner->cells(geometry().width);
        for (size_t i = 1; i < cells.size(); ++i)
            painter.drawVerticalLine(cells[i].x, 7, geometry().height - 14, line);
    }

    void pointerRelease(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left || !localRect().contains(event.position))
            return;
        for (const Cell& cell : m_owner->cells(geometry().width)) {
            if (event.position.x >= cell.x && event.position.x < cell.x + cell.width) {
                m_owner->sortBy(cell.column);
                return;
            }
        }
    }

private:
    TrackTable* m_owner;
    std::vector<Label*> m_labels;
    Icon* m_arrow;
};

class TrackTable::Row : public View
{
public:
    explicit Row(TrackTable* owner)
        : m_owner(owner)
        , m_state(addChild<Icon>("rp-volume", 14))
        , m_cover(addChild<CoverView>(4))
        , m_online(addChild<IconButton>("add", kStateButton, 16))
        , m_like(addChild<LikeButton>(owner->m_player.library(), kLikeSize, kLikeIcon))
    {
        m_online->setName("track-state");
        m_online->onClicked = [this] {
            if (m_owner->onStateClicked)
                m_owner->onStateClicked(m_owner->m_tracks[m_row]);
        };
        m_like->setName("track-like");
        m_like->onChanged = [this] { updateLikeVisibility(); };
        m_like->setVisible(false);
        setTracksHover(true);
        for (Column column : owner->m_columns) {
            Label* label = addLabel(this);
            if (isRightAligned(column)) {
                label->setTextAlignment(Label::TextAlignment::Right);
                setTabular(label);
            }
            m_labels.push_back(label);
        }
    }

    void bind(size_t row)
    {
        m_row = row;
        const Track* track = m_owner->m_library.track(m_owner->m_tracks[row]);
        if (!track)
            return;
        const Track* current = m_owner->m_player.current();
        const bool playing = current && current->id == track->id;
        m_selected = m_owner->m_selection.contains(int(row));

        for (size_t i = 0; i < m_labels.size(); ++i) {
            Label* label = m_labels[i];
            const Column column = m_owner->m_columns[i];
            switch (column) {
            case Column::Number:
                label->setText(std::to_string(m_owner->m_trackNumbers ? track->number : int(row) + 1));
                label->setVisible(!playing);
                break;
            case Column::Title:
                label->setText(track->title);
                label->setWeight(playing ? 600 : 400);
                break;
            case Column::Duration: label->setText(track->duration > 0 ? core::formatTime(track->duration) : ""); break;
            case Column::Artist: label->setText(track->artist); break;
            case Column::Album: label->setText(track->album); break;
            case Column::Genre: label->setText(track->genre); break;
            }
            if (m_selected)
                label->setColor(ColorId::HighlightedText);
            else if (column == Column::Title)
                label->setColor(playing ? ColorRecipe(ColorId::Highlight) : ColorRecipe(ColorId::Text));
            else
                label->setColor(textAlpha(0.65));
        }
        m_cover->setVisible(m_owner->m_covers);
        if (m_owner->m_covers)
            m_cover->setAlbum(track->groupArtist(), track->album, track->cover);
        bindOnline(*track);
        m_like->setColors(m_selected ? ColorRecipe(ColorId::HighlightedText) : textAlpha(0.55),
                          m_selected ? ColorRecipe(ColorId::HighlightedText) : ColorRecipe(ColorId::Highlight));
        m_like->setTrack(track->id);
        updateLikeVisibility();
        m_state->setVisible(playing);
        m_state->setIconName(m_owner->m_player.isPlaying() ? "rp-volume" : "rp-pause");
        m_state->setColor(m_selected ? ColorId::HighlightedText : ColorId::Highlight);
        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

protected:
    void hoverChanged() override
    {
        m_rowHovered = isHovered();
        updateLikeVisibility();
        requestPaint();
    }

    void layout() override
    {
        const std::vector<Cell> cells = m_owner->cells(geometry().width);
        for (size_t i = 0; i < cells.size(); ++i) {
            const Cell& cell = cells[i];
            double x = cell.x + kCellPadding;
            double right = cell.x + cell.width - kCellPadding;
            if (cell.column == Column::Title) {
                if (m_owner->m_covers) {
                    m_cover->setGeometry({x, rounding::centeredStart(geometry().height, kCover), kCover, kCover});
                    x += kCover + 10;
                }
                if (m_online->isVisible()) {
                    right -= kStateButton;
                    m_online->setGeometry({right, rounding::centeredStart(geometry().height, kStateButton), kStateButton, kStateButton});
                    right -= 4;
                }
                // El corazón tiene siempre el mismo sitio en la columna, aunque
                // se oculte sin el puntero encima; el título no baila al pasar.
                const double likeX = right - kLikeSize;
                m_like->setGeometry({likeX, rounding::centeredStart(geometry().height, kLikeSize), kLikeSize, kLikeSize});
                right = std::max(x, likeX - 4);
            }
            placeLabel(m_labels[i], x, 0, right - x, geometry().height);
            if (cell.column == Column::Number)
                m_state->setGeometry({cell.x + cell.width - kCellPadding - 14,
                                      rounding::centeredStart(geometry().height, 14), 14, 14});
        }
    }

    void paint(Painter& painter) override
    {
        const RectF rect = localRect().adjusted(kSideMargin / 2, 0, -kSideMargin / 2, 0);
        if (m_selected)
            painter.fillRoundedRect(rect, 6, Theme::current().highlight);
        else if (m_row % 2 == 1)
            painter.fillRoundedRect(rect, 6, textAlphaColor(0.035));
    }

    void pointerPress(const PointerEvent& event) override
    {
        const size_t row = m_row;
        m_owner->setFocus(FocusReason::Mouse);
        if (event.button == MouseButton::Right) {
            if (!m_selected)
                m_owner->select(int(row));
            m_owner->showMenu(row, mapToWindow(event.position));
        } else if (event.button == MouseButton::Left) {
            if (event.modifiers & ControlModifier)
                m_owner->toggle(int(row));
            else if (event.modifiers & ShiftModifier)
                m_owner->selectRange(int(row));
            else if (event.clickCount == 2)
                m_owner->playRow(row);
            else
                m_owner->select(int(row));
        }
    }

private:
    void bindOnline(const Track& track)
    {
        m_online->setVisible(track.isOnline());
        if (!track.isOnline())
            return;
        const auto show = [this](const char* glyph, const char* tip) {
            m_online->setGlyph(glyph);
            m_online->setToolTip(tip);
        };
        if (!track.isSaved())
            show("add", i18n::tr("Guardar en la biblioteca"));
        else if (track.isDownloaded())
            show("downloaded", i18n::tr("Disponible sin conexión"));
        else if (track.offline)
            show("downloading", i18n::tr("Cancelar la descarga"));
        else
            show("cloud", i18n::tr("Descargar para escuchar sin conexión"));
        m_online->setColor(m_selected                               ? ColorRecipe(ColorId::HighlightedText)
                           : track.isDownloaded() || track.offline ? ColorRecipe(ColorId::Highlight)
                                                                   : textAlpha(0.55));
    }

    void updateLikeVisibility()
    {
        const bool visible = m_rowHovered || m_like->isLiked();
        if (m_like->isVisible() != visible)
            m_like->setVisible(visible);
    }

    TrackTable* m_owner;
    std::vector<Label*> m_labels;
    Icon* m_state;
    CoverView* m_cover;
    IconButton* m_online;
    LikeButton* m_like;
    size_t m_row = 0;
    bool m_selected = false;
    bool m_rowHovered = false;
};

TrackTable::TrackTable(const core::Library& library, core::Player& player, std::vector<Column> columns)
    : m_library(library)
    , m_player(player)
    , m_columns(std::move(columns))
    , m_list(addChild<ListView>())
    , m_backdrop(addChild<HeaderBackdrop>(m_list))
    , m_headerFill(addChild<HeaderFill>())
    , m_header(addChild<Header>(this))
    , m_empty(addLabel(this, 14))
{
    m_empty->setColor(textAlpha(0.5));
    m_empty->setTextAlignment(Label::TextAlignment::Center);
    m_empty->setText(i18n::tr("No hay canciones"));
    m_backdrop->setBaseColor(ColorRecipe(ColorId::SecondBackground));
    // La cabecera de columnas ya dibuja su propia línea inferior.
    m_backdrop->setSeparatorVisible(false);
    m_headerFill->setVisible(false);
    m_transparency = transparencyChanged().connect([this] {
        requestLayout();
        requestPaint();
    });
    m_list->setRowHeight(kRowHeight);
    m_list->setMargins({0, m_topInset + kHeaderHeight + 4, 0, PlayerBar::kListBottomInset});
    m_list->createItem = [this] { return std::make_unique<Row>(this); };
    m_list->bindItem = [this](View* item, size_t row) { static_cast<Row*>(item)->bind(row); };
}

TrackTable::~TrackTable() = default;

std::vector<TrackTable::Cell> TrackTable::cells(double width) const
{
    // Fijo para números; el resto se reparte según estos pesos.
    static constexpr std::array<double, kColumnCount> kFixed {44, 0, 82, 0, 0, 0};
    static constexpr std::array<double, kColumnCount> kWeight {0, 3, 0, 2, 2.2, 1.3};
    double weights = 0;
    double rest = width - 2 * kSideMargin;
    for (Column column : m_columns) {
        weights += kWeight[size_t(column)];
        rest -= kFixed[size_t(column)];
    }
    std::vector<Cell> cells;
    double x = kSideMargin;
    for (Column column : m_columns) {
        const double fixed = kFixed[size_t(column)];
        const double own = fixed > 0 ? fixed : std::floor(std::max(0.0, rest) * kWeight[size_t(column)] / weights);
        cells.push_back({column, x, own});
        x += own;
    }
    return cells;
}

void TrackTable::setTracks(std::vector<TrackId> tracks, bool keepPosition)
{
    const PointF position = keepPosition ? m_list->scrollPosition() : PointF {};
    m_source = std::move(tracks);
    if (!keepPosition) {
        m_selection.clear();
        m_cursor = m_anchor = -1;
    }
    applySort();
    m_list->setScrollPosition(position);
}

void TrackTable::setShowsCovers(bool shows)
{
    m_covers = shows;
    m_list->setRowHeight(shows ? kCoverRowHeight : kRowHeight);
    m_list->reload();
}

std::vector<TrackId> TrackTable::selectedTracks() const
{
    std::vector<TrackId> tracks;
    for (int row : m_selection)
        tracks.push_back(m_tracks[size_t(row)]);
    return tracks;
}

void TrackTable::setEmptyText(const std::string& text)
{
    m_empty->setText(text);
    requestLayout();
}

void TrackTable::refresh()
{
    m_list->reload();
}

void TrackTable::applySort()
{
    // La selección sigue a las canciones, no a las filas.
    const std::vector<TrackId> chosen = selectedTracks();
    const std::unordered_set<TrackId> selected(chosen.begin(), chosen.end());
    const TrackId cursor = m_cursor >= 0 ? m_tracks[size_t(m_cursor)] : 0;
    m_tracks = m_source;
    if (m_sortColumn == Column::Number) {
        if (m_descending)
            std::ranges::reverse(m_tracks);
    } else {
        const auto text = [this](const Track& track) {
            switch (m_sortColumn) {
            case Column::Artist: return core::foldText(track.artist);
            case Column::Album: return core::foldText(track.album);
            case Column::Genre: return core::foldText(track.genre);
            default: return core::foldText(track.title);
            }
        };
        // Las claves una sola vez: plegar el texto en cada comparación es caro.
        struct Keyed
        {
            TrackId id;
            std::string text;
            double duration;
        };
        std::vector<Keyed> keyed;
        keyed.reserve(m_tracks.size());
        for (TrackId id : m_tracks) {
            if (const Track* track = m_library.track(id))
                keyed.push_back({id, m_sortColumn == Column::Duration ? std::string() : text(*track), track->duration});
        }
        std::ranges::stable_sort(keyed, [this](const Keyed& a, const Keyed& b) {
            const Keyed& first = m_descending ? b : a;
            const Keyed& second = m_descending ? a : b;
            return m_sortColumn == Column::Duration ? first.duration < second.duration : first.text < second.text;
        });
        m_tracks.clear();
        for (const Keyed& entry : keyed)
            m_tracks.push_back(entry.id);
    }
    m_selection.clear();
    m_cursor = -1;
    for (size_t row = 0; row < m_tracks.size(); ++row) {
        if (selected.contains(m_tracks[row]))
            m_selection.insert(int(row));
        if (m_tracks[row] == cursor)
            m_cursor = int(row);
    }
    m_anchor = m_cursor;
    m_list->setRowCount(m_tracks.size());
    m_list->reload();
    m_empty->setVisible(m_tracks.empty());
    m_header->requestLayout();
}

void TrackTable::sortBy(Column column)
{
    m_descending = column == m_sortColumn && !m_descending;
    m_sortColumn = column;
    applySort();
}

void TrackTable::setSelection(std::set<int> rows, int cursor)
{
    m_cursor = cursor;
    if (rows == m_selection)
        return;
    m_selection = std::move(rows);
    m_list->reload();
}

void TrackTable::select(int row)
{
    if (m_tracks.empty())
        return;
    row = std::clamp(row, 0, int(m_tracks.size()) - 1);
    m_anchor = row;
    setSelection({row}, row);
}

void TrackTable::selectRange(int row)
{
    if (m_tracks.empty())
        return;
    row = std::clamp(row, 0, int(m_tracks.size()) - 1);
    if (m_anchor < 0)
        m_anchor = row;
    std::set<int> rows;
    for (int i = std::min(m_anchor, row); i <= std::max(m_anchor, row); ++i)
        rows.insert(rows.end(), i);
    setSelection(std::move(rows), row);
}

void TrackTable::toggle(int row)
{
    std::set<int> rows = m_selection;
    if (!rows.erase(row))
        rows.insert(row);
    m_anchor = row;
    setSelection(std::move(rows), row);
}

void TrackTable::selectAll()
{
    std::set<int> rows;
    for (int i = 0; i < int(m_tracks.size()); ++i)
        rows.insert(rows.end(), i);
    setSelection(std::move(rows), m_cursor);
}

void TrackTable::playRow(size_t row)
{
    if (!onPlay || !onPlay(m_tracks[row]))
        m_player.play(m_tracks, row);
}

void TrackTable::showMenu(size_t row, PointF windowPosition)
{
    m_menu = std::make_unique<Menu>();
    m_menu->addItem(i18n::tr("Reproducir"), [this, row] {
        if (row < m_tracks.size())
            playRow(row);
    });
    m_menu->addItem(i18n::tr("Reproducir en modo aleatorio"), [this] { m_player.playShuffled(m_tracks); });
    if (onMenu)
        onMenu(*m_menu, selectedTracks());
    m_menu->popup(window(), windowPosition);
}

void TrackTable::pointerPress(const PointerEvent&)
{
    setFocus(FocusReason::Mouse);
}

bool TrackTable::keyPress(const KeyEvent& event)
{
    if (m_tracks.empty())
        return false;
    if (event.modifiers == ControlModifier && event.key == key::letter('a')) {
        selectAll();
        return true;
    }
    const bool extends = event.modifiers == ShiftModifier;
    if (event.modifiers != NoModifier && !extends)
        return false;
    const int page = std::max(1, int(m_list->geometry().height / m_list->rowHeight()) - 1);
    int row = m_cursor;
    switch (event.key) {
    case key::Up: row = m_cursor - 1; break;
    case key::Down: row = m_cursor + 1; break;
    case key::PageUp: row = m_cursor - page; break;
    case key::PageDown: row = m_cursor + page; break;
    case key::Home: row = 0; break;
    case key::End: row = int(m_tracks.size()) - 1; break;
    case key::Return:
    case key::KeypadEnter:
        if (m_cursor < 0)
            return false;
        playRow(size_t(m_cursor));
        return true;
    case key::Delete:
        if (m_selection.empty() || !onDelete)
            return false;
        onDelete(selectedTracks());
        return true;
    default: return false;
    }
    if (extends)
        selectRange(row);
    else
        select(row);
    m_list->scrollToRow(size_t(m_cursor));
    return true;
}

void TrackTable::setTopInset(double inset)
{
    inset = std::max(0.0, inset);
    if (inset == m_topInset)
        return;
    m_topInset = inset;
    m_list->setMargins({0, m_topInset > 0 ? m_topInset + kHeaderHeight + 4 : 4, 0, PlayerBar::kListBottomInset});
    requestLayout();
}

void TrackTable::layout()
{
    const double width = geometry().width;
    const double height = geometry().height;
    if (m_topInset > 0) {
        // Esmerilada, o lisa si el escritorio pide reducir la transparencia.
        const bool reduced = reduceTransparency();
        m_backdrop->setVisible(!reduced);
        m_headerFill->setVisible(reduced);
        m_backdrop->setGeometry({0, 0, width, m_topInset + kHeaderHeight});
        m_headerFill->setGeometry({0, 0, width, m_topInset + kHeaderHeight});
        m_header->setGeometry({0, m_topInset, width, kHeaderHeight});
        m_list->setGeometry({0, 0, width, height});
        placeLabel(m_empty, 0, m_topInset + kHeaderHeight, width,
                   std::min(160.0, std::max(0.0, height - m_topInset - kHeaderHeight)));
    } else {
        m_backdrop->setVisible(false);
        m_headerFill->setVisible(false);
        m_header->setGeometry({0, 0, width, kHeaderHeight});
        m_list->setGeometry({0, kHeaderHeight, width, std::max(0.0, height - kHeaderHeight)});
        placeLabel(m_empty, 0, kHeaderHeight, width, std::min(160.0, std::max(0.0, height - kHeaderHeight)));
    }
}

} // namespace views
