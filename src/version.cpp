#include "version.h"

#include "i18n.h"

namespace version {

// CMakeLists.txt lee de aquí la versión del proyecto.
// Esta edición empieza en 0.0.1 y sube el último número en cada cambio.
const char* const kVersion = "0.0.13";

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
