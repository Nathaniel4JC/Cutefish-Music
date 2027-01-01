#include "core/updater.h"

#include "i18n.h"

#include "base/event_loop.h"
#include "base/json.h"
#include "base/paths.h"
#include "base/process.h"

#include <algorithm>
#include <filesystem>
#include <sstream>
#include <vector>

namespace core {

namespace {

std::vector<std::string> splitVersion(const std::string& version)
{
    std::vector<std::string> parts;
    std::string current;
    for (char c : version) {
        if (c == '.') {
            parts.push_back(current);
            current.clear();
        } else if (c >= '0' && c <= '9') {
            current += c;
        }
    }
    parts.push_back(current);
    return parts;
}

std::string trim(const std::string& text)
{
    const size_t first = text.find_first_not_of(" \t\n\r");
    return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t\n\r") - first + 1);
}

} // namespace

int compareVersions(const std::string& a, const std::string& b)
{
    const std::vector<std::string> left = splitVersion(a);
    const std::vector<std::string> right = splitVersion(b);
    const size_t count = std::max(left.size(), right.size());
    for (size_t i = 0; i < count; ++i) {
        const int x = i < left.size() && !left[i].empty() ? std::stoi(left[i]) : 0;
        const int y = i < right.size() && !right[i].empty() ? std::stoi(right[i]) : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

Updater::Updater(std::string currentVersion)
    : m_currentVersion(std::move(currentVersion))
{
}

Updater::~Updater() = default;

void Updater::setState(State state)
{
    m_state = state;
    changed.emit();
}

void Updater::fail(const std::string& error)
{
    m_error = error;
    setState(State::Failed);
}

void Updater::check()
{
    if (isBusy())
        return;
    m_error.clear();
    m_hasUpdate = false;
    setState(State::Checking);

    m_process = std::make_unique<cutefish::base::Process>();
    m_process->onFinished = [this](int exitCode, bool crashed) {
        const std::string output = m_process->standardOutput();
        if (crashed || exitCode != 0) {
            fail(i18n::tr("No se pudo comprobar si hay actualizaciones"));
            return;
        }
        parseRelease(output);
    };
    if (!m_process->start("curl", {"-fsSL", "--max-time", "20", "-H", "Accept: application/vnd.github+json",
                                   "-H", "User-Agent: cutefish-music",
                                   std::string("https://api.github.com/repos/") + kReleasesRepository + "/releases/latest"}))
        fail(i18n::tr("No se encontró curl para comprobar las actualizaciones"));
}

void Updater::parseRelease(const std::string& body)
{
    const auto parsed = cutefish::base::json::Value::parse(body);
    if (!parsed) {
        fail(i18n::tr("GitHub devolvió una respuesta que no se entiende"));
        return;
    }
    const auto& release = *parsed;
    std::string tag = release["tag_name"].toString();
    if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V'))
        tag.erase(0, 1);
    if (tag.empty()) {
        fail(i18n::tr("La última versión no tiene número"));
        return;
    }
    m_latestVersion = tag;
    m_hasUpdate = compareVersions(tag, m_currentVersion) > 0;
    m_downloadUrl.clear();
    for (const auto& asset : release["assets"].toArray()) {
        const std::string name = asset["name"].toString();
        const std::string url = asset["browser_download_url"].toString();
        if (name.size() > 4 && name.substr(name.size() - 4) == ".deb" && url.find("amd64") != std::string::npos) {
            m_downloadUrl = url;
            break;
        }
    }
    if (!m_hasUpdate) {
        setState(State::UpToDate);
        return;
    }
    if (m_downloadUrl.empty()) {
        m_hasUpdate = false;
        fail(i18n::tr("La última versión no trae un paquete para esta arquitectura"));
        return;
    }
    setState(State::Available);
}

void Updater::install()
{
    if (m_state != State::Available || m_downloadUrl.empty())
        return;
    namespace fs = std::filesystem;
    std::error_code error;
    const fs::path directory = fs::path(cutefish::base::paths::cacheHome()) / "cutefish-music" / "updates";
    fs::create_directories(directory, error);
    m_downloadPath = (directory / ("cutefish-music_" + m_latestVersion + "_amd64.deb")).string();
    m_error.clear();
    setState(State::Downloading);

    m_process = std::make_unique<cutefish::base::Process>();
    m_process->onFinished = [this](int exitCode, bool crashed) {
        if (crashed || exitCode != 0) {
            fail(i18n::tr("No se pudo descargar la actualización"));
            return;
        }
        // El proceso que avisa se sustituye al empezar el siguiente.
        cutefish::base::EventLoop::current()->post([this] {
            if (m_state == State::Downloading)
                installDownloaded();
        });
    };
    if (!m_process->start("curl", {"-fsSL", "--max-time", "300", "-o", m_downloadPath, m_downloadUrl}))
        fail(i18n::tr("No se pudo descargar la actualización"));
}

void Updater::installDownloaded()
{
    setState(State::Installing);
    m_process = std::make_unique<cutefish::base::Process>();
    m_process->onFinished = [this](int exitCode, bool crashed) {
        if (crashed || exitCode != 0) {
            fail(i18n::tr("No se pudo instalar la actualización"));
            return;
        }
        setState(State::Installed);
    };
    // apt instala el paquete local y lo que le falte; pide la contraseña con
    // el diálogo del sistema si hace falta.
    if (!m_process->start("pkexec", {"apt-get", "install", "-y", m_downloadPath}))
        fail(i18n::tr("No se pudo pedir permiso para instalar la actualización"));
}

void Updater::installIfAvailable()
{
    if (m_state == State::Idle || m_state == State::UpToDate || m_state == State::Failed)
        check();
    else if (m_state == State::Available)
        install();
}

} // namespace core
