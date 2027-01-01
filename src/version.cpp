#include "version.h"

#include "i18n.h"

namespace version {

// CMakeLists.txt lee de aquí la versión del proyecto.
// Cutefish Music: la versión se cambia solo aquí.
const char* const kVersion = "1.0.4";

const char* const kName = "Music";
const char* const kAuthor = "Nathaniel4JC";

const char* description()
{
    return i18n::tr("Reproductor de música para Cutefish");
}

const char* libraries()
{
    return i18n::tr("Hecho con Cutefish Toolkit, mpv, TagLib y SQLite");
}

const char* youtube()
{
    return i18n::tr("YouTube gracias a ytm-rs, de grapedjuice");
}

} // namespace version
