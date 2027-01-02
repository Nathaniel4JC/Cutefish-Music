#include "views/playerbar.h"

#include "i18n.h"

#include "core/player.h"
#include "views/transparency.h"

#include "ui/cell_layout.h"
#include "ui/color_id.h"
#include "ui/color_provider.h"
#include "ui/frame_client.h"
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
static constexpr double kLikeSize = 32;
static constexpr double kLikeGap = 6;
static constexpr double kLeftWidth = kTransportWidth + kLikeGap + kLikeSize;
static constexpr double kVolumeWidth = 96;
static constexpr double kControlsWidth = 32 + 2 + 32 + 10 + 32;
static constexpr double kRightWidth = kControlsWidth + 2 + kVolumeWidth;
static constexpr double kColumnGap = 16;
// Por debajo de este ancho el control de volumen estorba: se oculta.
static constexpr double kVolumeThreshold = 600;
static constexpr double kShadowSigma = 5;
// Esquinas más redondeadas para el panel flotante y su desenfoque inferior.
static constexpr double kPanelRadius = 24;
// El desenfoque de los menús contextuales (popupGlass: sigma 4, saturación 2).
// setBackdrop usa sigma = desenfoque / 2, así que 8 da el mismo sigma 4.
static constexpr double kBackdropBlur = 8;
static constexpr double kBackdropSaturation = 2.0;
// El mismo velo que popupGlass: blanco esmerilado en claro, gris en oscuro.
static constexpr double kPanelTintAlpha = 0.6;
// El mismo velo, pero sobre un color liso, cuando se reduce la transparencia.
static constexpr Color kPanelOpaqueLight = Color::rgb(0xFBFBFD);
static constexpr Color kPanelOpaqueDark = Color::rgb(0x252528);
// En reposo el panel rodea el área central con el mismo margen por los cuatro lados.
static constexpr double kCollapsedPadding = (PlayerBar::kHeight - kPlateHeight) / 2;
// Radio interior concéntrico con el exterior: el hueco mide lo mismo en las esquinas.
static constexpr double kPlateRadius = kPanelRadius - kCollapsedPadding;
// La carátula va a 8 del borde de la placa; su radio es el de la placa menos
// ese hueco para que las esquinas guarden la misma distancia que los lados.
static constexpr double kCoverInset = 8;
static constexpr double kCoverSize = 48;
static constexpr double kCoverRadius = kPlateRadius - kCoverInset;
// Constante de tiempo del despliegue al pasar el puntero, en segundos.
static constexpr double kRevealTime = 0.07;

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
        setToolTip(open ? i18n::tr("Ocultar la letra") : i18n::tr("Ver la letra"));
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
            painter.fillRoundedRect(localRect(), kCoverRadius, Color {0, 0, 0, uint8_t(m_pressed ? 150 : 110)});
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

class PlayerBar::Revealer : public FrameClient
{
public:
    Revealer(Window* window, PlayerBar* owner)
        : FrameClient(window)
        , m_owner(owner)
    {
    }

    void wake()
    {
        if (!isTicking()) {
            m_last = 0;
            startTicking();
        }
    }

protected:
    void tick(uint64_t time) override
    {
        const double elapsed = m_last == 0 || time <= m_last ? 1.0 / 60 : double(time - m_last) / 1e9;
        m_last = time;
        const bool moving = m_owner->advance(1 - std::exp(-elapsed / kRevealTime));
        if (!moving)
            stopTicking();
    }

private:
    PlayerBar* m_owner;
    uint64_t m_last = 0;
};

