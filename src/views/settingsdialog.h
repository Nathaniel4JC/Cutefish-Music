#pragma once

#include <memory>

namespace cutefish::ui {
class DialogWindow;
class Window;
}

namespace core {
class Preferences;
class Updater;
class YouTubeAuth;
}

namespace views {

// El panel de Ajustes: sonido, barra superior, YouTube Music y
// actualizaciones. Se abre desde el nombre de la aplicación en la barra de
// menús y tiene el mismo cristal que el ecualizador.
class SettingsDialog
{
public:
    SettingsDialog(cutefish::ui::Window* parent, core::Preferences& preferences, core::Updater& updater,
                   core::YouTubeAuth& youtubeAuth);
    ~SettingsDialog();

    void show();
    void close();
    bool isOpen() const;
    cutefish::ui::Window* window() const;

private:
    class Content;

    std::unique_ptr<cutefish::ui::DialogWindow> m_dialog;
};

} // namespace views
