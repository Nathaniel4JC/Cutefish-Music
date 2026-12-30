#include "core/tagreader.h"

#include "i18n.h"

#include "base/file.h"

#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>
#include <taglib/tvariant.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string_view>

namespace fs = std::filesystem;

namespace core {

static std::string lowerExtension(const fs::path& path)
{
    std::string extension = path.extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return extension;
}

bool isAudioFile(const std::string& path)
{
    static constexpr std::array<std::string_view, 17> kExtensions {
        ".mp3", ".flac", ".ogg", ".oga", ".opus", ".m4a", ".m4b", ".aac", ".wav",
        ".aif", ".aiff", ".wma", ".ape", ".wv",   ".mpc", ".spx", ".tta",
    };
    return std::ranges::find(kExtensions, lowerExtension(path)) != kExtensions.end();
}

static std::string trimmed(const TagLib::String& text)
{
    return text.stripWhiteSpace().to8Bit(true);
}

// El título que falta sale del nombre: "03 - Artista - Título.mp3".
static void fillFromName(Track& track, const fs::path& path)
{
    // Por TagLib, que descarta los nombres que no son UTF-8.
    std::string name = trimmed(TagLib::String(path.stem().string(), TagLib::String::UTF8));
    size_t digits = 0;
    while (digits < name.size() && std::isdigit(static_cast<unsigned char>(name[digits])))
        ++digits;
    if (digits > 0 && digits <= 3) {
        const size_t rest = name.find_first_not_of(" .-_", digits);
        if (rest != std::string::npos && rest > digits) {
            if (track.number == 0)
                track.number = std::stoi(name.substr(0, digits));
            name.erase(0, rest);
        }
    }
    const size_t dash = name.find(" - ");
    if (track.artist.empty() && dash != std::string::npos && dash > 0 && dash + 3 < name.size()) {
        track.artist = name.substr(0, dash);
        name.erase(0, dash + 3);
    }
    track.title = name.empty() ? i18n::tr("Sin título") : name;
}

TagReader::TagReader(std::string coverDirectory)
    : m_coverDirectory(std::move(coverDirectory))
{
}

std::optional<Track> TagReader::read(const std::string& path)
{
    const TagLib::FileRef file(path.c_str());
    if (file.isNull() || !file.audioProperties() || file.audioProperties()->lengthInMilliseconds() <= 0)
        return std::nullopt;

    Track track;
    track.path = path;
    track.duration = file.audioProperties()->lengthInMilliseconds() / 1000.0;
    const TagLib::PropertyMap properties = file.properties();
    const auto text = [&](const char* key) {
        const auto found = properties.find(key);
        return found == properties.end() ? std::string() : trimmed(found->second.toString(", "));
    };
    if (const TagLib::Tag* tag = file.tag()) {
        track.title = trimmed(tag->title());
        track.artist = trimmed(tag->artist());
        track.album = trimmed(tag->album());
        track.genre = trimmed(tag->genre());
        track.number = int(tag->track());
        track.year = int(tag->year());
    }
    track.albumArtist = text("ALBUMARTIST");
    // "1/2": toInt() no acepta el resto.
    const std::string disc = text("DISCNUMBER");
    track.disc = std::max(0, std::atoi(disc.c_str()));
    if (track.title.empty())
        fillFromName(track, path);

    for (const TagLib::VariantMap& picture : file.complexProperties("PICTURE")) {
        const TagLib::ByteVector data = picture.value("data").toByteVector();
        track.cover = saveCover(data.data(), data.size());
        if (!track.cover.empty())
            break;
    }
    if (track.cover.empty())
        track.cover = folderCover(fs::path(path).parent_path().string());
    return track;
}

std::string TagReader::saveCover(const char* data, size_t size) const
{
    const std::string_view bytes(data, size);
    const char* extension = bytes.starts_with("\xFF\xD8")              ? "jpg"
                            : bytes.starts_with("\x89PNG")             ? "png"
                            : size > 12 && bytes.substr(8, 4) == "WEBP" ? "webp"
                                                                       : nullptr;
    if (!extension)
        return {};
    // FNV-1a: las canciones de un disco comparten el archivo.
    uint64_t hash = 14695981039346656037u;
    for (const char c : bytes)
        hash = (hash ^ uint8_t(c)) * 1099511628211u;
    char name[40];
    std::snprintf(name, sizeof(name), "/%016llx.%s", static_cast<unsigned long long>(hash), extension);
    const std::string path = m_coverDirectory + name;
    std::error_code error;
    if (fs::exists(path, error) || cutefish::base::file::writeAtomically(path, bytes))
        return path;
    return {};
}

void writeTags(const Track& track, const std::string& path)
{
    TagLib::FileRef file(path.c_str());
    if (file.isNull())
        return;
    TagLib::PropertyMap properties;
    const auto set = [&](const char* key, const std::string& value) {
        if (!value.empty())
            properties[key] = TagLib::StringList(TagLib::String(value, TagLib::String::UTF8));
    };
    set("TITLE", track.title);
    set("ARTIST", track.artist);
    set("ALBUM", track.album);
    set("ALBUMARTIST", track.albumArtist);
    set("TRACKNUMBER", track.number > 0 ? std::to_string(track.number) : "");
    file.setProperties(properties);
    if (const auto cover = cutefish::base::file::read(track.cover)) {
        file.setComplexProperties("PICTURE", {{{"data", TagLib::ByteVector(cover->data(), unsigned(cover->size()))},
                                               {"mimeType", TagLib::String("image/jpeg")}}});
    }
    file.save();
}

const std::string& TagReader::folderCover(const std::string& directory)
{
    const auto [entry, isNew] = m_folderCovers.try_emplace(directory);
    if (!isNew)
        return entry->second;
    static constexpr std::array<std::string_view, 4> kNames {"cover", "folder", "front", "album"};
    size_t best = kNames.size();
    std::error_code error;
    for (fs::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
        const std::string extension = lowerExtension(it->path());
        if (extension != ".jpg" && extension != ".jpeg" && extension != ".png" && extension != ".webp")
            continue;
        const std::string name = foldText(it->path().stem().string());
        const size_t rank = size_t(std::ranges::find(kNames, name) - kNames.begin());
        if (rank < best) {
            best = rank;
            entry->second = it->path().string();
        }
    }
    return entry->second;
}

} // namespace core