PlayerBar::PlayerBar(core::Player& player)
    : m_player(player)
    , m_leftZone(addChild<View>())
    , m_rightZone(addChild<View>())
    , m_previous(m_leftZone->addChild<IconButton>("previous", 36, 22))
    , m_play(m_leftZone->addChild<IconButton>("play", 44, 28))
    , m_next(m_leftZone->addChild<IconButton>("next", 36, 22))
    , m_like(m_leftZone->addChild<LikeButton>(player.library(), kLikeSize, 18))
    , m_cover(addChild<CoverView>(kCoverRadius))
    , m_coverButton(addChild<CoverButton>())
    , m_title(addLabel(this, 13, 600))
    , m_subtitle(addLabel(this, 12))
    , m_artistLink(addChild<LinkArea>())
    , m_elapsed(addLabel(this, 11))
    , m_remaining(addLabel(this, 11))
    , m_seek(addChild<SeekBar>())
    , m_shuffle(m_rightZone->addChild<IconButton>("shuffle", 32, 18))
    , m_repeat(m_rightZone->addChild<IconButton>("repeat", 32, 18))
    , m_mute(m_rightZone->addChild<IconButton>("volume", 32, 18))
    , m_volume(m_rightZone->addChild<Slider>())
{
    setName("player-bar");
    // Vista con capa propia para que el toolkit desenfoque lo que queda debajo.
    setLayered(true);
    // Se despliega al pasar el puntero y se recoge al salir.
    setTracksHover(true);
    m_leftZone->setClipsChildren(true);
    m_rightZone->setClipsChildren(true);
    m_previous->setName("previous");
    m_play->setName("play");
    m_next->setName("next");
    m_like->setName("player-like");
    m_shuffle->setName("shuffle");
    m_repeat->setName("repeat");
    m_mute->setName("mute");
    m_seek->setName("seek");
    m_coverButton->setName("cover");
    m_cover->setName("player-cover");
    m_coverButton->setOpen(false);
    m_artistLink->setName("player-artist");
    m_artistLink->setToolTip(i18n::tr("Ir al artista"));
    m_artistLink->onClicked = [this] { onArtist(); };
    m_coverButton->onClicked = [this] { onCover(); };
    m_previous->setToolTip(i18n::tr("Anterior"));
    m_next->setToolTip(i18n::tr("Siguiente"));
    m_shuffle->setToolTip(i18n::tr("Aleatorio"));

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

PlayerBar::~PlayerBar() = default;

void PlayerBar::setAvailableRect(const RectF& rect)
{
    if (m_availableRect == rect)
        return;
    m_availableRect = rect;
    updateGeometry();
}

PlayerBar::Metrics PlayerBar::metrics() const
{
    Metrics m;
    m.showVolume = m_availableRect.width >= kVolumeThreshold;
    m.rightWidth = m.showVolume ? kRightWidth : kControlsWidth;
    const double side = kMargin + std::max(kLeftWidth, m.rightWidth) + kColumnGap;
    m.plateWidth = std::max(0.0, m_availableRect.width - 2 * side);
    m.collapsedWidth = std::min(m_availableRect.width, m.plateWidth + 2 * kCollapsedPadding);
    return m;
}

void PlayerBar::updateGeometry()
{
    const Metrics m = metrics();
    const double expanded = std::max(0.0, m_availableRect.width);
    const double width = m.collapsedWidth + (expanded - m.collapsedWidth) * m_expansion;
    const double contentCenter = m_availableRect.x + m_availableRect.width / 2;
    const double center = contentCenter + (m_lyricsCenterX - contentCenter) * m_lyricsProgress;
    const double x = center - width / 2;
    const RectF target {std::round(x), m_availableRect.y, std::round(width), m_availableRect.height};
    if (geometry() != target)
        setGeometry(target);
}

void PlayerBar::setLyricsCentered(double centerX, bool centered)
{
    const double target = centered ? 1.0 : 0.0;
    const bool animate = m_lyricsProgress != target;
    m_lyricsCenterX = centerX;
    m_wantLyricsCentered = centered;
    if (!animate) {
        updateGeometry();
        return;
    }
    if (!window()) {
        m_lyricsProgress = target;
        updateGeometry();
        return;
    }
    if (!m_revealer)
        m_revealer = std::make_unique<Revealer>(window(), this);
    m_revealer->wake();
}

bool PlayerBar::advance(double factor)
{
    const double expandTarget = m_wantExpanded ? 1.0 : 0.0;
    const double lyricsTarget = m_wantLyricsCentered ? 1.0 : 0.0;
    bool changed = false;
    if (m_expansion != expandTarget) {
        m_expansion += (expandTarget - m_expansion) * factor;
        if (std::abs(m_expansion - expandTarget) < 0.002)
            m_expansion = expandTarget;
        changed = true;
    }
    if (m_lyricsProgress != lyricsTarget) {
        m_lyricsProgress += (lyricsTarget - m_lyricsProgress) * factor;
        if (std::abs(m_lyricsProgress - lyricsTarget) < 0.002)
            m_lyricsProgress = lyricsTarget;
        changed = true;
    }
    if (changed)
        updateGeometry();
    return m_expansion != expandTarget || m_lyricsProgress != lyricsTarget;
}

void PlayerBar::hoverChanged()
{
    m_wantExpanded = isHovered();
    if (!window())
        return;
    if (!m_revealer)
        m_revealer = std::make_unique<Revealer>(window(), this);
    m_revealer->wake();
}

void PlayerBar::setLyricsOpen(bool open)
{
    m_coverButton->setOpen(open);
}

RectF PlayerBar::coverRect() const
{
    return m_cover->geometry();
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
    m_like->setTrack(track ? track->id : 0);
    m_coverButton->setEnabled(track != nullptr);
    m_artistLink->setVisible(track && !track->groupArtist().empty());
    m_play->setGlyph(m_player.isPlaying() ? "pause" : "play");
    m_play->setToolTip(m_player.isPlaying() ? i18n::tr("Pausar") : i18n::tr("Reproducir"));
    m_shuffle->setChecked(m_player.shuffle());
    m_repeat->setGlyph(m_player.repeat() == core::Repeat::One ? "repeat-one" : "repeat");
    m_repeat->setChecked(m_player.repeat() != core::Repeat::Off);
    m_repeat->setToolTip(m_player.repeat() == core::Repeat::Off       ? i18n::tr("Repetir: no")
                                 : m_player.repeat() == core::Repeat::All ? i18n::tr("Repetir: todo")
                                                                          : i18n::tr("Repetir: una canción"));
    m_mute->setGlyph(m_player.volume() > 0 ? "volume" : "muted");
    m_mute->setToolTip(m_player.volume() > 0 ? i18n::tr("Silenciar") : i18n::tr("Activar sonido"));
    if (!m_volume->isPressed())
        m_volume->setValue(m_player.volume());

    if (track) {
        m_cover->setAlbum(track->groupArtist(), track->album, track->cover);
        m_title->setText(track->title);
        m_subtitle->setText(track->artist + (track->album.empty() ? "" : " — " + track->album));
    } else {
        m_cover->setAlbum({}, {}, {});
        m_title->setText(i18n::tr("Nada en reproducción"));
        m_subtitle->setText(i18n::tr("Haz doble clic en una canción"));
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
    const Metrics m = metrics();
    return {std::round((geometry().width - m.plateWidth) / 2),
            rounding::centeredStart(geometry().height, kPlateHeight), m.plateWidth, kPlateHeight};
}

void PlayerBar::layout()
{
    if (geometry().width > 0 && geometry().height > 0 && !reduceTransparency())
        setBackdrop({{localRect(), kPanelRadius}}, kBackdropBlur, kBackdropSaturation);
    else
        setBackdrop({}, 0);
    const double width = geometry().width;
    const double height = geometry().height;
    const auto centered = [height](double size) { return rounding::centeredStart(height, size); };
    const Metrics m = metrics();
    const RectF plate = plateRect();
    // Los controles laterales quedan recortados a las bandas a cada lado del
    // área central: se revelan al ensancharse el panel, sin taparla.
    m_leftZone->setGeometry({0, 0, std::max(0.0, plate.x), height});
    m_rightZone->setGeometry({plate.right(), 0, std::max(0.0, width - plate.right()), height});

    double x = kMargin;
    m_previous->setGeometry({x, centered(36), 36, 36});
    m_play->setGeometry({x + 42, centered(44), 44, 44});
    m_next->setGeometry({x + 92, centered(36), 36, 36});
    m_like->setGeometry({plate.x - kLikeGap - kLikeSize, centered(kLikeSize), kLikeSize, kLikeSize});

    m_cover->setGeometry({plate.x + kCoverInset, plate.y + kCoverInset, kCoverSize, kCoverSize});
    m_coverButton->setGeometry(m_cover->geometry());
    const double left = plate.x + kCoverInset + kCoverSize + 12;
    const double right = plate.right() - 12;
    placeLabel(m_title, left, plate.y + 6, right - left, 18);
    placeLabel(m_subtitle, left, plate.y + 23, right - left, 17);
    m_artistLink->placeOver(m_subtitle, true);
    const double available = std::max(0.0, right - left);
    const double timeWidth = std::clamp(available * 0.26, 36.0, 48.0);
    const double timeY = plate.y + 41;
    placeLabel(m_elapsed, left, timeY, timeWidth, 16);
    placeLabel(m_remaining, right - timeWidth, timeY, timeWidth, 16);
    m_seek->setGeometry({left + timeWidth, timeY, std::max(0.0, available - 2 * timeWidth), 16});

    if (m_volume->isVisible() != m.showVolume)
        m_volume->setVisible(m.showVolume);
    const double rightLocal = width - kMargin - m.rightWidth - plate.right();
    m_shuffle->setGeometry({rightLocal, centered(32), 32, 32});
    m_repeat->setGeometry({rightLocal + 34, centered(32), 32, 32});
    m_mute->setGeometry({rightLocal + 76, centered(32), 32, 32});
    if (m.showVolume) {
        const double slider = std::ceil(m_volume->sizeHint().height);
        m_volume->setGeometry({rightLocal + 110, centered(slider), kVolumeWidth, slider});
    }
}

RectF PlayerBar::visualRect() const
{
    const double reach = Painter::shadowReach(kShadowSigma);
    return localRect().adjusted(-reach, -reach, reach, reach);
}

void PlayerBar::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    // El fondo imita el cristal de los menús: el velo de popupGlass sobre el
    // desenfoque de setBackdrop, que no admite más que desenfoque y saturación.
    // Con la transparencia reducida es el mismo velo sobre un color liso.
    const Color tint = reduceTransparency() ? (theme.darkMode ? kPanelOpaqueDark : kPanelOpaqueLight)
                                            : (theme.darkMode ? Color::rgb(0x2B2B30) : Color::rgb(0xFFFFFF)).withAlpha(kPanelTintAlpha);
    painter.drawShadow(localRect(), kPanelRadius, kShadowSigma, color(ColorId::ToastShadow), {0, 1});
    painter.drawRoundedRect(localRect(), {kPanelRadius, 0, Corners::Circular},
                            tint, 1, color(ColorId::HeaderSeparator));
    // La "pantalla" de iTunes.
    painter.fillRoundedRect(plateRect(), kPlateRadius, textAlphaColor(0.045));
}

} // namespace views
