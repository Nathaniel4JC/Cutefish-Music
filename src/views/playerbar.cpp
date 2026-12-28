#include "views/playerbar.h"

#include "core/player.h"

#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/slider.h"
#include "ui/theme.h"

#include <algorithm>
#include <cmath>

using namespace cutefish::ui;

namespace views {

static constexpr double kMargin = 16;
static constexpr double kPlateHeight = 64;
static constexpr double kTransportWidth = 36 + 6 + 44 + 6 + 36;
static constexpr double kVolumeWidth = 96;
static constexpr double kRightWidth = 32 + 2 + 32 + 10 + 32 + 2 + kVolumeWidth;

SeekBar::SeekBar()
{
    setTouchBehavior(TouchBehavior::Drag);
}

void SeekBar::set(double position, double duration)
{
    if (position == m_position && duration == m_duration)
        return;
    m_position = position;
    m_duration = duration;
    requestPaint();
}

void SeekBar::reset()
{
    m_dragging = false;
}

void SeekBar::paint(Painter& painter)
{
    const double width = geometry().width;
    const double top = rounding::centeredStart(geometry().height, 4);
    painter.fillRoundedRect({0, top, width, 4}, 2, textAlphaColor(0.14));
    if (m_duration <= 0)
        return;
    const double x = width * std::clamp(shownPosition() / m_duration, 0.0, 1.0);
    const Color accent = Theme::current().highlight;
    painter.fillRoundedRect({0, top, std::max(4.0, x), 4}, 2, accent);
    if (m_hovered || m_dragging)
        painter.fillEllipse({std::clamp(x - 6, 0.0, std::max(0.0, width - 12)), rounding::centeredStart(geometry().height, 12), 12, 12},
                            accent);
}

void SeekBar::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void SeekBar::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void SeekBar::dragTo(double x)
{
    m_dragPosition = geometry().width > 0 ? std::clamp(x / geometry().width, 0.0, 1.0) * m_duration : 0;
    requestPaint();
    onDragged();
}

void SeekBar::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left || m_duration <= 0)
        return;
    m_dragging = true;
    dragTo(event.position.x);
}

void SeekBar::pointerMove(const PointerEvent& event)
{
    if (m_dragging)
        dragTo(event.position.x);
}

void SeekBar::pointerRelease(const PointerEvent& event)
{
    if (!m_dragging)
        return;
    dragTo(event.position.x);
    m_dragging = false;
    onSeek(m_dragPosition);
}

// Sobre la carátula: al pasar el puntero muestra que se puede pulsar.
class PlayerBar::CoverButton : public Clickable
{
public:
    CoverButton()
        : m_icon(addChild<Icon>("rp-up", 22))
    {
        m_icon->setColor(ColorRecipe(Color {255, 255, 255, 255}));
        m_icon->setVisible(false);
        setCursorShape(CursorShape::Pointer);
    }

    void setOpen(bool open)
    {
        m_icon->setIconName(open ? "rp-down" : "rp-up");
        setToolTip(open ? "Ocultar la letra" : "Ver la letra");
    }

protected:
    void layout() override
    {
        const double place = rounding::centeredStart(geometry().width, 22);
        m_icon->setGeometry({place, place, 22, 22});
    }

    void paint(Painter& painter) override
    {
        if (isEnabled() && (m_hovered || m_pressed))
            painter.fillRoundedRect(localRect(), 6, Color {0, 0, 0, uint8_t(m_pressed ? 150 : 110)});
    }

    void pointerEnter() override
    {
        Clickable::pointerEnter();
        m_icon->setVisible(isEnabled());
    }

    void pointerLeave() override
    {
        Clickable::pointerLeave();
        m_icon->setVisible(false);
    }

private:
    Icon* m_icon;
};

