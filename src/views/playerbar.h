#pragma once

#include "views/widgets.h"

#include <memory>

#include "base/signal.h"

namespace cutefish::ui {
class Slider;
}

namespace core {
class Player;
}

namespace views {

// La línea de tiempo: se pulsa o se arrastra.
class SeekBar : public cutefish::ui::View
{
public:
    SeekBar();

    void set(double position, double duration);
    // Suelta lo que se arrastraba.
    void reset();
    // Donde está el puntero mientras se arrastra, o la posición.
    double shownPosition() const { return m_dragging ? m_dragPosition : m_position; }

    bool acceptsPointer() const override { return m_duration > 0; }

    std::function<void(double seconds)> onSeek;
    std::function<void()> onDragged;

protected:
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerMove(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    void dragTo(double x);

    double m_position = 0;
    double m_duration = 0;
    double m_dragPosition = 0;
    bool m_hovered = false;
    bool m_dragging = false;
};

// El panel flotante de reproducción: botones, la canción con su línea de
// tiempo, y volumen. Flota sobre el contenido con esquinas redondeadas.
class PlayerBar : public cutefish::ui::View
{
public:
    static constexpr double kHeight = 76;
    // Separación del panel con los bordes del área de contenido.
    static constexpr double kFloatingMargin = 16;
    // Margen inferior de las listas para que la última fila quede por encima.
    static constexpr double kListBottomInset = kHeight + kFloatingMargin + 8;

    explicit PlayerBar(core::Player& player);
    ~PlayerBar() override;

    // Rectángulo completo del panel desplegado, en coordenadas del padre.
    void setAvailableRect(const cutefish::ui::RectF& rect);
    // En la página de la letra, el panel se centra en toda la ventana.
    void setLyricsCentered(double centerX, bool centered);
    void toggleMute();
    // Si la letra está a la vista.
    void setLyricsOpen(bool open);
    // Rectángulo de la carátula dentro del panel (coordenadas del panel).
    cutefish::ui::RectF coverRect() const;

    // Se pulsó la carátula.
    std::function<void()> onCover;
    // Se pulsó el artista.
    std::function<void()> onArtist;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    cutefish::ui::RectF visualRect() const override;
    void hoverChanged() override;

private:
    class CoverButton;
    class Revealer;

    struct Metrics
    {
        bool showVolume = false;
        double rightWidth = 0;
        double plateWidth = 0;
        double collapsedWidth = 0;
    };

    void refresh();
    void refreshTime();
    Metrics metrics() const;
    void updateGeometry();
    bool advance(double factor);
    cutefish::ui::RectF plateRect() const;

    core::Player& m_player;
    cutefish::ui::View* m_leftZone;
    cutefish::ui::View* m_rightZone;
    IconButton* m_previous;
    IconButton* m_play;
    IconButton* m_next;
    LikeButton* m_like;
    CoverView* m_cover;
    CoverButton* m_coverButton;
    cutefish::ui::Label* m_title;
    cutefish::ui::Label* m_subtitle;
    LinkArea* m_artistLink;
    cutefish::ui::Label* m_elapsed;
    cutefish::ui::Label* m_remaining;
    SeekBar* m_seek;
    IconButton* m_shuffle;
    IconButton* m_repeat;
    IconButton* m_mute;
    cutefish::ui::Slider* m_volume;
    cutefish::ui::RectF m_availableRect;
    double m_expansion = 0;
    bool m_wantExpanded = false;
    double m_lyricsCenterX = 0;
    double m_lyricsProgress = 0;
    bool m_wantLyricsCentered = false;
    std::unique_ptr<Revealer> m_revealer;
    core::TrackId m_track = 0;
    double m_volumeBeforeMute = 0.7;
    cutefish::base::Subscription m_changed;
    cutefish::base::Subscription m_positionChanged;
};

} // namespace views
