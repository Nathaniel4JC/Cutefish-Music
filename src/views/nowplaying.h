#pragma once

#include "views/playerbar.h"

#include "base/signal.h"
#include "ui/menu.h"
#include "ui/popup_glass.h"
#include "ui/status_item.h"

#include <functional>
#include <memory>

namespace views {

// Reproducir o pausar, siguiente y anterior, con la canción encima. Para el
// dock y para el clic derecho en la barra superior.
class PlayerMenu
{
public:
    explicit PlayerMenu(core::Player& player);

    cutefish::ui::Menu& menu() { return m_menu; }

private:
    void refresh();

    core::Player& m_player;
    cutefish::ui::Menu m_menu;
    size_t m_title;
    size_t m_play;
    size_t m_next;
    size_t m_previous;
    cutefish::base::Subscription m_changed;
};

// Lo que se ve en la barra superior: una nota y el título.
class NowPlayingLabel : public Clickable
{
public:
    NowPlayingLabel();

    void set(const std::string& title, bool playing);
    void setColor(cutefish::ui::Color color);
    // El ancho que pide; el título se corta si es largo.
    double preferredWidth() const;

protected:
    void layout() override;

private:
    cutefish::ui::Icon* m_icon;
    cutefish::ui::Label* m_title;
};

// El panel que se abre desde la barra: la carátula a la izquierda y la
// canción, su tiempo y los controles a la derecha.
class NowPlayingPanel : public cutefish::ui::View
{
public:
    static constexpr cutefish::ui::SizeF kSize {420, 148};
    static constexpr double kRadius = 14;

    explicit NowPlayingPanel(core::Player& player);

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    void refresh();
    void refreshTime();

    core::Player& m_player;
    CoverView* m_cover;
    cutefish::ui::Label* m_title;
    cutefish::ui::Label* m_artist;
    cutefish::ui::Label* m_elapsed;
    cutefish::ui::Label* m_remaining;
    SeekBar* m_seek;
    IconButton* m_previous;
    IconButton* m_play;
    IconButton* m_next;
    core::TrackId m_track = 0;
    cutefish::ui::PopupGlass m_glass;
    cutefish::base::Subscription m_changed;
    cutefish::base::Subscription m_positionChanged;
    cutefish::base::Subscription m_transparency;
};

// La canción en la barra superior de Cutefish. Aparece al reproducir algo.
class NowPlayingItem
{
public:
    explicit NowPlayingItem(core::Player& player);

    std::function<void()> onOpenApplication;

private:
    void refresh();
    void create();
    void updateWidth();
    void togglePanel();
    void openMenu(cutefish::ui::PointF position);
    void showPanel();
    // Al terminar lo que se atiende: puede venir de un clic en el panel.
    void later(std::function<void()> task);
    // Cierra el panel desde el propio panel (se destruye al terminar el evento).
    void closePanel();
    // Lo cierra desde la barra: se destruye ya, antes de abrir el otro popup.
    void closePanelNow();

    core::Player& m_player;
    PlayerMenu m_menu;
    std::unique_ptr<cutefish::ui::StatusItem> m_item;
    NowPlayingLabel* m_label = nullptr;
    // Cuelga de m_item: se destruye antes.
    std::shared_ptr<cutefish::ui::Window> m_panel;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
    cutefish::base::Subscription m_changed;
};

} // namespace views
