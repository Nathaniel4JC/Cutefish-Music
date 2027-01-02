#include "views/covergrid.h"
#include "views/transparency.h"

#include "ui/header_backdrop.h"
#include "ui/list_view.h"
#include "views/playerbar.h"
#include "ui/painter.h"

#include <algorithm>
#include <cmath>

using namespace cutefish::ui;

namespace views {

static constexpr double kMargin = 24;
static constexpr double kGap = 20;
static constexpr double kMinimumTile = 144;
static constexpr double kTextHeight = 48;
static constexpr double kCoverRadius = 8;

class CoverGrid::Tile : public Clickable
{
public:
    Tile()
        : m_cover(addChild<CoverView>(kCoverRadius))
        , m_title(addLabel(this, 0, 500))
        , m_subtitle(addLabel(this))
    {
        m_subtitle->setColor(textAlpha(0.6));
    }

    void setItem(const Item& item)
    {
        m_round = item.round;
        m_cover->setAlbum(item.subtitle, item.title, item.cover);
        m_title->setText(item.title);
        m_subtitle->setText(item.subtitle);
        for (Label* label : {m_title, m_subtitle})
            label->setTextAlignment(m_round ? Label::TextAlignment::Center : Label::TextAlignment::Left);
        requestLayout();
    }

protected:
    void layout() override
    {
        const double width = geometry().width;
        m_cover->setRadius(m_round ? width / 2 : kCoverRadius);
        m_cover->setGeometry({0, 0, width, width});
        placeLabel(m_title, 2, width + 6, width - 4, 18);
        placeLabel(m_subtitle, 2, width + 24, width - 4, 18);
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
    Label* m_subtitle;
    bool m_round = false;
};

class CoverGrid::TileRow : public View
{
public:
    explicit TileRow(CoverGrid* owner)
        : m_owner(owner)
    {
    }

    void bind(size_t row)
    {
        const size_t first = row * m_owner->m_columns;
        const size_t count = std::min(m_owner->m_columns, m_owner->m_items.size() - first);
        while (m_tiles.size() < count)
            m_tiles.push_back(addChild<Tile>());
        for (size_t i = 0; i < m_tiles.size(); ++i) {
            m_tiles[i]->setVisible(i < count);
            if (i >= count)
                continue;
            const size_t index = first + i;
            m_tiles[i]->setItem(m_owner->m_items[index]);
            m_tiles[i]->onClicked = [this, index] { m_owner->onOpened(index); };
            m_tiles[i]->onMenu = [this, index](PointF position) {
                if (m_owner->onMenu)
                    m_owner->onMenu(index, position);
            };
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
    CoverGrid* m_owner;
    std::vector<Tile*> m_tiles;
};

CoverGrid::CoverGrid()
    : m_list(addChild<ListView>())
    , m_backdrop(addChild<HeaderBackdrop>(m_list))
    , m_headerFill(addChild<HeaderFill>())
    , m_empty(addLabel(this, 14))
{
    m_empty->setColor(textAlpha(0.5));
    m_empty->setTextAlignment(Label::TextAlignment::Center);
    m_backdrop->setBaseColor(ColorRecipe(ColorId::SecondBackground));
    m_headerFill->setVisible(false);
    m_transparency = transparencyChanged().connect([this] {
        requestLayout();
        requestPaint();
    });
    m_list->setMargins({0, m_topInset + 12, 0, PlayerBar::kListBottomInset});
    m_list->setSpacing(14);
    m_list->createItem = [this] { return std::make_unique<TileRow>(this); };
    m_list->bindItem = [this](View* item, size_t row) { static_cast<TileRow*>(item)->bind(row); };
}

void CoverGrid::setTopInset(double inset)
{
    inset = std::max(0.0, inset);
    if (inset == m_topInset)
        return;
    m_topInset = inset;
    m_list->setMargins({0, m_topInset > 0 ? m_topInset + 12 : 12, 0, PlayerBar::kListBottomInset});
    requestLayout();
}

void CoverGrid::setEmptyText(const std::string& text)
{
    m_empty->setText(text);
    requestLayout();
}

double CoverGrid::tileWidth() const
{
    const double inner = geometry().width - 2 * kMargin - double(m_columns - 1) * kGap;
    return std::max(1.0, std::floor(inner / double(m_columns)));
}

void CoverGrid::setItems(std::vector<Item> items, bool keepPosition)
{
    const PointF position = keepPosition ? m_list->scrollPosition() : PointF {};
    // Vacía primero: ninguna fila queda apuntando a los datos de antes.
    m_list->setRowCount(0);
    m_items = std::move(items);
    m_empty->setVisible(m_items.empty());
    m_list->setRowCount((m_items.size() + m_columns - 1) / m_columns);
    m_list->setScrollPosition(position);
    m_list->reload();
}

void CoverGrid::layout()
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
    // La cabecera fija: esmerilada, o lisa si se reduce la transparencia.
    const bool frosted = m_topInset > 0;
    const bool reduced = reduceTransparency();
    m_backdrop->setVisible(frosted && !reduced);
    m_headerFill->setVisible(frosted && reduced);
    if (frosted) {
        m_backdrop->setGeometry({0, 0, width, m_topInset});
        m_headerFill->setGeometry({0, 0, width, m_topInset});
    }
    if (reflow) {
        m_list->setRowCount((m_items.size() + m_columns - 1) / m_columns);
        m_list->reload();
    }
    placeLabel(m_empty, 0, m_topInset, width, std::min(200.0, std::max(0.0, geometry().height - m_topInset)));
}

} // namespace views
