#pragma once

#include "base/signal.h"

#include <memory>
#include <string>

namespace cutefish::base {
class Process;
}

namespace core {

// Busca versiones nuevas en GitHub y, si se pide, descarga e instala el
// paquete de Debian con la ayuda de pkexec.
class Updater
{
public:
    enum class State {
        Idle,
        Checking,
        UpToDate,
        Available,
        Downloading,
        Installing,
        Installed,
        Failed,
    };

    // `currentVersion` es la de esta aplicación, como «1.0.0».
    explicit Updater(std::string currentVersion);
    ~Updater();

    // Pregunta a GitHub por la última versión publicada.
    void check();
    // Descarga e instala la versión encontrada.
    void install();
    // Instalación automática: solo si hay una nueva.
    void installIfAvailable();

    State state() const { return m_state; }
    bool isBusy() const { return m_state == State::Checking || m_state == State::Downloading || m_state == State::Installing; }
    bool updateAvailable() const { return m_hasUpdate; }
    const std::string& latestVersion() const { return m_latestVersion; }
    // El motivo del último fallo.
    const std::string& error() const { return m_error; }

    // Cambió el estado, la versión o el error.
    cutefish::base::Signal<> changed;

private:
    void setState(State state);
    void fail(const std::string& error);
    void parseRelease(const std::string& body);
    void installDownloaded();

    std::string m_currentVersion;
    State m_state = State::Idle;
    bool m_hasUpdate = false;
    std::string m_latestVersion;
    std::string m_downloadUrl;
    std::string m_downloadPath;
    std::string m_error;
    std::unique_ptr<cutefish::base::Process> m_process;
};

// Compara dos versiones «X.Y.Z»; positivo si `a` es más nueva que `b`.
int compareVersions(const std::string& a, const std::string& b);

// El repositorio del que se descargan las versiones.
inline constexpr const char* kReleasesRepository = "Nathaniel4JC/Cutefish-Music";

} // namespace core
