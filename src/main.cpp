#include "core/backend.h"
#include "core/downloads.h"
#include "core/equalizer.h"
#include "core/fileopener.h"
#include "core/instance.h"
#include "core/locallibrary.h"
#include "core/mpris.h"
#include "core/mpvengine.h"
#include "core/notifier.h"
#include "core/onlinecovers.h"
#include "core/player.h"
#include "core/preferences.h"
#include "core/updater.h"
#include "core/streamingengine.h"
#include "core/youtubeauth.h"
#include "views/glyphs.h"
#include "views/mainwindow.h"
#include "views/nowplaying.h"
#include "views/transparency.h"
#include "i18n.h"
#include "version.h"

#include "base/event_loop.h"
#include "base/paths.h"
#include "base/settings.h"
#include "base/timer.h"
#include "ui/application.h"

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace cutefish;

// Junto al ejecutable al probarla desde la carpeta de compilación.
static std::string backendProgram()
{
    std::error_code error;
    const auto beside = std::filesystem::read_symlink("/proc/self/exe", error).parent_path() / "cutefish-music-backend";
    return std::filesystem::exists(beside, error) ? beside.string() : BACKEND_INSTALLED;
}

// La primera versión guardaba sus datos bajo "reproductor". Se trasladan una
// sola vez para conservar la biblioteca, las descargas y la configuración.
static void migrateLegacyData()
{
    namespace fs = std::filesystem;
    std::error_code error;
    const auto movePath = [&](const std::string& oldPath, const std::string& newPath) {
        if (fs::exists(oldPath, error) && !fs::exists(newPath, error))
            fs::rename(oldPath, newPath, error);
    };
    movePath(base::paths::dataHome() + "/reproductor", base::paths::dataHome() + "/cutefish-music");
    movePath(base::paths::cacheHome() + "/reproductor", base::paths::cacheHome() + "/cutefish-music");
    movePath(base::paths::cutefishConfig("reproductor"), base::paths::cutefishConfig("cutefish-music"));
}

// La ventana y lo que sigue sin ella: al cerrarla con música sonando la
// aplicación se queda en la barra superior.
class Session
{
public:
    Session(ui::Application& app, core::Instance& instance)
        : m_app(app)
        , m_library(base::paths::dataHome() + "/cutefish-music/biblioteca.db", base::paths::cacheHome() + "/cutefish-music/caratulas")
        , m_backend(backendProgram(), base::paths::cacheHome() + "/cutefish-music/youtube",
                    base::paths::dataHome() + "/cutefish-music/youtube-cookies.txt")
        , m_covers(m_library, m_backend, base::paths::cacheHome() + "/cutefish-music/youtube/caratulas")
        , m_downloads(m_library, m_backend, base::paths::dataHome() + "/cutefish-music/descargas")
        , m_player(m_library, std::make_unique<core::StreamingEngine>(std::make_unique<core::MpvEngine>(), m_backend))
        , m_opener(m_library, m_player)
        , m_settings(base::paths::cutefishConfig("cutefish-music"))
        , m_mpris(app.sessionBus(), m_player)
        , m_notifier(app.sessionBus(), m_player)
        , m_preferences(m_settings)
        , m_updater(version::kVersion)
        , m_auth(m_backend)
    {
        m_player.setVolume(m_settings.doubleValue("player/volume", m_player.volume()));
        m_player.setEqualizerGains(core::Equalizer::deserialize(m_settings.stringValue("equalizer/bands")).gains());
        m_customPresets = core::Equalizer::decodeCustomPresets(m_settings.stringListValue("equalizer/presets"));
        m_player.setShuffle(m_settings.boolValue("player/shuffle"));
        m_player.setRepeat(core::Repeat(std::clamp<int64_t>(m_settings.intValue("player/repeat"), 0, 2)));
        m_notifier.setEnabled(m_settings.boolValue("player/notifications", true));
        applyPreferences();

        instance.onOpen = [this](const std::vector<std::string>& files, const std::string& token) {
            showWindow(token);
            m_opener.open(files);
        };
        m_mpris.onRaise = [this] { showWindow(); };
        m_mpris.onQuit = [this] { m_app.quit(); };
        m_mpris.onOpen = [this](const std::string& uri) { m_opener.open(core::localFiles({uri})); };
        m_notifier.isWatching = [this] { return m_window && m_window->window().isActive(); };
        m_notifier.onActivated = [this](const std::string& token) { showWindow(token); };
        updateMenubarItem();
        m_preferencesChanged = m_preferences.changed.connect([this] { applyPreferences(); });
        m_updaterChanged = m_updater.changed.connect([this] { updaterChanged(); });
        m_authChanged = m_auth.changed.connect([this] {
            if (m_window)
                m_window->setYouTubeAccount(m_auth.isSignedIn());
        });
        // Se guarda al rato de cambiar, por si la aplicación no llega a
        // cerrarse bien; la espera junta los pasos de arrastrar el volumen.
        m_saving.setSingleShot(true);
        m_saving.setInterval(std::chrono::seconds(1));
        m_saving.onTimeout = [this] { remember(); };
        m_equalizerChanged = m_player.equalizerChanged.connect([this] { m_saving.start(); });
        m_changed = m_player.changed.connect([this] {
            m_saving.start();
            // Sin ventana ni canción no quedaría nada a la vista.
            if (!m_window && !m_player.current())
                m_app.quit();
        });
    }

