#include "core/backend.h"

#include "i18n.h"

#include "core/catalog.h"

#include "base/event_loop.h"
#include "base/process.h"

#include <utility>

using namespace cutefish::base;

namespace core {

Backend::Backend(std::string program, std::string cacheDirectory, std::string cookieFile)
    : m_program(std::move(program))
    , m_cacheDirectory(std::move(cacheDirectory))
    , m_cookieFile(std::move(cookieFile))
{
}

Backend::~Backend()
{
    if (m_process)
        m_process->onFinished = nullptr;
}

bool Backend::start()
{
    if (m_process && m_process->isRunning())
        return true;
    m_buffer.clear();
    m_process = std::make_unique<Process>();
    m_process->setStandardInputOpen(true);
    m_process->setStandardErrorForwarded(true);
    m_process->onStandardOutput = [this](std::string_view text) { read(text); };
    m_process->onFinished = [this](int, bool) { failPending(i18n::tr("El servicio de YouTube se detuvo")); };
    std::vector<std::string> arguments = {m_cacheDirectory};
    if (!m_cookieFile.empty())
        arguments.push_back(m_cookieFile);
    return m_process->start(m_program, arguments);
}

void Backend::call(const std::string& method, json::Value params, Answer answer)
{
    const int id = ++m_lastId;
    m_pending.emplace(id, std::move(answer));
    json::Value request = json::Value::object();
    request.insert("id", id);
    request.insert("method", method);
    request.insert("params", std::move(params));
    if (!start() || !m_process->writeStandardInput(request.serialize() + "\n"))
        failPending(i18n::tr("No se pudo abrir el servicio de YouTube"));
}

void Backend::read(std::string_view text)
{
    m_buffer += text;
    size_t start = 0;
    for (size_t end; (end = m_buffer.find('\n', start)) != std::string::npos; start = end + 1)
        receive(m_buffer.substr(start, end - start));
    m_buffer.erase(0, start);
}

void Backend::receive(const std::string& line)
{
    const auto message = json::Value::parse(line);
    if (!message)
        return;
    const auto found = m_pending.find(int((*message)["id"].toInt()));
    if (found == m_pending.end())
        return;
    const Answer answer = std::move(found->second);
    m_pending.erase(found);
    answer((*message)["result"], (*message)["error"].toString());
}

void Backend::failPending(const std::string& error)
{
    // Después, porque la respuesta puede pedir algo que reemplace el proceso
    // que está avisando.
    EventLoop::current()->post([this, error, failed = std::exchange(m_pending, {}), alive = std::weak_ptr(m_alive)] {
        for (const auto& [id, answer] : failed) {
            if (alive.expired())
                return;
            answer({}, error);
        }
    });
}

json::Value streamParams(const Track& track)
{
    json::Value artist = json::Value::object({{"name", track.groupArtist()}});
    return json::Value::object({{"id", track.videoId},
                                {"title", track.title},
                                {"artists", json::Value(json::Value::Array {std::move(artist)})},
                                {"duration", track.duration}});
}

std::vector<TrackId> addOnlineTracks(Library& library, const json::Value& tracks)
{
    std::vector<TrackId> ids;
    for (const json::Value& value : tracks.toArray()) {
        Track track;
        track.videoId = value["id"].toString();
        if (track.videoId.empty())
            continue;
        track.title = value["title"].toString();
        for (const json::Value& artist : value["artists"].toArray())
            track.artist += (track.artist.empty() ? "" : ", ") + artist["name"].toString();
        // El primero, para que un invitado no parta el álbum.
        track.albumArtist = value["artists"][0]["name"].toString();
        track.artistId = value["artists"][0]["id"].toString();
        track.coverUrl = largestCover(value["thumbs"]);
        track.album = value["album"]["name"].toString();
        track.duration = value["duration"].toDouble();
        track.number = int(value["track_nr"].toInt());
        ids.push_back(library.addOnline(std::move(track)));
    }
    return ids;
}

} // namespace core
