#include "views/nowplaying.h"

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
    , m_cover(addChild<CoverView>(8))
    , m_title(addLabel(this, 14, 600))
    , m_artist(addLabel(this, 12))
    , m_elapsed(addLabel(this, 11))
    , m_remaining(addLabel(this, 11))
    , m_seek(addChild<SeekBar>())
    , m_previous(addChild<IconButton>("previous", 36, 22))
    , m_play(addChild<IconButton>("play", 44, 28))
    , m_next(addChild<IconButton>("next", 36, 22))
    , m_lyrics(addChild<ActionButton>("song", i18n::tr("Ver la letra"), false))
    , m_open(addChild<ActionButton>("up", i18n::tr("Abrir Music"), false))
{
    m_seek->setName("panel-seek");
    m_previous->setName("panel-previous");
    m_play->setName("panel-play");
    m_next->setName("panel-next");
    m_lyrics->setName("panel-lyrics");
    m_open->setName("panel-open");
    m_remaining->setTextAlignment(Label::TextAlignment::Right);
    for (Label* label : {m_artist, m_elapsed, m_remaining})
        label->setColor(textAlpha(0.65));
    for (Label* label : {m_elapsed, m_remaining})
        setTabular(label);

    m_previous->onClicked = [this] { m_player.previous(); };
    m_play->onClicked = [this] { m_player.togglePlaying(); };
    m_next->onClicked = [this] { m_player.next(); };
    m_lyrics->onClicked = [this] { onLyrics(); };
    m_open->onClicked = [this] { onOpenApplication(); };
    m_seek->onSeek = [this](double seconds) { m_player.seek(seconds); };
    m_seek->onDragged = [this] { refreshTime(); };

    m_changed = player.changed.connect([this] { refresh(); });
    m_positionChanged = player.positionChanged.connect([this] { refreshTime(); });
    refresh();
}

void NowPlayingPanel::refresh()
{
    const core::Track* track = m_player.current();
    for (Clickable* button : std::initializer_list<Clickable*> {m_previous, m_play, m_next, m_lyrics})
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
    static constexpr double kPadding = 16;
    static constexpr double kTime = 44;
    const double width = geometry().width;
    const double right = width - kPadding;
    m_cover->setGeometry({kPadding, kPadding, 64, 64});
    const double text = kPadding + 64 + 12;
    placeLabel(m_title, text, 26, right - text, 20);
    placeLabel(m_artist, text, 48, right - text, 18);
    placeLabel(m_elapsed, kPadding, 92, kTime, 16);
    placeLabel(m_remaining, right - kTime, 92, kTime, 16);
    m_seek->setGeometry({kPadding + kTime, 92, right - kPadding - 2 * kTime, 16});
    const double middle = std::round(width / 2);
    m_previous->setGeometry({middle - 22 - 12 - 36, 120, 36, 36});
    m_play->setGeometry({middle - 22, 116, 44, 44});
    m_next->setGeometry({middle + 22 + 12, 120, 36, 36});
    const double button = (right - kPadding - 8) / 2;
    m_lyrics->setGeometry({kPadding, 172, button, 32});
    m_open->setGeometry({kPadding + button + 8, 172, button, 32});
}

void NowPlayingPanel::paint(Painter& painter)
{
    // Con el cristal del compositor, el panel no lleva fondo propio.
    if (!m_glass.update(*window()))
        painter.fillRoundedRect(localRect(), kRadius, Theme::current().secondBackground);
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
    m_label->onMenu = [this](PointF position) { m_menu.menu().popup(&m_item->window(), position); };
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
                m_panel.reset();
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
    if (m_panel) {
        closePanel();
        return;
    }
    m_panel = std::make_unique<Window>(&m_item->window(), m_item->popupPlacement(4));
    PopupGlass::prepare(*m_panel);
    m_panel->resize(NowPlayingPanel::kSize);
    m_panel->setBackgroundBlur({0, 0, NowPlayingPanel::kSize.width, NowPlayingPanel::kSize.height}, NowPlayingPanel::kRadius);
    auto panel = std::make_unique<NowPlayingPanel>(m_player);
    panel->onLyrics = [this] {
        onLyrics();
        closePanel();
    };
    panel->onOpenApplication = [this] {
        onOpenApplication();
        closePanel();
    };
    m_panel->setContentView(std::move(panel));
    m_panel->onCloseRequested = [this] { closePanel(); };
    m_panel->addShortcut(NoModifier, key::Escape, [this] { closePanel(); });
    m_panel->addShortcut(NoModifier, key::Space, [this] { m_player.togglePlaying(); });
    m_panel->show();
}

void NowPlayingItem::closePanel()
{
    later([this] { m_panel.reset(); });
}

} // namespace views
