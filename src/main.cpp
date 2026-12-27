#include "core/backend.h"
#include "core/downloads.h"
#include "core/locallibrary.h"
#include "core/mpris.h"
#include "core/mpvengine.h"
#include "core/onlinecovers.h"
#include "core/player.h"
#include "core/streamingengine.h"
#include "views/glyphs.h"
#include "views/mainwindow.h"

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

using namespace cutefish;

// Junto al ejecutable al probarla desde la carpeta de compilación.
static std::string backendProgram()
{
    std::error_code error;
    const auto beside = std::filesystem::read_symlink("/proc/self/exe", error).parent_path() / "apolo-backend";
    return std::filesystem::exists(beside, error) ? beside.string() : BACKEND_INSTALLED;
}

int main(int argc, char** argv)
{
    ui::Application app(argc, argv);
    app.setApplicationId("apolo-cutefish");
    // mpv necesita el punto decimal, también si cambia el idioma.
    const auto language = app.languageChanged.connect([] { std::setlocale(LC_NUMERIC, "C"); });
    views::registerGlyphs();

    try {
        core::LocalLibrary library(base::paths::dataHome() + "/reproductor/biblioteca.db",
                                   base::paths::cacheHome() + "/reproductor/caratulas");
        core::Backend backend(backendProgram(), base::paths::cacheHome() + "/reproductor/youtube");
        core::OnlineCovers covers(library, backend, base::paths::cacheHome() + "/reproductor/youtube/caratulas");
        core::Downloads downloads(library, backend, base::paths::dataHome() + "/reproductor/descargas");
        core::Player player(library, std::make_unique<core::StreamingEngine>(std::make_unique<core::MpvEngine>(), backend));
        base::Settings settings(base::paths::cutefishConfig("reproductor"));
        player.setVolume(settings.doubleValue("player/volume", player.volume()));
        player.setShuffle(settings.boolValue("player/shuffle"));
        player.setRepeat(core::Repeat(std::clamp<int64_t>(settings.intValue("player/repeat"), 0, 2)));

        core::Mpris mpris(app.sessionBus(), player);
        views::MainWindow window(library, player, backend, covers, downloads);
        mpris.onRaise = [&] { window.window().activate(); };
        mpris.onQuit = [&] { app.quit(); };
        window.show();
        library.rescan(false);
        covers.refresh();
        downloads.start();

        const auto remember = [&] {
            settings.setValue("player/volume", player.volume());
            settings.setValue("player/shuffle", player.shuffle());
            settings.setValue("player/repeat", int(player.repeat()));
            settings.sync();
        };
        // Se guarda al rato de cambiar, por si la aplicación no llega a
        // cerrarse bien; la espera junta los pasos de arrastrar el volumen.
        base::Timer saving;
        saving.setSingleShot(true);
        saving.setInterval(std::chrono::seconds(1));
        saving.onTimeout = remember;
        const auto changed = player.changed.connect([&] { saving.start(); });
        const int result = app.run();
        remember();
        return result;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "reproductor: %s\n", error.what());
        return 1;
    }
}
