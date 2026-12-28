#pragma once

#include "views/widgets.h"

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

// El panel inferior: botones, la canción con su línea de tiempo, y volumen.
class PlayerBar : public cutefish::ui::View
{
public:
    static constexpr double kHeight = 84;

    explicit PlayerBar(core::Player& player);

    void toggleMute();
    // Si la letra está a la vista.
    void setLyricsOpen(bool open);

    // Se pulsó la carátula.
    std::function<void()> onCover;
    // Se pulsó el artista.
    std::function<void()> onArtist;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    class CoverButton;

    void refresh();
    void refreshTime();
    cutefish::ui::RectF plateRect() const;

    core::Player& m_player;
    IconButton* m_previous;
    IconButton* m_play;
    IconButton* m_next;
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
    core::TrackId m_track = 0;
    double m_volumeBeforeMute = 0.7;
    cutefish::base::Subscription m_changed;
    cutefish::base::Subscription m_positionChanged;
};

} // namespace views