    void start(const std::vector<std::string>& files)
    {
        showWindow();
        // Antes que la revisión de las carpetas, que puede tardar.
        m_opener.open(files);
        m_library.rescan(false);
        m_covers.refresh();
        m_downloads.start();
        if (m_preferences.youtubeMusic())
            m_auth.refreshStatus();
        // Al rato de arrancar se mira si hay una versión nueva.
        m_updateCheck.setSingleShot(true);
        m_updateCheck.setInterval(std::chrono::seconds(4));
        m_updateCheck.onTimeout = [this] {
            if (!m_updater.isBusy() && m_updater.state() == core::Updater::State::Idle)
                m_updater.check();
        };
        m_updateCheck.start();
    }

    void remember()
    {
        m_settings.setValue("player/volume", m_player.volume());
        m_settings.setValue("equalizer/bands", m_player.equalizer().serialize());
        m_settings.setValue("equalizer/presets", core::Equalizer::encodeCustomPresets(m_customPresets));
        m_settings.setValue("player/shuffle", m_player.shuffle());
        m_settings.setValue("player/repeat", int(m_player.repeat()));
        m_settings.setValue("player/notifications", m_notifier.isEnabled());
        m_settings.sync();
    }

private:
    // Lleva las preferencias al reproductor, a la barra superior y a la
    // ventana, y las guarda.
    void applyPreferences()
    {
        m_player.setMonoAudio(m_preferences.monoAudio());
        m_player.setGapless(m_preferences.gapless());
        m_player.setNormalizeVolume(m_preferences.normalizeVolume());
        m_player.setCrossfadeSeconds(m_preferences.effectiveCrossfadeSeconds());
        updateMenubarItem();
        if (m_window) {
            m_window->setYouTubeEnabled(m_preferences.youtubeMusic());
            m_window->setYouTubeAccount(m_auth.isSignedIn());
        }
        // Al encender YouTube Music, o si el servicio no se había consultado,
        // se mira si hay sesión guardada para habilitar «Iniciar sesión».
        if (m_preferences.youtubeMusic() && m_auth.state() == core::YouTubeAuth::State::Unknown)
            m_auth.refreshStatus();
        m_settings.sync();
    }

    // El reproductor de la barra superior, si está encendido en Ajustes.
    void updateMenubarItem()
    {
        const bool wanted = ui::StatusItem::isSupported() && m_preferences.menubarPlayer();
        if (!wanted) {
            m_item.reset();
            return;
        }
        if (m_item)
            return;
        m_item = std::make_unique<views::NowPlayingItem>(m_player);
        m_item->onOpenApplication = [this] { showWindow(); };
    }

    void updaterChanged()
    {
        using State = core::Updater::State;
        if (m_updater.state() == State::Available) {
            if (m_preferences.updatePolicy() == core::UpdatePolicy::Automatic) {
                m_updater.install();
            } else {
                m_notifier.notify(i18n::tr("Actualización disponible"),
                                  std::string(i18n::tr("Ya está publicada la versión ")) + m_updater.latestVersion()
                                          + i18n::tr(". Instálala desde Ajustes → Actualizaciones."));
            }
        } else if (m_updater.state() == State::Installed) {
            m_notifier.notify(i18n::tr("Actualización instalada"),
                              std::string(i18n::tr("Reinicia ")) + version::kName + i18n::tr(" para usar la versión ")
                                      + m_updater.latestVersion() + ".");
        }
    }

