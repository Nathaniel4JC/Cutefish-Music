#include "views/sidebar.h"

#include "i18n.h"
#include "views/transparency.h"

#include "views/suggestionlist.h"

#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/scroll_view.h"
#include "ui/theme.h"
#include "ui/window.h"

using namespace cutefish::ui;

namespace views {

static constexpr double kRowHeight = 32;
static constexpr double kRowSpacing = 2;
static constexpr double kTitleHeight = 30;
static constexpr double kInset = 8;

// El buscador de la barra lateral: la píldora del toolkit a 28 de alto, con
// los glifos a 8 de los extremos y a 4 del texto, como en Configuración.
class SidebarSearchField : public SuggestingField
{
public:
    SidebarSearchField()
        : SuggestingField(i18n::tr("Buscar"))
    {
        setIconMetrics(8, 4, 4);
        setFill(textAlpha(0.08));
    }

    SizeF sizeHint() const override { return {SearchField::sizeHint().width, SideBar::kSearchHeight}; }
};

class SideBarRow : public Clickable
{
public:
    SideBarRow(const std::string& glyph, const std::string& text)
        : m_icon(addChild<Icon>("rp-" + glyph, 18))
        , m_label(addLabel(this))
    {
        m_label->setText(text);
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        m_icon->setColor(selected ? std::optional<ColorRecipe>(ColorId::Highlight) : std::nullopt);
        m_label->setColor(selected ? std::optional<ColorRecipe>(ColorId::Highlight) : std::nullopt);
        requestPaint();
    }

protected:
    void layout() override
    {
        m_icon->setGeometry({10, rounding::centeredStart(geometry().height, 18), 18, 18});
        placeLabel(m_label, 38, 0, geometry().width - 38 - 8, geometry().height);
    }

    void paint(Painter& painter) override
    {
        const double alpha = m_pressed ? 0.1 : m_selected ? 0.07 : m_hovered ? 0.035 : 0;
        if (alpha > 0)
            painter.fillRoundedRect(localRect(), Theme::current().mediumRadius, textAlphaColor(alpha));
    }

private:
    Icon* m_icon;
    Label* m_label;
    bool m_selected = false;
};

class SideBar::Content : public View
{
public:
    explicit Content(SideBar* owner)
        : m_owner(owner)
        , m_libraryTitle(addTitle(i18n::tr("Biblioteca")))
        , m_onlineTitle(addTitle("YouTube"))
        , m_playlistsTitle(addTitle(i18n::tr("Listas")))
        , m_add(addChild<IconButton>("add", 24, 14))
    {
        m_add->setName("new-playlist");
        m_add->setToolTip(i18n::tr("Nueva lista"));
        m_add->onClicked = [this] { m_owner->onNewPlaylist(); };
        addRow("song", i18n::tr("Canciones"), {Section::Songs});
        addRow("album", i18n::tr("Álbumes"), {Section::Albums});
        addRow("artist", i18n::tr("Artistas"), {Section::Artists});
        addRow("genre", i18n::tr("Géneros"), {Section::Genres});
        addRow("recent", i18n::tr("Añadidas hace poco"), {Section::Recent});
        addRow("heart", i18n::tr("Favoritos"), {Section::Favourites});
        m_local = m_rows.size();
        addRow("online", i18n::tr("Buscar"), {Section::Online});
        m_rows.back().view->setName("online");
        addRow("library", i18n::tr("Tu biblioteca"), {Section::YouTubeAccount});
        m_rows.back().view->setName("youtube-account");
        m_rows.back().view->setVisible(false);
        m_accountIndex = m_rows.size() - 1;
        addRow("cloud", i18n::tr("Guardadas"), {Section::Saved});
        addRow("downloaded", i18n::tr("Descargadas"), {Section::Downloaded});
        m_fixed = m_rows.size();
    }

    void setOnlineVisible(bool visible)
    {
        if (visible == m_onlineVisible)
            return;
        m_onlineVisible = visible;
        m_onlineTitle->setVisible(visible);
        for (size_t i = m_local; i < m_fixed; ++i)
            m_rows[i].view->setVisible(visible && (i != m_accountIndex || m_accountVisible));
        requestLayout();
    }

    void setAccountVisible(bool visible)
    {
        if (visible == m_accountVisible)
            return;
        m_accountVisible = visible;
        if (m_accountIndex < m_rows.size())
            m_rows[m_accountIndex].view->setVisible(visible && m_onlineVisible);
        requestLayout();
    }