PlayerBar::PlayerBar(core::Player& player)
    : m_player(player)
    , m_previous(addChild<IconButton>("previous", 36, 22))
    , m_play(addChild<IconButton>("play", 44, 28))
    , m_next(addChild<IconButton>("next", 36, 22))
    , m_cover(addChild<CoverView>(6))
    , m_coverButton(addChild<CoverButton>())
    , m_title(addLabel(this, 13, 600))
    , m_subtitle(addLabel(this, 12))
    , m_artistLink(addChild<LinkArea>())
    , m_elapsed(addLabel(this, 11))
    , m_remaining(addLabel(this, 11))
    , m_seek(addChild<SeekBar>())
    , m_shuffle(addChild<IconButton>("shuffle", 32, 18))
    , m_repeat(addChild<IconButton>("repeat", 32, 18))
    , m_mute(addChild<IconButton>("volume", 32, 18))
    , m_volume(addChild<Slider>())
{
    m_previous->setName("previous");
    m_play->setName("play");
    m_next->setName("next");
    m_shuffle->setName("shuffle");
    m_repeat->setName("repeat");
    m_mute->setName("mute");
    m_seek->setName("seek");
    m_coverButton->setName("cover");
    m_coverButton->setOpen(false);
    m_artistLink->setName("player-artist");
    m_artistLink->setToolTip("Ir al artista");
    m_artistLink->onClicked = [this] { onArtist(); };
    m_coverButton->onClicked = [this] { onCover(); };
    m_previous->setToolTip("Anterior");
    m_next->setToolTip("Siguiente");
    m_shuffle->setToolTip("Aleatorio");

    for (Label* label : {m_title, m_subtitle})
        label->setTextAlignment(Label::TextAlignment::Center);
    m_remaining->setTextAlignment(Label::TextAlignment::Right);
    for (Label* label : {m_subtitle, m_elapsed, m_remaining})
        label->setColor(textAlpha(0.6));
    for (Label* label : {m_elapsed, m_remaining})
        setTabular(label);

    m_previous->onClicked = [this] { m_player.previous(); };
    m_play->onClicked = [this] { m_player.togglePlaying(); };
    m_next->onClicked = [this] { m_player.next(); };
    m_shuffle->onClicked = [this] { m_player.setShuffle(!m_player.shuffle()); };
    m_repeat->onClicked = [this] { m_player.cycleRepeat(); };
    m_mute->onClicked = [this] { toggleMute(); };
    m_seek->onSeek = [this](double seconds) { m_player.seek(seconds); };
    m_seek->onDragged = [this] { refreshTime(); };
    m_volume->setRange(0, 1);
    m_volume->onMoved = [this](double value) { m_player.setVolume(value); };

    m_changed = player.changed.connect([this] { refresh(); });
    m_positionChanged = player.positionChanged.connect([this] { refreshTime(); });
    refresh();
}

void PlayerBar::setLyricsOpen(bool open)
{
    m_coverButton->setOpen(open);
}

void PlayerBar::toggleMute()
{
    if (m_player.volume() > 0) {
        m_volumeBeforeMute = m_player.volume();
        m_player.setVolume(0);
    } else {
        m_player.setVolume(m_volumeBeforeMute);
    }
}

