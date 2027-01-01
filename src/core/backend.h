#pragma once

#include "core/library.h"

#include "base/json.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cutefish::base {
class Process;
}

namespace core {

// El servicio de YouTube Music (backend/), en un proceso aparte: arranca con
// el primer pedido y termina con la aplicación. Si se cae, el siguiente pedido
// lo levanta otra vez.
class Backend
{
public:
    // El motivo del fallo, vacío si salió bien.
    using Answer = std::function<void(const cutefish::base::json::Value& result, const std::string& error)>;

    // `cacheDirectory` es suyo. `cookieFile` guarda la sesión de YouTube
    // Music del usuario, si la hay.
    Backend(std::string program, std::string cacheDirectory, std::string cookieFile = {});
    virtual ~Backend();

    Backend(const Backend&) = delete;
    Backend& operator=(const Backend&) = delete;

    // La respuesta llega siempre después, por el bucle de eventos.
    virtual void call(const std::string& method, cutefish::base::json::Value params, Answer answer);

private:
    bool start();
    void read(std::string_view text);
    void receive(const std::string& line);
    void failPending(const std::string& error);

    std::string m_program;
    std::string m_cacheDirectory;
    std::string m_cookieFile;
    std::unique_ptr<cutefish::base::Process> m_process;
    std::string m_buffer;
    int m_lastId = 0;
    std::map<int, Answer> m_pending;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
};

// Lo que el servicio necesita para encontrar el audio de una canción.
cutefish::base::json::Value streamParams(const Track& track);

// Las canciones de una respuesta, anotadas en `library`.
std::vector<TrackId> addOnlineTracks(Library& library, const cutefish::base::json::Value& tracks);

} // namespace core
