#include "views/browserpage.h"
#include "views/transparency.h"

#include "i18n.h"
#include "views/playerbar.h"

#include "core/player.h"
#include "views/tracktable.h"

#include "ui/color_provider.h"
#include "ui/header_backdrop.h"
#include "ui/list_view.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace cutefish::ui;

namespace views {

class BrowserPage::Row : public Clickable
{
public:
    Row()
        : m_name(addLabel(this))
        , m_count(addLabel(this, 11))
    {
        m_count->setTextAlignment(Label::TextAlignment::Right);
        setTabular(m_count);
    }

    void set(const std::string& name, size_t count, bool selected)
    {
        m_name->setText(name);
        m_count->setText(std::to_string(count));
        m_selected = selected;
        m_name->setColor(selected ? ColorRecipe(ColorId::Highlight) : ColorRecipe(ColorId::Text));
        m_name->setWeight(selected ? 600 : 400);
        m_count->setColor(textAlpha(0.5));
        requestLayout();
        requestPaint();
    }

protected:
    void layout() override
    {
        const double count = std::ceil(m_count->sizeHint().width);
        const double right = geometry().width - 18;
        placeLabel(m_count, right - count, 0, count, geometry().height);
        placeLabel(m_name, 20, 0, right - count - 28, geometry().height);
    }

    void paint(Painter& painter) override
    {
        const double alpha = m_pressed ? 0.1 : m_selected ? 0.07 : m_hovered ? 0.035 : 0;
        if (alpha > 0)
            painter.fillRoundedRect(localRect().adjusted(8, 1, -8, -1), 8, textAlphaColor(alpha));
    }

private:
    Label* m_name;
    Label* m_count;
    bool m_selected = false;
};

BrowserPage::BrowserPage(const core::Library& library, core::Player& player, Field field)
    : m_library(library)
    , m_field(field)
    , m_list(addChild<ListView>())
    , m_backdrop(addChild<HeaderBackdrop>(m_list))
    , m_headerFill(addChild<HeaderFill>())
    , m_table(addChild<TrackTable>(library, player,
                                   field == Field::Artist
                                           ? std::vector<Column> {Column::Number, Column::Title, Column::Duration, Column::Album}
                                           : std::vector<Column> {Column::Number, Column::Title, Column::Duration,
                                                                  Column::Artist, Column::Album}))
{
    m_backdrop->setBaseColor(ColorRecipe(ColorId::SecondBackground));
    m_headerFill->setVisible(false);
    m_transparency = transparencyChanged().connect([this] {
        requestLayout();
        requestPaint();
    });
    m_list->setRowHeight(36);
    m_list->setMargins({0, kWindowHeaderHeight + 4, 0, PlayerBar::kListBottomInset});
    m_list->createItem = [] { return std::make_unique<Row>(); };
    m_list->bindItem = [this](View* item, size_t row) {
        auto* view = static_cast<Row*>(item);
        view->set(m_groups[row].name, m_groups[row].tracks.size(), row == m_selected);
        view->onClicked = [this, row] { select(row, false); };
        view->onMenu = [this, row](PointF position) { onMenu(m_groups[row].tracks, position); };
    };
}

void BrowserPage::setTracks(const std::vector<core::TrackId>& tracks, bool keepPosition)
{
    const std::string previous = m_selected > 0 && m_selected < m_groups.size() ? m_groups[m_selected].name : std::string();
    std::map<std::string, Group> groups;
    for (core::TrackId id : tracks) {
        const core::Track* track = m_library.track(id);
        if (!track)
            continue;
        const std::string& name = m_field == Field::Artist ? track->artist : track->genre;
        Group& group = groups[core::foldText(name)];
        if (group.tracks.empty())
            group.name = name;
        group.tracks.push_back(id);
    }
    m_groups.clear();
    m_groups.push_back({i18n::tr("Todos"), tracks});
    size_t selected = 0;
    for (auto& [key, group] : groups) {
        if (!previous.empty() && group.name == previous)
            selected = m_groups.size();
        m_groups.push_back(std::move(group));
    }
    m_list->setRowCount(m_groups.size());
    select(selected, keepPosition);
}

void BrowserPage::select(size_t index, bool keepPosition)
{
    m_selected = index;
    m_list->reload();
    m_table->setTracks(m_groups[index].tracks, keepPosition);
}

double BrowserPage::listWidth() const
{
    return std::round(std::clamp(geometry().width * 0.28, 160.0, 260.0));
}

void BrowserPage::layout()
{
    const double left = listWidth();
    m_list->setGeometry({0, 0, left, geometry().height});
    m_backdrop->setGeometry({0, 0, left, kWindowHeaderHeight});
    m_headerFill->setGeometry({0, 0, left, kWindowHeaderHeight});
    const bool reduced = reduceTransparency();
    m_backdrop->setVisible(!reduced);
    m_headerFill->setVisible(reduced);
    m_table->setGeometry({left + 1, 0, std::max(0.0, geometry().width - left - 1), geometry().height});
}

void BrowserPage::paint(Painter& painter)
{
    painter.drawVerticalLine(listWidth(), 0, geometry().height, color(ColorId::Separator));
}

} // namespace views