void PlayerBar::refresh()
{
    const core::Track* track = m_player.current();
    for (IconButton* button : {m_previous, m_play, m_next})
        button->setEnabled(track != nullptr);
    m_coverButton->setEnabled(track != nullptr);
    m_artistLink->setVisible(track && !track->groupArtist().empty());
    m_play->setGlyph(m_player.isPlaying() ? "pause" : "play");
    m_play->setToolTip(m_player.isPlaying() ? "Pausar" : "Reproducir");
    m_shuffle->setChecked(m_player.shuffle());
    m_repeat->setGlyph(m_player.repeat() == core::Repeat::One ? "repeat-one" : "repeat");
    m_repeat->setChecked(m_player.repeat() != core::Repeat::Off);
    m_repeat->setToolTip(m_player.repeat() == core::Repeat::Off       ? "Repetir: no"
                                 : m_player.repeat() == core::Repeat::All ? "Repetir: todo"
                                                                          : "Repetir: una canción");
    m_mute->setGlyph(m_player.volume() > 0 ? "volume" : "muted");
    m_mute->setToolTip(m_player.volume() > 0 ? "Silenciar" : "Activar sonido");
    if (!m_volume->isPressed())
        m_volume->setValue(m_player.volume());

    if (track) {
        m_cover->setAlbum(track->groupArtist(), track->album, track->cover);
        m_title->setText(track->title);
        m_subtitle->setText(track->artist + (track->album.empty() ? "" : " — " + track->album));
    } else {
        m_cover->setAlbum({}, {}, {});
        m_title->setText("Nada en reproducción");
        m_subtitle->setText("Haz doble clic en una canción");
    }
    // Otra canción: lo que se arrastraba ya no existe.
    if (const core::TrackId id = track ? track->id : 0; id != m_track) {
        m_track = id;
        m_seek->reset();
    }
    refreshTime();
    requestLayout();
}

void PlayerBar::refreshTime()
{
    const core::Track* track = m_player.current();
    const double duration = m_player.duration();
    m_seek->set(m_player.position(), duration);
    const double shown = m_seek->shownPosition();
    m_elapsed->setText(track ? core::formatTime(shown) : "");
    // De los segundos enteros, para que ambos tiempos cambien a la vez.
    m_remaining->setText(track ? "-" + core::formatTime(duration - std::floor(shown)) : "");
}

RectF PlayerBar::plateRect() const
{
    // Las dos columnas laterales iguales dejan la canción en el centro.
    const double side = kMargin + std::max(kTransportWidth, kRightWidth) + 20;
    const double width = std::min(620.0, std::max(0.0, geometry().width - 2 * side));
    return {std::round((geometry().width - width) / 2), rounding::centeredStart(kHeight, kPlateHeight), width, kPlateHeight};
}

void PlayerBar::layout()
{
    const auto center = [](double size) { return rounding::centeredStart(kHeight, size); };
    double x = kMargin;
    m_previous->setGeometry({x, center(36), 36, 36});
    m_play->setGeometry({x + 42, center(44), 44, 44});
    m_next->setGeometry({x + 92, center(36), 36, 36});

    const RectF plate = plateRect();
    m_cover->setGeometry({plate.x + 8, plate.y + 8, 48, 48});
    m_coverButton->setGeometry(m_cover->geometry());
    const double left = plate.x + 8 + 48 + 12;
    const double right = plate.right() - 12;
    placeLabel(m_title, left, plate.y + 6, right - left, 18);
    placeLabel(m_subtitle, left, plate.y + 23, right - left, 17);
    m_artistLink->placeOver(m_subtitle, true);
    static constexpr double kTimeWidth = 48;
    const double timeY = plate.y + 41;
    placeLabel(m_elapsed, left, timeY, kTimeWidth, 16);
    placeLabel(m_remaining, right - kTimeWidth, timeY, kTimeWidth, 16);
    m_seek->setGeometry({left + kTimeWidth, timeY, std::max(0.0, right - left - 2 * kTimeWidth), 16});

    x = geometry().width - kMargin - kRightWidth;
    m_shuffle->setGeometry({x, center(32), 32, 32});
    m_repeat->setGeometry({x + 34, center(32), 32, 32});
    m_mute->setGeometry({x + 76, center(32), 32, 32});
    const double slider = std::ceil(m_volume->sizeHint().height);
    m_volume->setGeometry({x + 110, center(slider), kVolumeWidth, slider});
}

void PlayerBar::paint(Painter& painter)
{
    painter.fillRect(localRect(), Theme::current().secondBackground);
    painter.drawHorizontalLine(0, 0, geometry().width, color(ColorId::HeaderSeparator));
    // La "pantalla" de iTunes.
    painter.fillRoundedRect(plateRect(), 12, textAlphaColor(0.045));
}

} // namespace views
