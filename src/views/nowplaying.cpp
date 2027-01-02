#include "views/nowplaying.h"
#include "views/transparency.h"

#include "i18n.h"

#include "core/player.h"
#include "version.h"

#include "base/event_loop.h"
#include "ui/application.h"
#include "ui/cell_layout.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/theme.h"

#include <algorithm>
#include <cmath>

using namespace cutefish::ui;

namespace views {

static constexpr double kBarIcon = 16;
static constexpr double kBarGap = 5;
static constexpr double kBarMargin = 6;
static constexpr double kBarTitleWidth = 160;
static constexpr double kMenuTitleWidth = 240;

PlayerMenu::PlayerMenu(core::Player& player)
    : m_player(player)
    , m_title(m_menu.addItem({}, {}))
    , m_play(m_menu.addItem(i18n::tr("Reproducir"), [this] { m_player.togglePlaying(); }))
    , m_next(m_menu.addItem(i18n::tr("Siguiente"), [this] { m_player.next(); }))
    , m_previous(m_menu.addItem(i18n::tr("Anterior"), [this] { m_player.previous(); }))
{
    m_menu.setItemEnabled(m_title, false);
    m_menu.setItemMaximumWidth(m_title, kMenuTitleWidth);
    m_changed = player.changed.connect([this] { refresh(); });
    refresh();
}

void PlayerMenu::refresh()
{
    const core::Track* track = m_player.current();
    m_menu.setItemVisible(m_title, track != nullptr);
    if (track)
        m_menu.setItemText(m_title, track->artist.empty() ? track->title : track->title + " — " + track->artist);
    m_menu.setItemText(m_play, m_player.isPlaying() ? i18n::tr("Pausar") : i18n::tr("Reproducir"));
    for (const size_t index : {m_play, m_next, m_previous})
        m_menu.setItemEnabled(index, track != nullptr);
    m_menu.itemsChanged();
}

NowPlayingLabel::NowPlayingLabel()
    : m_icon(addChild<Icon>("rp-song", kBarIcon))
    , m_title(addLabel(this))
{
    setName("now-playing");
}

void NowPlayingLabel::set(const std::string& title, bool playing)
{
    m_title->setText(title);
    m_icon->setIconName(playing ? "rp-song" : "rp-pause");
    setToolTip(title);
    requestLayout();
}

void NowPlayingLabel::setColor(Color color)
{
    m_icon->setColor(ColorRecipe(color));
    m_title->setColor(ColorRecipe(color));
}

double NowPlayingLabel::preferredWidth() const
{
    return 2 * kBarMargin + kBarIcon + kBarGap + std::min(kBarTitleWidth, std::ceil(m_title->sizeHint().width));
}

void NowPlayingLabel::layout()
{
    const double height = geometry().height;
    m_icon->setGeometry({kBarMargin, rounding::centeredStart(height, kBarIcon), kBarIcon, kBarIcon});
    const double x = kBarMargin + kBarIcon + kBarGap;
    placeLabel(m_title, x, 0, std::max(0.0, geometry().width - x - kBarMargin), height);
}

NowPlayingPanel::NowPlayingPanel(core::Player& player)
    : m_player(player)
    , m_cover(addChild<CoverView>(10))
    , m_title(addLabel(this, 14, 600))
    , m_artist(addLabel(this, 12))
    , m_elapsed(addLabel(this, 11))
    , m_remaining(addLabel(this, 11))
    , m_seek(addChild<SeekBar>())
    , m_previous(addChild<IconButton>("previous", 36, 22))
    , m_play(addChild<IconButton>("play", 44, 28))
    , m_next(addChild<IconButton>("next", 36, 22))
{
    m_cover->setName("panel-cover");
    m_title->setName("panel-title");
    m_artist->setName("panel-artist");
    m_seek->setName("panel-seek");
    m_previous->setName("panel-previous");
    m_play->setName("panel-play");
    m_next->setName("panel-next");
    m_remaining->setTextAlignment(Label::TextAlignment::Right);
    for (Label* label : {m_artist, m_elapsed, m_remaining})
        label->setColor(textAlpha(0.65));
    for (Label* label : {m_elapsed, m_remaining})
        setTabular(label);

    m_previous->onClicked = [this] { m_player.previous(); };
    m_play->onClicked = [this] { m_player.togglePlaying(); };
    m_next->onClicked = [this] { m_player.next(); };
    m_seek->onSeek = [this](double seconds) { m_player.seek(seconds); };
    m_seek->onDragged = [this] { refreshTime(); };

    m_changed = player.changed.connect([this] { refresh(); });
    m_positionChanged = player.positionChanged.connect([this] { refreshTime(); });
    m_transparency = transparencyChanged().connect([this] {
        if (Window* w = window()) {
            if (reduceTransparency()) {
                w->setBackgroundGlass(std::nullopt);
                w->setBackgroundBlur({}, 0);
            } else if (w->backgroundGlassAvailable()) {
                w->setBackgroundBlur({0, 0, kSize.width, kSize.height}, kRadius);
            }
            requestPaint();
        }
    });
    refresh();
}

void NowPlayingPanel::refresh()
{
    const core::Track* track = m_player.current();
    for (Clickable* button : std::initializer_list<Clickable*> {m_previous, m_play, m_next})
        button->setEnabled(track != nullptr);
    m_play->setGlyph(m_player.isPlaying() ? "pause" : "play");
    m_cover->setAlbum(track ? track->groupArtist() : "", track ? track->album : "", track ? track->cover : "");
    m_title->setText(track ? track->title : i18n::tr("Nada en reproducción"));
    m_artist->setText(track ? track->artist : "");
    if (const core::TrackId id = track ? track->id : 0; id != m_track) {
        m_track = id;
        m_seek->reset();
    }
    refreshTime();
}

void NowPlayingPanel::refreshTime()
{
    const bool active = m_player.current() != nullptr;
    const double duration = m_player.duration();
    m_seek->set(m_player.position(), duration);
    const double shown = m_seek->shownPosition();
    m_elapsed->setText(active ? core::formatTime(shown) : "");
    m_remaining->setText(active ? "-" + core::formatTime(duration - std::floor(shown)) : "");
}

void NowPlayingPanel::layout()
{
    static constexpr double kPadding = 18;
    static constexpr double kCover = 112;
    static constexpr double kCoverGap = 18;
    static constexpr double kTime = 38;
    static constexpr double kRemaining = 42;
    const double width = geometry().width;
    const double right = width - kPadding;
    m_cover->setGeometry({kPadding, kPadding, kCover, kCover});
    const double text = kPadding + kCover + kCoverGap;
    const double textWidth = std::max(0.0, right - text);
    placeLabel(m_title, text, 14, textWidth, 24);
    placeLabel(m_artist, text, 40, textWidth, 20);
    placeLabel(m_elapsed, text, 72, kTime, 16);
    placeLabel(m_remaining, right - kRemaining, 72, kRemaining, 16);
    const double timeGap = 8;
    m_seek->setGeometry({text + kTime + timeGap, 72,
                         std::max(0.0, textWidth - kTime - kRemaining - 2 * timeGap - 4), 16});
    const double middle = std::round(text + textWidth / 2);
    m_previous->setGeometry({middle - 22 - 12 - 36, 96, 36, 36});
    m_play->setGeometry({middle - 22, 92, 44, 44});
    m_next->setGeometry({middle + 22 + 12, 96, 36, 36});
}

void NowPlayingPanel::paint(Painter& painter)
{
    // Con el cristal del compositor, el panel no lleva fondo propio. Si el
    // escritorio pide reducir la transparencia, un fondo liso del tema.
    if (reduceTransparency() || !m_glass.update(*window())) {
        if (reduceTransparency())
            window()->setBackgroundGlass(std::nullopt);
        painter.fillRoundedRect(localRect(), kRadius, Theme::current().secondBackground);
    }
}

NowPlayingItem::NowPlayingItem(core::Player& player)
    : m_player(player)
    , m_menu(player)
{
    Menu& menu = m_menu.menu();
    menu.addSeparator();
    menu.addItem(std::string(i18n::tr("Abrir ")) + version::kName, [this] { onOpenApplication(); });
    menu.addItem(i18n::tr("Salir"), [] { Application::instance()->quit(); });
    m_changed = player.changed.connect([this] { refresh(); });
    refresh();
}

void NowPlayingItem::later(std::function<void()> task)
{
    Application::instance()->loop().post([alive = std::weak_ptr<char>(m_alive), task = std::move(task)] {
        if (!alive.expired())
            task();
    });
}

void NowPlayingItem::create()
{
    m_item = std::make_unique<StatusItem>();
    m_item->setIdentifier("reproduciendo");
    auto label = std::make_unique<NowPlayingLabel>();
    m_label = label.get();
    m_label->onClicked = [this] { togglePanel(); };
    m_label->onMenu = [this](PointF position) { openMenu(position); };
    m_item->setContentView(std::move(label));
    m_label->setColor(m_item->foregroundColor());
    m_item->onAppearanceChanged = [this] { m_label->setColor(m_item->foregroundColor()); };
    m_item->onConfigured = [this] { updateWidth(); };
}

void NowPlayingItem::refresh()
{
    const core::Track* track = m_player.current();
    if (!track) {
        // La canción dejó de existir, como al quitarla de la biblioteca.
        if (m_item) {
            later([this] {
                if (m_player.current())
                    return;
                m_menu.menu().close();
                closePanelNow();
                m_label = nullptr;
                m_item.reset();
            });
        }
        return;
    }
    const bool isNew = !m_item;
    if (isNew)
        create();
    m_label->set(track->title, m_player.isPlaying());
    updateWidth();
    if (isNew)
        m_item->show();
}

void NowPlayingItem::updateWidth()
{
    double width = m_label->preferredWidth();
    // Más ancho no se mostraría.
    if (m_item->maximumWidth() > 0)
        width = std::min(width, std::floor(m_item->maximumWidth()));
    if (width != m_item->width())
        m_item->setWidth(width);
}

void NowPlayingItem::togglePanel()
{
    // El menú contextual y el mini reproductor nunca se muestran a la vez.
    if (m_menu.menu().isOpen()) {
        m_menu.menu().close();
        // El menú destruye su ventana al siguiente turno; después se abre el panel.
        later([this] {
            if (m_item && m_player.current() && !m_menu.menu().isOpen())
                showPanel();
        });
        return;
    }
    if (m_panel) {
        closePanelNow();
        return;
    }
    showPanel();
}

void NowPlayingItem::openMenu(PointF position)
{
    closePanelNow();
    if (!m_menu.menu().isOpen() && m_item)
        m_menu.menu().popup(&m_item->window(), position);
}

void NowPlayingItem::showPanel()
{
    if (!m_item || m_panel)
        return;
    auto panel = std::shared_ptr<Window>(new Window(&m_item->window(), m_item->popupPlacement(4)));
    PopupGlass::prepare(*panel);
    panel->resize(NowPlayingPanel::kSize);
    if (!reduceTransparency())
        panel->setBackgroundBlur({0, 0, NowPlayingPanel::kSize.width, NowPlayingPanel::kSize.height}, NowPlayingPanel::kRadius);
    panel->setContentView(std::make_unique<NowPlayingPanel>(m_player));
    panel->onCloseRequested = [this] { closePanel(); };
    panel->addShortcut(NoModifier, key::Escape, [this] { closePanel(); });
    panel->addShortcut(NoModifier, key::Space, [this] { m_player.togglePlaying(); });
    m_panel = std::move(panel);
    m_panel->show();
}

void NowPlayingItem::closePanel()
{
    if (!m_panel)
        return;
    // Su propio evento sigue en curso: se suelta al terminar.
    std::shared_ptr<Window> closing = std::move(m_panel);
    later([closing = std::move(closing)]() mutable { closing.reset(); });
}

void NowPlayingItem::closePanelNow()
{
    if (!m_panel)
        return;
    std::shared_ptr<Window> closing = std::move(m_panel);
    closing.reset();
}

} // namespace views
