#pragma once

#include "core/library.h"

#include "base/json.h"

#include <string>
#include <vector>

namespace core {

// Un álbum, artista o playlist de YouTube que se puede abrir.
struct Card
{
    enum class Kind {
        Album,
        Artist,
        Playlist,
    };

    Kind kind = Kind::Album;
    // Vacío en un artista del que solo se sabe el nombre.
    std::string id;
    std::string title;
    std::string subtitle;
    std::string coverUrl;
};

// Como lo escribe el servicio: "album", "artist", "playlist".
const char* kindName(Card::Kind kind);

std::vector<Card> readCards(const cutefish::base::json::Value& cards);
// La imagen más grande de una lista `thumbs`; vacía si no hay.
std::string largestCover(const cutefish::base::json::Value& thumbs);

// El artista principal de una canción, también si es del disco.
Card artistOf(const Track& track);
// Lo que piden `artist` y `artistSongs`.
cutefish::base::json::Value artistParams(const Card& artist);

} // namespace core
