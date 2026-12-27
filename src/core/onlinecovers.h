#pragma once

#include "core/library.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace core {

class Backend;

// Baja las carátulas de las canciones de YouTube, unas pocas a la vez. Cada
// una llega a la biblioteca con Library::setCover.
class OnlineCovers
{
public:
    // `directory` es suyo.
    OnlineCovers(Library& library, Backend& backend, std::string directory);

    // Las que falten de estas canciones, antes que lo ya pedido.
    void request(const std::vector<TrackId>& tracks);
    // Las que falten de la biblioteca. También borra las que hace tiempo se
    // bajaron para una búsqueda y nadie guardó.
    void refresh();

private:
    void next();
    std::string pathFor(const std::string& url) const;

    Library& m_library;
    Backend& m_backend;
    std::string m_directory;
    // La última es la siguiente.
    std::vector<std::string> m_waiting;
    std::set<std::string> m_active;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
};

} // namespace core