    void setPlaylists(const std::vector<core::Playlist>& playlists)
    {
        while (m_rows.size() > m_fixed) {
            takeChild(m_rows.back().view);
            m_rows.pop_back();
        }
        for (const core::Playlist& playlist : playlists) {
            addRow("playlist", playlist.name, {Section::Playlist, playlist.id});
            m_rows.back().view->onMenu = [this, id = playlist.id](PointF position) { m_owner->onPlaylistMenu(id, position); };
        }
        requestLayout();
    }

    void setCurrent(const Destination& destination)
    {
        for (const Row& row : m_rows)
            row.view->setSelected(row.destination == destination);
    }

    SizeF sizeHint() const override { return {0, place(false, 0)}; }

protected:
    void layout() override { place(true, geometry().width); }

private:
    struct Row
    {
        SideBarRow* view;
        Destination destination;
    };

    Label* addTitle(const std::string& text)
    {
        Label* title = addLabel(this, 0, 600);
        title->setText(text);
        title->setColor(textAlpha(0.6));
        return title;
    }

    void addRow(const std::string& glyph, const std::string& text, const Destination& destination)
    {
        auto* row = addChild<SideBarRow>(glyph, text);
        row->onClicked = [this, destination] { m_owner->onSelected(destination); };
        m_rows.push_back({row, destination});
    }

    double place(bool apply, double width) const
    {
        double y = 4;
        const auto title = [&](Label* label) {
            if (apply)
                placeLabel(label, kInset + 10, y, width - 2 * kInset - 48, kTitleHeight);
            y += kTitleHeight;
        };
        title(m_libraryTitle);
        const auto rows = [&](size_t first, size_t last) {
            for (size_t i = first; i < last; ++i) {
                // Las filas ocultas (la cuenta sin sesión) no dejan hueco.
                if (!m_rows[i].view->isVisible())
                    continue;
                if (apply)
                    m_rows[i].view->setGeometry({kInset, y, width - 2 * kInset, kRowHeight});
                y += kRowHeight + kRowSpacing;
            }
        };
        rows(0, m_local);
        if (m_onlineVisible) {
            y += 12;
            title(m_onlineTitle);
            rows(m_local, m_fixed);
        }
        y += 12;
        if (apply)
            m_add->setGeometry({width - kInset - 28, y + rounding::centeredStart(kTitleHeight, 24), 24, 24});
        title(m_playlistsTitle);
        rows(m_fixed, m_rows.size());
        return y + kInset;
    }

    SideBar* m_owner;
    Label* m_libraryTitle;
    Label* m_onlineTitle;
    Label* m_playlistsTitle;
    IconButton* m_add;
    std::vector<Row> m_rows;
    // Las filas de la biblioteca, y esas más las de YouTube.
    size_t m_local = 0;
    size_t m_fixed = 0;
    size_t m_accountIndex = 0;
    bool m_onlineVisible = true;
    bool m_accountVisible = false;
};

SideBar::SideBar(double headerHeight)
    : m_headerHeight(headerHeight)
    , m_search(addChild<SidebarSearchField>())
    , m_scroll(addChild<ScrollView>())
    , m_content(m_scroll->setContent<Content>(this))
{
    setName("sidebar");
    m_search->setName("search");
}

void SideBar::setPlaylists(const std::vector<core::Playlist>& playlists)
{
    m_content->setPlaylists(playlists);
}

void SideBar::setCurrent(const Destination& destination)
{
    m_content->setCurrent(destination);
}

void SideBar::setOnlineVisible(bool visible)
{
    m_content->setOnlineVisible(visible);
}

void SideBar::setAccountVisible(bool visible)
{
    m_content->setAccountVisible(visible);
}

void SideBar::layout()
{
    const double searchTop = m_headerHeight + kSearchTopMargin;
    m_search->setGeometry({kSearchInset, searchTop, std::max(0.0, geometry().width - 2 * kSearchInset), kSearchHeight});
    const double listTop = searchTop + kSearchHeight + kSearchSpacing;
    m_scroll->setGeometry({0, listTop, geometry().width, std::max(0.0, geometry().height - listTop)});
}

void SideBar::paint(Painter& painter)
{
    // Translúcida sobre el desenfoque del compositor, como en Archivos; con
    // la transparencia reducida, del color de fondo liso del tema.
    const Color background = Theme::current().background;
    painter.fillRect(localRect(), reduceTransparency() ? background : background.withAlpha(0.7));
    const double line = 1 / painter.scale();
    painter.fillRect({geometry().width - line, 0, line, geometry().height}, color(ColorId::HeaderSeparator));
}

} // namespace views
