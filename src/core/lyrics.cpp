#include "core/lyrics.h"

#include <algorithm>
#include <utility>

using cutefish::base::json::Value;

namespace core {

// Los de Apolo Music y ytm-rs.
static constexpr double kWordLead = 0.150;
static constexpr double kLineLead = 0.115;

int Lyrics::lineAt(double position) const
{
    if (!synced)
        return -1;
    const auto next = std::ranges::upper_bound(lines, position + lead, {}, &LyricLine::start);
    return int(next - lines.begin()) - 1;
}

Value lyricsParams(const Track& track)
{
    // El artista del disco de una recopilación local no sirve para buscar.
    Value artist = Value::object({{"name", track.isOnline() ? track.groupArtist() : track.artist}});
    return Value::object({{"id", track.videoId},
                          {"title", track.title},
                          {"artists", Value(Value::Array {std::move(artist)})},
                          {"album", Value::object({{"name", track.album}})},
                          {"duration", track.duration}});
}

Lyrics parseLyrics(const Value& result)
{
    Lyrics lyrics;
    lyrics.synced = result["synced"].toBool();
    lyrics.lead = !lyrics.synced ? 0 : result["byWord"].toBool() ? kWordLead : kLineLead;
    lyrics.source = result["source"].toString();
    for (const Value& value : result["lines"].toArray()) {
        LyricLine line;
        line.start = value["start"].toDouble() / 1000;
        line.end = value["end"].toDouble() / 1000;
        line.right = value["right"].toBool();
        for (const Value& word : value["words"].toArray())
            line.words.push_back({word[0].toString(), word[1].toDouble() / 1000, word[2].toDouble() / 1000});
        lyrics.lines.push_back(std::move(line));
    }
    // lineAt busca por mitades.
    std::ranges::stable_sort(lyrics.lines, {}, &LyricLine::start);
    return lyrics;
}

} // namespace core
