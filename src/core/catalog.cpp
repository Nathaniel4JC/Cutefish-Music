#include "core/catalog.h"

#include <utility>

using cutefish::base::json::Value;

namespace core {

const char* kindName(Card::Kind kind)
{
    switch (kind) {
    case Card::Kind::Album: return "album";
    case Card::Kind::Artist: return "artist";
    case Card::Kind::Playlist: return "playlist";
    }
    return "";
}

std::vector<Card> readCards(const Value& cards)
{
    std::vector<Card> read;
    for (const Value& value : cards.toArray()) {
        Card card;
        const std::string kind = value["kind"].toString();
        if (kind == "artist")
            card.kind = Card::Kind::Artist;
        else if (kind == "playlist")
            card.kind = Card::Kind::Playlist;
        else if (kind != "album")
            continue;
        card.id = value["id"].toString();
        if (card.id.empty())
            continue;
        card.title = value["title"].toString();
        card.subtitle = value["subtitle"].toString();
        card.coverUrl = largestCover(value["thumbs"]);
        read.push_back(std::move(card));
    }
    return read;
}

std::string largestCover(const Value& thumbs)
{
    // De menor a mayor.
    const auto& covers = thumbs.toArray();
    return covers.empty() ? std::string() : covers.back()["url"].toString();
}

Card artistOf(const Track& track)
{
    return {Card::Kind::Artist, track.artistId, track.groupArtist(), {}, {}};
}

Value artistParams(const Card& artist)
{
    return Value::object({{"id", artist.id}, {"name", artist.title}});
}

} // namespace core
