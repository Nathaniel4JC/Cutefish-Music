#include "core/onlinecovers.h"

#include "core/backend.h"

#include "base/hash.h"

#include <algorithm>
#include <chrono>
#include <filesystem>

namespace fs = std::filesystem;
using cutefish::base::CryptographicHash;
using cutefish::base::json::Value;

namespace core {

static constexpr size_t kParallel = 6;
static constexpr std::chrono::hours kUnusedAge {24 * 30};

OnlineCovers::OnlineCovers(Library& library, Backend& backend, std::string directory)
    : m_library(library)
    , m_backend(backend)
    , m_directory(std::move(directory))
{
    std::error_code error;
    fs::create_directories(m_directory, error);
}

std::string OnlineCovers::pathFor(const std::string& url) const
{
    return m_directory + "/" + CryptographicHash::hashHex(url, CryptographicHash::Algorithm::Sha1) + ".jpg";
}

void OnlineCovers::request(const std::vector<TrackId>& tracks)
{
    std::vector<std::string> missing;
    // Al revés: la primera canción queda al final, que sale antes.
    for (auto id = tracks.rbegin(); id != tracks.rend(); ++id) {
        const Track* track = m_library.track(*id);
        if (!track || track->coverUrl.empty())
            continue;
        const std::string url = track->coverUrl;
        const std::string path = pathFor(url);
        std::error_code error;
        if (fs::exists(path, error)) {
            if (track->cover != path)
                m_library.setCover(url, path);
        } else if (!m_active.contains(url)) {
            std::erase(missing, url);
            missing.push_back(url);
        }
    }
    enqueue(std::move(missing));
}

void OnlineCovers::requestUrls(const std::vector<std::string>& urls)
{
    std::vector<std::string> missing;
    for (auto url = urls.rbegin(); url != urls.rend(); ++url) {
        if (url->empty() || m_active.contains(*url) || !find(*url).empty())
            continue;
        std::erase(missing, *url);
        missing.push_back(*url);
    }
    enqueue(std::move(missing));
}

std::string OnlineCovers::find(const std::string& url) const
{
    if (url.empty())
        return {};
    const std::string path = pathFor(url);
    std::error_code error;
    return fs::exists(path, error) ? path : std::string();
}

void OnlineCovers::enqueue(std::vector<std::string> missing)
{
    std::erase_if(m_waiting, [&](const std::string& url) { return std::ranges::find(missing, url) != missing.end(); });
    m_waiting.insert(m_waiting.end(), missing.begin(), missing.end());
    next();
}

void OnlineCovers::next()
{
    while (m_active.size() < kParallel && !m_waiting.empty()) {
        const std::string url = std::move(m_waiting.back());
        m_waiting.pop_back();
        m_active.insert(url);
        const std::string path = pathFor(url);
        m_backend.call("cover", Value::object({{"url", url}, {"path", path}}),
                       [this, url, path, alive = std::weak_ptr(m_alive)](const Value&, const std::string& error) {
                           if (alive.expired())
                               return;
                           m_active.erase(url);
                           if (error.empty())
                               m_library.setCover(url, path);
                           next();
                       });
    }
}

void OnlineCovers::refresh()
{
    std::vector<TrackId> online;
    std::set<std::string> used;
    for (const Track& track : m_library.tracks()) {
        if (track.isOnline()) {
            online.push_back(track.id);
            used.insert(pathFor(track.coverUrl));
        }
    }
    request(online);

    std::vector<fs::path> unused;
    std::error_code error;
    for (fs::directory_iterator it(m_directory, error), end; !error && it != end; it.increment(error)) {
        std::error_code ignored;
        const auto modified = it->last_write_time(ignored);
        if (!ignored && !used.contains(it->path().string()) && fs::file_time_type::clock::now() - modified > kUnusedAge)
            unused.push_back(it->path());
    }
    for (const fs::path& path : unused)
        fs::remove(path, error);
}

} // namespace core
