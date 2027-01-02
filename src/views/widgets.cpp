#include "views/widgets.h"

#include "i18n.h"
#include "views/transparency.h"

#include "ui/cell_layout.h"
#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <cmath>
#include <tuple>

using namespace cutefish::ui;

namespace views {

ColorRecipe textAlpha(double alpha)
{
    return withAlpha(ColorId::Text, alpha);
}

Color textAlphaColor(double alpha)
{
    return Theme::current().text.withAlpha(alpha);
}

Label* addLabel(View* parent, double size, int weight)
{
    auto* label = parent->addChild<Label>();
    if (size > 0)
        label->setFontSize(size);
    if (weight > 0)
        label->setWeight(weight);
    return label;
}

void setTabular(Label* label)
{
    label->setFontFeatures({{"tnum", 1}});
}

void placeLabel(Label* label, double x, double y, double width, double height)
{
    const double own = std::ceil(label->sizeHint().height);
    label->setGeometry({x, y + rounding::centeredStart(height, own), std::max(0.0, width), own});
}

void Clickable::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void Clickable::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void Clickable::pointerPress(const PointerEvent& event)
{
    // Al pulsar un control, el buscador deja de tener el foco para que las
    // teclas globales (como Espacio) sigan funcionando.
    if (Window* w = window(); w && w->contentView())
        w->contentView()->setFocus();
    if (event.button == MouseButton::Right && isEnabled() && onMenu) {
        onMenu(mapToWindow(event.position));
        return;
    }
    if (event.button != MouseButton::Left || !isEnabled())
        return;
    m_pressed = true;
    requestPaint();
}

void Clickable::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    // Lo último: la acción puede cambiar de página.
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

void Clickable::enabledChanged()
{
    m_pressed = false;
    requestPaint();
}

LinkArea::LinkArea()
{
    setCursorShape(CursorShape::Pointer);
}

void LinkArea::placeOver(const Label* label, bool centered)
{
    const RectF area = label->geometry();
    const double width = std::min(area.width, std::ceil(label->sizeHint().width));
    const double x = area.x + (centered ? std::floor((area.width - width) / 2) : 0);
    setGeometry({x - 5, area.y - 1, width + 10, area.height + 2});
}

void LinkArea::paint(Painter& painter)
{
    if (isEnabled() && (m_hovered || m_pressed))
        painter.fillRoundedRect(localRect(), 5, textAlphaColor(m_pressed ? 0.14 : 0.08));
}

IconButton::IconButton(const std::string& glyph, double size, double iconSize)
    : m_icon(addChild<Icon>("rp-" + glyph, iconSize))
    , m_size(size)
    , m_iconSize(iconSize)
{
}

void IconButton::setGlyph(const std::string& glyph)
{
    m_icon->setIconName("rp-" + glyph);
}

void IconButton::setChecked(bool checked)
{
    if (m_checked == checked)
        return;
    m_checked = checked;
    m_icon->setColor(checked ? std::optional<ColorRecipe>(ColorId::Highlight) : std::nullopt);
    requestPaint();
}

void IconButton::enabledChanged()
{
    Clickable::enabledChanged();
    setOpacity(isEnabled() ? 1 : 0.35);
}

void IconButton::layout()
{
    const SizeF size = geometry().size();
    m_icon->setGeometry({rounding::centeredStart(size.width, m_iconSize), rounding::centeredStart(size.height, m_iconSize),
                         m_iconSize, m_iconSize});
}

void IconButton::paint(Painter& painter)
{
    if (isEnabled() && (m_hovered || m_pressed))
        painter.fillEllipse(localRect(), textAlphaColor(m_pressed ? 0.14 : 0.07));
}

LikeButton::LikeButton(core::Library& library, double size, double iconSize, bool onDark)
    : m_library(library)
    , m_icon(addChild<Icon>("rp-heart", iconSize))
    , m_size(size)
    , m_iconSize(iconSize)
    , m_onDark(onDark)
    , m_likedChanged(library.likedChanged.connect([this](core::TrackId) { refresh(); }))
    , m_changed(library.changed.connect([this] { refresh(); }))
{
    if (onDark)
        m_idleColor = ColorRecipe(Color::rgb(0xFFFFFF).withAlpha(0.88));
    setCursorShape(CursorShape::Pointer);
    onClicked = [this] {
        if (m_track != 0 && m_library.track(m_track))
            m_library.setLiked(m_track, !isLiked());
    };
    refresh();
}

void LikeButton::setTrack(core::TrackId track)
{
    m_track = track;
    refresh();
}

bool LikeButton::isLiked() const
{
    const core::Track* track = m_track != 0 ? m_library.track(m_track) : nullptr;
    return track && track->liked;
}

void LikeButton::refresh()
{
    const core::Track* track = m_track != 0 ? m_library.track(m_track) : nullptr;
    const bool liked = track && track->liked;
    m_icon->setIconName(liked ? "rp-heart-filled" : "rp-heart");
    m_icon->setColor(liked ? m_likedColor : m_idleColor);
    setToolTip(liked ? i18n::tr("Quitar me gusta") : i18n::tr("Me gusta"));
    setEnabled(track != nullptr);
    if (onChanged)
        onChanged();
    requestPaint();
}

void LikeButton::setColors(std::optional<ColorRecipe> idle, std::optional<ColorRecipe> liked)
{
    m_idleColor = std::move(idle);
    m_likedColor = std::move(liked);
    refresh();
}

void LikeButton::layout()
{
    m_icon->setGeometry({rounding::centeredStart(m_size, m_iconSize), rounding::centeredStart(m_size, m_iconSize),
                         m_iconSize, m_iconSize});
}

void LikeButton::paint(Painter& painter)
{
    if (!isEnabled() || !(m_hovered || m_pressed))
        return;
    if (m_onDark)
        painter.fillEllipse(localRect(), Color {255, 255, 255, uint8_t(m_pressed ? 64 : 34)});
    else
        painter.fillEllipse(localRect(), textAlphaColor(m_pressed ? 0.14 : 0.07));
}

void LikeButton::enabledChanged()
{
    Clickable::enabledChanged();
    setOpacity(isEnabled() ? 1 : 0.35);
}

ActionButton::ActionButton(const std::string& glyph, const std::string& text, bool prominent)
    : m_icon(addChild<Icon>("rp-" + glyph, 14))
    , m_label(addLabel(this, 0, 500))
    , m_prominent(prominent)
{
    m_label->setText(text);
    if (prominent) {
        m_icon->setColor(ColorId::HighlightedText);
        m_label->setColor(ColorId::HighlightedText);
    }
}

SizeF ActionButton::sizeHint() const
{
    return {14 + 14 + 8 + std::ceil(m_label->sizeHint().width) + 16, 32};
}

void ActionButton::layout()
{
    const double height = geometry().height;
    m_icon->setGeometry({14, rounding::centeredStart(height, 14), 14, 14});
    placeLabel(m_label, 36, 0, geometry().width - 36 - 14, height);
}

void ActionButton::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    const Color fill = m_prominent ? theme.highlight.withAlpha(m_pressed ? 0.8 : m_hovered ? 0.9 : 1)
                                   : textAlphaColor(m_pressed ? 0.16 : m_hovered ? 0.11 : 0.07);
    painter.fillRoundedRect(localRect(), geometry().height / 2, fill);
}

