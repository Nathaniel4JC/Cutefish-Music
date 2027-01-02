#pragma once

#include "core/library.h"

#include "base/signal.h"

#include "ui/color_id.h"
#include "ui/color_mixer.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/view.h"

#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace cutefish::ui {
class Window;
}

namespace views {

// Alto de la barra superior de la ventana; el contenido se desplaza por debajo.
inline constexpr double kWindowHeaderHeight = 52;

// El color del texto del tema con esta opacidad; sigue al tema si cambia.
cutefish::ui::ColorRecipe textAlpha(double alpha);
cutefish::ui::Color textAlphaColor(double alpha);

cutefish::ui::Label* addLabel(cutefish::ui::View* parent, double size = 0, int weight = 0);
// Cifras del mismo ancho, para que los tiempos no bailen.
void setTabular(cutefish::ui::Label* label);
// Pone la etiqueta en una franja, centrada en vertical con su alto natural.
void placeLabel(cutefish::ui::Label* label, double x, double y, double width, double height);

// Una vista que se pulsa.
class Clickable : public cutefish::ui::View
{
public:
    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;
    // El botón derecho, para abrir un menú en ese punto de la ventana.
    std::function<void(cutefish::ui::PointF windowPosition)> onMenu;

protected:
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;
    void enabledChanged() override;

    bool m_hovered = false;
    bool m_pressed = false;
};

// Vuelve pulsable una etiqueta: se pone encima, a la medida de su texto.
class LinkArea : public Clickable
{
public:
    LinkArea();

    // Después de colocar la etiqueta, que es su hermana.
    void placeOver(const cutefish::ui::Label* label, bool centered = false);

protected:
    void paint(cutefish::ui::Painter& painter) override;
};

// Un icono con un círculo detrás al pasar el puntero. Marcado, toma el color
// de acento.
class IconButton : public Clickable
{
public:
    IconButton(const std::string& glyph, double size, double iconSize);

    void setGlyph(const std::string& glyph);
    void setChecked(bool checked);
    bool isChecked() const { return m_checked; }
    // Nada: el del tema.
    void setColor(std::optional<cutefish::ui::ColorRecipe> color) { m_icon->setColor(color); }
    cutefish::ui::SizeF sizeHint() const override { return {m_size, m_size}; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void enabledChanged() override;

private:
    cutefish::ui::Icon* m_icon;
    double m_size;
    double m_iconSize;
    bool m_checked = false;
};

// El corazón de «me gusta»: marca o desmarca una canción.
class LikeButton : public Clickable
{
public:
    LikeButton(core::Library& library, double size, double iconSize, bool onDark = false);

    void setTrack(core::TrackId track);
    core::TrackId track() const { return m_track; }
    bool isLiked() const;
    void refresh();
    void setColors(std::optional<cutefish::ui::ColorRecipe> idle, std::optional<cutefish::ui::ColorRecipe> liked);

    // Después de refrescarse: para quien enseña u oculta el botón.
    std::function<void()> onChanged;
    cutefish::ui::SizeF sizeHint() const override { return {m_size, m_size}; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void enabledChanged() override;

private:
    core::Library& m_library;
    cutefish::ui::Icon* m_icon;
    double m_size;
    double m_iconSize;
    bool m_onDark;
    core::TrackId m_track = 0;
    std::optional<cutefish::ui::ColorRecipe> m_idleColor;
    std::optional<cutefish::ui::ColorRecipe> m_likedColor = cutefish::ui::ColorRecipe(cutefish::ui::ColorId::Highlight);
    cutefish::base::Subscription m_likedChanged;
    cutefish::base::Subscription m_changed;
};

// Un botón con icono y texto.
class ActionButton : public Clickable
{
public:
    ActionButton(const std::string& glyph, const std::string& text, bool prominent);

    cutefish::ui::SizeF sizeHint() const override;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    cutefish::ui::Icon* m_icon;
    cutefish::ui::Label* m_label;
    bool m_prominent;
};

// El cristal de un diálogo o panel emergente según la preferencia del
// escritorio: el del compositor si se permite, o un fondo opaco del tema.
class SurfaceGlass
{
public:
    // Antes de mostrar la ventana: la deja lista para el cristal si se permite.
    static void prepare(cutefish::ui::Window& window);
    // Pone al día el cristal o el fondo opaco, y el desenfoque al tamaño de la
    // ventana. Devuelve true si el compositor dibuja el cristal; entonces quien
    // llama no pinta fondo propio.
    bool update(cutefish::ui::Window& window);

private:
    std::optional<bool> m_glass;
    std::optional<bool> m_darkMode;
    double m_width = -1;
    double m_height = -1;
};

// Fondo liso para una cabecera fija cuando se reduce la transparencia:
// sustituye al desenfoque del contenido que se desplaza por debajo.
class HeaderFill : public cutefish::ui::View
{
public:
    HeaderFill();

protected:
    void paint(cutefish::ui::Painter& painter) override;
};

// Los colores, de arriba abajo, de un álbum sin imagen.
std::pair<cutefish::ui::Color, cutefish::ui::Color> coverColors(const std::string& artist, const std::string& album);

// La carátula de un álbum. Sin imagen, un degradado propio de cada álbum con
// una nota musical.
class CoverView : public cutefish::ui::View
{
public:
    explicit CoverView(double radius);

    void setRadius(double radius);
    double radius() const { return m_radius; }

    // Vacío: sin álbum.
    void setAlbum(const std::string& artist, const std::string& album, const std::string& image);

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    cutefish::ui::Icon* m_note;
    cutefish::ui::ImageView* m_image;
    double m_radius;
    bool m_empty = true;
    cutefish::ui::Color m_top;
    cutefish::ui::Color m_bottom;
};

} // namespace views
