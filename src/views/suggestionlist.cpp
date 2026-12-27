#include "views/suggestionlist.h"

#include "ui/cell_layout.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>

using namespace cutefish::ui;

namespace views {

static constexpr double kRowHeight = 32;
static constexpr double kPadding = 6;
static constexpr double kRadius = 12;
static constexpr double kShadow = 12;
static constexpr size_t kMaximum = 8;

bool SuggestingField::keyPress(const KeyEvent& event)
{
    return (onKey && onKey(event)) || SearchField::keyPress(event);
}

static bool continues(const std::string& text, const std::string& typed)
{
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
    return text.size() > typed.size() && std::ranges::equal(typed, text.substr(0, typed.size()), {}, lower, lower);
}

class SuggestionList::Row : public Clickable
{
public:
    Row(const std::string& typed, const std::string& text)
        : m_icon(addChild<Icon>("rp-search", 14))
        , m_label(addLabel(this))
    {
        setName("suggestion");
        m_icon->setColor(textAlpha(0.5));
        Label::Span written, missing;
        if (continues(text, typed)) {
            written.text = text.substr(0, typed.size());
            missing.text = text.substr(typed.size());
            missing.weight = 600;
        } else {
            written.text = text;
        }
        m_label->setSpans({written, missing});
    }

    void setSelected(bool selected)
    {
        m_selected = selected;
        requestPaint();
    }

protected:
    void layout() override
    {
        const double height = geometry().height;
        m_icon->setGeometry({12, rounding::centeredStart(height, 14), 14, 14});
        placeLabel(m_label, 36, 0, geometry().width - 36 - 12, height);
    }

    void paint(Painter& painter) override
    {
        const double alpha = m_pressed || m_selected ? 0.1 : m_hovered ? 0.05 : 0;
        if (alpha > 0)
            painter.fillRoundedRect(localRect(), 8, textAlphaColor(alpha));
    }

private:
    Icon* m_icon;
    Label* m_label;
    bool m_selected = false;
};

void SuggestionList::set(const std::string& typed, const std::vector<std::string>& texts)
{
    for (Row* row : m_rows)
        takeChild(row);
    m_rows.clear();
    m_typed = typed;
    m_texts.assign(texts.begin(), texts.begin() + long(std::min(texts.size(), kMaximum)));
    m_selected = -1;
    for (const std::string& text : m_texts) {
        m_rows.push_back(addChild<Row>(typed, text));
        m_rows.back()->onClicked = [this, text] { onChosen(text); };
    }
    requestLayout();
}

const std::string& SuggestionList::move(int step)
{
    const int count = int(m_rows.size());
    // El lugar -1 es lo escrito.
    m_selected = (m_selected + 1 + step + count + 1) % (count + 1) - 1;
    for (int i = 0; i < count; ++i)
        m_rows[size_t(i)]->setSelected(i == m_selected);
    return m_selected < 0 ? m_typed : m_texts[size_t(m_selected)];
}

double SuggestionList::height() const
{
    return 2 * kPadding + kRowHeight * double(m_rows.size());
}

RectF SuggestionList::visualRect() const
{
    const double reach = Painter::shadowReach(kShadow);
    return localRect().adjusted(-reach, -reach, reach, reach + 4);
}

void SuggestionList::layout()
{
    double y = kPadding;
    for (Row* row : m_rows) {
        row->setGeometry({kPadding, y, geometry().width - 2 * kPadding, kRowHeight});
        y += kRowHeight;
    }
}

void SuggestionList::paint(Painter& painter)
{
    painter.drawShadow(localRect(), kRadius, kShadow, Color {0, 0, 0, 60}, {0, 4});
    painter.fillRoundedRect(localRect(), kRadius, Theme::current().secondBackground);
    painter.strokeRoundedRect(localRect(), kRadius, textAlphaColor(0.12));
}

} // namespace views