CoverView::CoverView(double radius)
    : m_note(addChild<Icon>("rp-song", 24))
    , m_image(addChild<ImageView>())
    , m_radius(radius)
{
    m_image->setFillMode(ImageView::FillMode::PreserveAspectCrop);
    m_image->setCornerRadius(radius);
    m_image->setAutoTransform(true);
    m_image->onStatusChanged = [this](ImageView::Status status) {
        m_note->setVisible(status != ImageView::Status::Ready);
        requestPaint();
    };
    m_note->setColor(textAlpha(0.35));
}

void CoverView::setRadius(double radius)
{
    if (radius == m_radius)
        return;
    m_radius = radius;
    m_image->setCornerRadius(radius);
    requestPaint();
}

static Color fromHue(double hue, double saturation, double value)
{
    const auto channel = [&](double n) {
        const double k = std::fmod(n + hue / 60, 6);
        return uint8_t(std::lround(255 * (value - value * saturation * std::clamp(std::min(k, 4 - k), 0.0, 1.0))));
    };
    return {channel(5), channel(3), channel(1), 255};
}

void SurfaceGlass::prepare(Window& window)
{
    if (!reduceTransparency() && window.backgroundGlassAvailable())
        PopupGlass::prepare(window);
}

bool SurfaceGlass::update(Window& window)
{
    const bool dark = Theme::current().darkMode;
    const bool canGlass = !reduceTransparency() && window.backgroundGlassAvailable();
    if (m_glass != canGlass || (canGlass && m_darkMode != dark)) {
        m_glass = canGlass;
        m_darkMode = dark;
        if (canGlass) {
            // El mismo cristal que los diálogos del toolkit: ventana
            // transparente y texto en gris sobre el cristal.
            PopupGlass::prepare(window);
            GlassMaterial glass = popupGlass(dark);
            // El mismo cristal que los diálogos del toolkit, algo más denso.
            glass.tintAlpha = 0.8;
            window.setBackgroundGlass(glass);
            window.setTranslucentSubpixelText(true);
        } else {
            // Sin cristal ni desenfoque: el fondo opaco del tema.
            window.setBackgroundGlass(std::nullopt);
            window.setBackgroundBlur({}, 0);
            window.setTranslucentSubpixelText(false);
            window.setBackgroundColor(ColorRecipe(ColorId::SecondBackground));
        }
        m_width = -1;
    }
    if (!canGlass)
        return false;
    const SizeF size = window.size();
    if (size.width > 0 && size.height > 0 && (size.width != m_width || size.height != m_height)) {
        m_width = size.width;
        m_height = size.height;
        window.setBackgroundBlur({0, 0, size.width, size.height}, Theme::current().windowRadius);
    }
    return true;
}

