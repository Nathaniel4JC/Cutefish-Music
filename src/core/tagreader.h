#pragma once

#include "core/library.h"

#include <map>
#include <optional>
#include <string>

namespace core {

// Si la extensión es de un formato de audio que se sabe leer.
bool isAudioFile(const std::string& path);

// Lee las etiquetas de los archivos y saca sus carátulas. Es de un solo hilo.
class TagReader
{
public:
    // Las carátulas que van dentro de los archivos se guardan en `coverDirectory`.
    explicit TagReader(std::string coverDirectory);

    // Lo que dice el archivo, sin rellenar lo que falta, salvo el título.
    // Nada si no es audio que se pueda leer.
    std::optional<Track> read(const std::string& path);

private:
    std::string saveCover(const char* data, size_t size) const;
    // cover.jpg, folder.png... junto a la canción.
    const std::string& folderCover(const std::string& directory);

    std::string m_coverDirectory;
    std::map<std::string, std::string> m_folderCovers;
};

// Escribe en el archivo los datos y la carátula de la canción.
void writeTags(const Track& track, const std::string& path);

} // namespace core
