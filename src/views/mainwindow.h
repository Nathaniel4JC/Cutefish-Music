#pragma once

#include "core/catalog.h"
#include "core/downloads.h"
#include "core/equalizer.h"
#include "views/sidebar.h"

#include "base/timer.h"
#include "ui/window.h"

#include <functional>
#include <memory>
#include <vector>

namespace cutefish::ui {
class ConfirmDialog;
class FileChooser;
class Menu;
class Toast;
}

namespace core {
class Backend;
class OnlineCovers;
class Player;
class Preferences;
class Updater;
class YouTubeAuth;
}

namespace views {

class AboutDialog;
class EqualizerDialog;
class NameDialog;
class PlayerMenu;
class SettingsDialog;
class TrackTable;

class MainWindow
{
public:
    MainWindow(core::Library& library, core::Player& player, core::Backend& backend, core::OnlineCovers& covers,
               core::Downloads& downloads, core::Preferences& preferences, core::Updater& updater,
               core::YouTubeAuth& youtubeAuth);
    ~MainWindow();

    cutefish::ui::Window& window() { return m_window; }
    void show() { m_window.show(); }
    void open(const Destination& destination);
    // La sección a la vista.
    const Destination& destination() const;
    void openAlbum(const core::Album& album);
    // Un álbum, artista o playlist de YouTube, sobre la página de ahora.
    void openCard(const core::Card& card);
    void setSearch(const std::string& text);
    void showAbout();
    void showEqualizer();
    void toggleEqualizer();
    // El panel de Ajustes, que también abre el nombre de la aplicación.
    void showSettings();
    void toggleSettings();
    // Enciende o apaga YouTube Music en la interfaz.
    void setYouTubeEnabled(bool enabled);
    // Muestra u oculta «Tu biblioteca» de YouTube según haya sesión.
    void setYouTubeAccount(bool signedIn);
    // Trae la ventana al frente con la letra abierta.
    void showLyrics();

    // Los avisos de cada canción, que se encienden y apagan desde el menú.
    std::function<bool()> notifies;
    std::function<void(bool notifies)> onNotifies;

    // Presets propios del ecualizador, que guarda la sesión.
    std::vector<core::EqualizerPreset> equalizerPresets;
    std::function<void(const std::vector<core::EqualizerPreset>& presets)> onEqualizerPresets;

private:
    class Root;
    using Tracks = std::vector<core::TrackId>;

    // Lo escrito en el buscador, en la sección de YouTube.
    void searchOnline();
    // Lo del filtro elegido, si no se pidió ya para esta búsqueda.
    void requestResults();
    // Las carátulas de las tarjetas a la vista.
    void requestCovers();
    // La biblioteca de la cuenta de YouTube Music, del servicio.
    void requestAccountLibrary();
    // Pide lo que muestra la página abierta con openCard.
    void loadPlace();
    void placeLoaded(int place, const cutefish::base::json::Value& result, const std::string& error);
    void openArtistOf(core::TrackId track);
    // Esta canción y después solo las de su artista.
    void playArtistOf(core::TrackId track);
    // De la página abierta a la anterior.
    void back();
    // Las formas de terminar lo que se escribe para YouTube.
    void suggest();
    void hideSuggestions();
    bool searchKey(const cutefish::ui::KeyEvent& event);
    void toggleLyrics();
    void lyricsToggled();
    void libraryChanged();
    // Vuelve a mostrar lo que lleva carátula, cuando llegan nuevas.
    void refreshCovers();
    void importFinished(const core::ImportResult& result);
    void downloadsFinished(const core::Downloads::Result& result);
    // Las carpetas o los archivos que elija el usuario.
    void chooseMusic(bool folders);
    void fillLibraryMenu(cutefish::ui::Menu& menu);
    void showAddMenu();

    // Crea una lista con estas canciones, que pueden ser ninguna.
    void newPlaylist(const Tracks& tracks);
    void renamePlaylist(core::PlaylistId id);
    void removePlaylist(core::PlaylistId id);
    void addToPlaylist(core::PlaylistId id, const Tracks& tracks);
    void showPlaylistMenu(core::PlaylistId id, cutefish::ui::PointF position);

    void saveOnline(const Tracks& tracks);
    // El botón de una canción de YouTube.
    void stateClicked(core::TrackId track);
    // Guardar y descargar, si hay canciones de YouTube entre estas.
    void addOnlineItems(cutefish::ui::Menu& menu, const Tracks& tracks);
    // Lo que se puede hacer con unas canciones, además de reproducirlas.
    void addTrackItems(cutefish::ui::Menu& menu, const Tracks& tracks);
    void showTracksMenu(const Tracks& tracks, cutefish::ui::PointF position);
    // Suprimir: de la lista abierta, o de la biblioteca.
    void removeTracks(const Tracks& tracks);
    void removeFromLibrary(const Tracks& tracks);
    void confirm(const std::string& title, const std::string& text, const std::string& action,
                 std::function<void()> accepted);
    std::vector<TrackTable*> tables() const;

    void updateTitle();
    void updateBackground();
    void buildMenu();
    void addShortcuts();

    core::Library& m_library;
    core::Player& m_player;
    core::Backend& m_backend;
    core::OnlineCovers& m_covers;
    core::Preferences& m_preferences;
    core::Updater& m_updater;
    core::YouTubeAuth& m_youtubeAuth;
    cutefish::ui::Window m_window;
    std::unique_ptr<cutefish::ui::Menu> m_menu;
    std::unique_ptr<cutefish::ui::Menu> m_contextMenu;
    std::unique_ptr<PlayerMenu> m_dockMenu;
    std::unique_ptr<cutefish::ui::FileChooser> m_chooser;
    std::unique_ptr<cutefish::ui::ConfirmDialog> m_confirm;
    std::unique_ptr<NameDialog> m_nameDialog;
    std::unique_ptr<AboutDialog> m_about;
    std::unique_ptr<EqualizerDialog> m_equalizer;
    std::unique_ptr<SettingsDialog> m_settings;
    std::unique_ptr<cutefish::ui::Toast> m_toast;
    Root* m_root;
    // Espera a que se deje de escribir.
    cutefish::base::Timer m_suggestDelay;
    // Junta las carátulas que llegan seguidas.
    cutefish::base::Timer m_coverDelay;
    // YouTube Music encendido en Ajustes, y si hay sesión iniciada.
    bool m_youtubeEnabled = true;
    bool m_youtubeAccount = false;
    // Las respuestas a búsquedas anteriores no cuentan.
    int m_searchRequest = 0;
    int m_suggestRequest = 0;
    int m_lastPlace = 0;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
    cutefish::base::Subscription m_libraryChanged;
    cutefish::base::Subscription m_likesChanged;
    cutefish::base::Subscription m_playerChanged;
    cutefish::base::Subscription m_importFinished;
    cutefish::base::Subscription m_playbackFailed;
    cutefish::base::Subscription m_coverChanged;
    cutefish::base::Subscription m_downloadsFinished;
    cutefish::base::Subscription m_transparency;
};

} // namespace views