HeaderFill::HeaderFill()
{
    setName("header-fill");
}

void HeaderFill::paint(Painter& painter)
{
    painter.fillRect(localRect(), color(ColorId::SecondBackground));
}

std::pair<Color, Color> coverColors(const std::string& artist, const std::string& album)
{
    // FNV-1a: el mismo color en cada arranque.
    uint32_t hash = 2166136261u;
    for (const char c : album + '\n' + artist)
        hash = (hash ^ uint8_t(c)) * 16777619u;
    // Reparte los bits: títulos parecidos no comparten tono.
    hash = (hash ^ (hash >> 16)) * 0x85ebca6bu;
    hash = (hash ^ (hash >> 13)) * 0xc2b2ae35u;
    hash ^= hash >> 16;
    const double hue = hash % 360;
    return {fromHue(hue, 0.5, 0.94), fromHue(std::fmod(hue + 40, 360), 0.72, 0.66)};
}

void CoverView::setAlbum(const std::string& artist, const std::string& album, const std::string& image)
{
    m_image->setSource(image);
    m_note->setVisible(m_image->status() != ImageView::Status::Ready);
    m_empty = artist.empty() && album.empty();
    if (!m_empty)
        std::tie(m_top, m_bottom) = coverColors(artist, album);
    m_note->setColor(m_empty ? textAlpha(0.35) : ColorRecipe(Color {255, 255, 255, 215}));
    requestPaint();
}

void CoverView::layout()
{
    const double side = std::round(geometry().width * 0.42);
    m_note->setSize(side);
    m_note->setGeometry({rounding::centeredStart(geometry().width, side), rounding::centeredStart(geometry().height, side),
                         side, side});
    m_image->setGeometry(localRect());
}

void CoverView::paint(Painter& painter)
{
    // El degradado asomaría por las esquinas de la imagen.
    if (m_image->status() == ImageView::Status::Ready)
        return;
    if (m_empty)
        painter.fillRoundedRect(localRect(), m_radius, textAlphaColor(0.08));
    else
        painter.fillRoundedRect(localRect(), m_radius, LinearGradient::vertical(localRect(), m_top, m_bottom));
}

} // namespace views
