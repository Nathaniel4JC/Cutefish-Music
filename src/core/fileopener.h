#pragma once

#include "core/library.h"

#include <memory>
#include <string>
#include <vector>

namespace core {

class Player;

// Reproduce archivos del disco. Los que no están en la biblioteca se añaden
// primero.
class FileOpener
{
public:
    FileOpener(Library& library, Player& player);

    // Rutas absolutas y sin enlaces.
    void open(const std::vector<std::string>& paths);

private:
    // Las que ya están en la biblioteca, en el orden pedido.
    std::vector<TrackId> found() const;
    void imported();
    void play(std::vector<TrackId> tracks);

    Library& m_library;
    Player& m_player;
    // Lo pedido, mientras se lee.
    std::vector<std::string> m_pending;
    std::shared_ptr<char> m_alive = std::make_shared<char>();
    cutefish::base::Subscription m_importFinished;
};

} // namespace core
