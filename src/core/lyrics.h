#pragma once

#include "core/library.h"

#include "base/json.h"

#include <string>
#include <vector>

namespace core {

// Los tiempos, en segundos de la canción.
struct LyricWord
{
    std::string text;
    double start = 0;
    double end = 0;
};

struct LyricLine
{
    double start = 0;
    double end = 0;
    // Ninguna: un tramo sin voz, o el hueco entre estrofas sin tiempos.
    std::vector<LyricWord> words;
    // La segunda voz de un dueto.
    bool right = false;
};

struct Lyrics
{
    // Las líneas tienen tiempos.
    bool synced = false;
    // Lo que se adelanta la letra a la música para verla a tiempo.
    double lead = 0;
    // Quién la publica.
    std::string source;
    std::vector<LyricLine> lines;

    // La línea que se canta en este segundo, o -1 si aún ninguna.
    int lineAt(double position) const;
};

// Lo que el servicio necesita para encontrar la letra. De una canción del
// disco solo salen sus datos, nunca el archivo.
cutefish::base::json::Value lyricsParams(const Track& track);
// Sin líneas si no hay letra.
Lyrics parseLyrics(const cutefish::base::json::Value& result);

} // namespace core
