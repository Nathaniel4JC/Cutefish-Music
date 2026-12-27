#pragma once

#include "core/library.h"

#include <memory>
#include <string>

namespace core {

class Backend;

// Baja de una en una las canciones de YouTube que la biblioteca quiere tener
// sin conexión. Lo pendiente está en la biblioteca, así que al volver a abrir
// la aplicación sigue donde iba.
class Downloads
{
public:
    // Cómo terminó una tanda.
    struct Result
    {
        size_t downloaded = 0;
        size_t failed = 0;
        // El motivo del último fallo.
        std::string error;
    };

    // `directory` es suyo.
    Downloads(Library& library, Backend& backend, std::string directory);

    // Empieza con lo pendiente. Lo que se pida después empieza solo.
    void start();

    cutefish::base::Signal<Result> finished;

private:
    void next();
    void complete(TrackId id, const std::string& path, const std::string& error);

    Library& m_library;
    Backend& m_backend;
    std::string m_directory;
    bool m_active = false;
    // La biblioteca no pudo anotar un resultado: seguir repetiría lo mismo.
    bool m_halted = false;
    Result m_result;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
    cutefish::base::Subscription m_libraryChanged;
};

} // namespace core