    void showWindow(const std::string& token = {})
    {
        m_closing = false;
        if (m_window) {
            m_window->window().activate(token);
            return;
        }
        m_window = std::make_unique<views::MainWindow>(m_library, m_player, m_backend, m_covers, m_downloads,
                                                       m_preferences, m_updater, m_auth);
        m_window->setYouTubeEnabled(m_preferences.youtubeMusic());
        m_window->setYouTubeAccount(m_auth.isSignedIn());
        m_window->notifies = [this] { return m_notifier.isEnabled(); };
        m_window->onNotifies = [this](bool notifies) {
            m_notifier.setEnabled(notifies);
            remember();
        };
        m_window->equalizerPresets = m_customPresets;
        m_window->onEqualizerPresets = [this](const std::vector<core::EqualizerPreset>& presets) {
            m_customPresets = presets;
            m_settings.setValue("equalizer/presets", core::Equalizer::encodeCustomPresets(m_customPresets));
            m_settings.sync();
        };
        m_window->window().onCloseRequested = [this] { closeWindow(); };
        if (m_destination)
            m_window->open(*m_destination);
        m_window->show();
        if (!token.empty())
            m_window->window().activate(token);
    }

    void closeWindow()
    {
        if (!m_item || !m_player.isPlaying()) {
            m_app.quit();
            return;
        }
        // La ventana está atendiendo su propio cierre.
        m_closing = true;
        m_app.loop().post([this] {
            if (!std::exchange(m_closing, false) || !m_window)
                return;
            m_destination = m_window->destination();
            m_window.reset();
            if (!m_settings.boolValue("window/explained")) {
                m_settings.setValue("window/explained", true);
                m_settings.sync();
                m_notifier.notify(i18n::tr("La música sigue sonando"),
                                  i18n::tr("Contrólala desde la barra superior. Para salir, clic derecho en la canción."));
            }
        });
    }

    ui::Application& m_app;
    core::LocalLibrary m_library;
    core::Backend m_backend;
    core::OnlineCovers m_covers;
    core::Downloads m_downloads;
    core::Player m_player;
    core::FileOpener m_opener;
    std::vector<core::EqualizerPreset> m_customPresets;
    base::Settings m_settings;
    core::Mpris m_mpris;
    core::Notifier m_notifier;
    core::Preferences m_preferences;
    core::Updater m_updater;
    core::YouTubeAuth m_auth;
    std::unique_ptr<views::MainWindow> m_window;
    std::unique_ptr<views::NowPlayingItem> m_item;
    // Donde se quedó la ventana cerrada.
    std::optional<views::Destination> m_destination;
    bool m_closing = false;
    base::Timer m_saving;
    base::Timer m_updateCheck;
    base::Subscription m_changed;
    base::Subscription m_equalizerChanged;
    base::Subscription m_preferencesChanged;
    base::Subscription m_updaterChanged;
    base::Subscription m_authChanged;
};

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--version") {
            std::printf("%s %s\n", version::kName, version::kVersion);
            return 0;
        }
    }
    i18n::init();
    migrateLegacyData();
    ui::Application app(argc, argv);
    app.setApplicationId("cutefish-music");
    // mpv necesita el punto decimal, también si cambia el idioma.
    const auto language = app.languageChanged.connect([] { std::setlocale(LC_NUMERIC, "C"); });
    views::registerGlyphs();
    // Apariencia del escritorio: si se reduce la transparencia, sin desenfoques.
    views::TransparencyWatcher transparency;

    const std::vector<std::string> files = core::localFiles({argv + std::min(argc, 1), argv + argc});
    core::Instance instance(app.sessionBus());
    switch (instance.start(files, app.takeActivationToken())) {
    case core::Instance::Result::First:
        break;
    case core::Instance::Result::Forwarded:
        return 0;
    case core::Instance::Result::Failed:
        std::fprintf(stderr, "cutefish-music: ya está abierto, pero no responde\n");
        return 1;
    }

    try {
        Session session(app, instance);
        session.start(files);
        const int result = app.run();
        session.remember();
        return result;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "cutefish-music: %s\n", error.what());
        return 1;
    }
}
