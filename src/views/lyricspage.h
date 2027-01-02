#pragma once

#include "core/lyrics.h"
#include "views/widgets.h"

#include "base/thread_pool.h"

#include <functional>
#include <memory>
#include <string>

namespace cutefish::ui {
class ImageView;
}

namespace core {
class Backend;
class Player;
}

namespace views {

class LyricsText;

// La canción que suena, a toda la ventana: su carátula desenfocada de fondo y
// la letra avanzando con la música. Oculta no hace nada.
class LyricsPage : public cutefish::ui::View
{
public:
    LyricsPage(core::Player& player, core::Backend& backend);
    ~LyricsPage() override;

    void open();
    void close();
    // Si está abierta (aunque su transición de cierre siga en curso).
    bool isOpen() const { return m_open; }

    // De dónde sale (y a dónde vuelve) la carátula al abrir la página: el
    // rectángulo de la carátula del panel, en coordenadas de la ventana.
    std::function<cutefish::ui::RectF()> coverOrigin;

    // Se abrió o se cerró, también sola al quedarse sin canción.
    std::function<void()> onToggled;

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;

private:
    class Ticker;

    // Avanza la transición: 0 es la página oculta y 1 la letra del todo.
    void animate(double progress);
    // Coloca la carátula entre el panel y su sitio en la letra, y reparte las
    // opacidades del resto.
    void applyTransition();
    void refresh();
    void requestLyrics(const core::Track& track);
    void updateBackdrop(const core::Track& track);
    void showMessage(const std::string& text, const std::string& detail = {});

    core::Player& m_player;
    core::Backend& m_backend;
    cutefish::ui::ImageView* m_backdrop;
    CoverView* m_cover;
    LikeButton* m_like;
    cutefish::ui::Label* m_title;
    cutefish::ui::Label* m_artist;
    LyricsText* m_text;
    cutefish::ui::Label* m_message;
    cutefish::ui::Label* m_detail;
    cutefish::ui::Label* m_source;
    // Transición de entrada y salida.
    std::unique_ptr<Ticker> m_ticker;
    bool m_open = false;
    double m_progress = 0;
    double m_progressFrom = 0;
    // Rectángulos de la carátula: de dónde viene y dónde queda en la letra.
    cutefish::ui::RectF m_flightFrom;
    cutefish::ui::RectF m_coverTarget;
    // De qué canción es la letra, y con qué se hizo el fondo.
    core::TrackId m_track = 0;
    bool m_failed = false;
    std::string m_backdropKey;
    // Las respuestas de canciones anteriores no cuentan.
    int m_request = 0;
    cutefish::base::Job m_backdropJob;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
    cutefish::base::Subscription m_changed;
    cutefish::base::Subscription m_positionChanged;
};

} // namespace views
