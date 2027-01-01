#include "i18n.h"

#include <cstdlib>
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace i18n {
namespace {

enum class Language { English, Spanish };
Language g_language = Language::English;

using Catalog = std::unordered_map<std::string_view, const char*>;

const Catalog& english()
{
    static const Catalog catalog = {
        {" a «", " to \""},
        {" canciones", " songs"},
        {" canción", " song"},
        {" en la biblioteca", " in the library"},
        {" no se borran.", " are not deleted."},
        {" suscriptores", " subscribers"},
        {" · Leyendo música…", " · Scanning music…"},
        {" álbum", " album"},
        {" álbumes", " albums"},
        {". No se pudieron leer ", ". Could not read "},
        {"9 bandas · 62 Hz – 16 kHz · −12 a +12 dB", "9 bands · 62 Hz – 16 kHz · -12 to +12 dB"},
        {"Abrir", "Open"},
        {"Abrir ", "Open "},
        {"Abrir Music", "Open Music"},
        {"Acerca de ", "About "},
        {"Acústica", "Acoustic"},
        {"Activar sonido", "Unmute"},
        {"Agudos", "Treble"},
        {"Aleatorio", "Shuffle"},
        {"Anterior", "Previous"},
        {"Archivo", "File"},
        {"Artista", "Artist"},
        {"Artista desconocido", "Unknown Artist"},
        {"Artistas", "Artists"},
        {"Avisar al cambiar de canción", "Notify on Song Change"},
        {"Aún no tienes favoritos", "No favourites yet"},
        {"Añadidas hace poco", "Recently Added"},
        {"Añadir", "Add"},
        {"Añadir a la lista", "Add to Playlist"},
        {"Añadir archivos", "Add Files"},
        {"Añadir archivos…", "Add Files…"},
        {"Añadir carpeta", "Add Folder"},
        {"Añadir carpeta…", "Add Folder…"},
        {"Añadir música", "Add music"},
        {"Biblioteca", "Library"},
        {"Borrar la descarga", "Delete Download"},
        {"Busca una canción en YouTube y pulsa + para guardarla aquí", "Search for a song on YouTube and press + to save it here"},
        {"Buscando la letra…", "Looking for lyrics…"},
        {"Buscando…", "Searching…"},
        {"Buscar", "Search"},
        {"Buscar cambios en las carpetas", "Rescan Folders"},
        {"Buscar en YouTube", "Search YouTube"},
        {"Cambiar nombre", "Rename"},
        {"Cambiar nombre…", "Rename…"},
        {"Cambiar repetición", "Cycle Repeat"},
        {"Cancelar", "Cancel"},
        {"Desactivado", "Off"},
        {"Cancelar la descarga", "Cancel Download"},
        {"Canciones", "Songs"},
        {"Cargando…", "Loading…"},
        {"Cerrar", "Close"},
        {"Clásica", "Classical"},
        {"Controles", "Controls"},
        {"Contrólala desde la barra superior. Para salir, clic derecho en la canción.", "Control it from the top bar. To quit, right-click the song."},
        {"Crear", "Create"},
        {"Desarrollado por", "Developed by"},
        {"Descargadas", "Downloaded"},
        {"Descargar", "Download"},
        {"Descargar para escuchar sin conexión", "Download to listen offline"},
        {"Disponible sin conexión", "Available Offline"},
        {"Duración", "Duration"},
        {"Ecualizador", "Equalizer"},
        {"El servicio de YouTube se detuvo", "The YouTube service stopped"},
        {"Electrónica", "Electronic"},
        {"Elige dónde la guardas, o arrástrala hasta esta ventana.", "Choose where your music is stored, or drag it into this window."},
        {"Eliminar", "Delete"},
        {"Eliminar lista…", "Delete Playlist…"},
        {"Escribe en el buscador una canción o un artista", "Type a song or artist in the search bar"},
        {"Esta canción no tiene letra disponible", "No lyrics available for this song"},
        {"Guardada en la biblioteca", "Saved to the library"},
        {"Guardadas", "Saved"},
        {"Guardadas de YouTube", "Saved from YouTube"},
        {"Fundido cruzado", "Crossfade"},
        {"Guardar", "Save"},
        {"Guardar en la biblioteca", "Save to Library"},
        {"Guardar…", "Save…"},
        {"Género", "Genre"},
        {"Favoritos", "Favourites"},
        {"Géneros", "Genres"},
        {"Graves", "Bass"},
        {"Haz clic derecho en una canción y elige «Añadir a la lista»", "Right-click a song and choose \"Add to Playlist\""},
        {"Haz doble clic en una canción", "Double-click a song"},
        {"Hecho con Cutefish Toolkit, mpv, TagLib y SQLite", "Built with Cutefish Toolkit, mpv, TagLib and SQLite"},
        {"Ir al artista", "Go to artist"},
        {"La música sigue sonando", "Music is still playing"},
        {"Las canciones siguen en la biblioteca.", "The songs remain in the library."},
        {"Letra de ", "Lyrics from "},
        {"Letra de la canción", "Song Lyrics"},
        {"Leyendo música…", "Scanning music…"},
        {"Listas", "Playlists"},
        {"Los archivos no se borran.", "Your files are not deleted."},
        {"Música", "Music"},
        {"Nada en reproducción", "Nothing playing"},
        {"No hay artistas parecidos", "No similar artists"},
        {"No hay canciones", "No songs"},
        {"No hay canciones nuevas", "No new songs"},
        {"No hay playlists", "No playlists"},
        {"No hay álbumes", "No albums"},
        {"No se pudieron descargar ", "Could not download "},
        {"No se pudo abrir el servicio de YouTube", "Could not start the YouTube service"},
        {"No se pudo buscar la letra", "Could not find lyrics"},
        {"No se pudo iniciar mpv", "Could not start mpv"},
        {"No se pudo iniciar mpv: ", "Could not start mpv: "},
        {"No se pudo reproducir «", "Could not play \""},
        {"No se puede abrir la biblioteca ", "Cannot open the library "},
        {"Me gusta", "Like"},
        {"Nombre de la lista", "Playlist Name"},
        {"Nombre del preset", "Preset name"},
        {"Nueva lista", "New Playlist"},
        {"Nueva lista…", "New Playlist…"},
        {"Ocultar la letra", "Hide lyrics"},
        {"Parecidos", "Similar"},
        {"Pausar", "Pause"},
        {"Personalizado", "Custom"},
        {"Plano", "Flat"},
        {"Playlist", "Playlist"},
        {"Playlists", "Playlists"},
        {"Presets del ecualizador", "Equalizer presets"},
        {"Pulsa la nube de una canción guardada para tenerla sin conexión", "Click the cloud on a saved song to listen to it offline"},
        {"Quitar", "Remove"},
        {"Quitar me gusta", "Unlike"},
        {"Quitar carpeta", "Remove Folder"},
        {"Quitar de esta lista", "Remove from This Playlist"},
        {"Quitar de la biblioteca…", "Remove from Library…"},
        {"Repetir: no", "Repeat: Off"},
        {"Repetir: todo", "Repeat: All"},
        {"Repetir: una canción", "Repeat: One Song"},
        {"Reproducir", "Play"},
        {"Reproducir a continuación", "Play Next"},
        {"Reproducir en modo aleatorio", "Play Shuffled"},
        {"Reproducir o pausar", "Play or Pause"},
        {"Reproducir solo a este artista", "Play Only This Artist"},
        {"Reproductor de música para Cutefish", "Music player for Cutefish"},
        {"Restablecer", "Reset"},
        {"Reuniendo sus discos…", "Gathering albums…"},
        {"Saldrán de la biblioteca y de tus listas. ", "They will be removed from the library and your playlists. "},
        {"Salir", "Quit"},
        {"segundo", "second"},
        {"segundos", "seconds"},
        {"Se añadieron ", "Added "},
        {"Se añadió 1 canción", "Added 1 song"},
        {"Se borrarán las descargas de YouTube, pero no tus archivos.", "YouTube downloads will be deleted, but your files will not."},
        {"Siguiente", "Next"},
        {"Silenciar", "Mute"},
        {"Sin género", "Unknown Genre"},
        {"Sin resultados para «", "No results for \""},
        {"Sin título", "Untitled"},
        {"Solo sonará esta canción. ", "Only this song will play. "},
        {"Sus canciones saldrán de la biblioteca y de tus listas. Los archivos de ", "Its songs will be removed from the library and your playlists. Files in "},
        {"Todavía no hay música", "No music yet"},
        {"Todos", "All"},
        {"Todos los archivos", "All Files"},
        {"Título", "Title"},
        {"Varios artistas", "Various Artists"},
        {"Ver la letra", "View Lyrics"},
        {"Versión ", "Version "},
        {"Voz", "Vocal"},
        {"Visualización", "View"},
        {"Volver", "Back"},
        {"Ya estaba en «", "Already in \""},
        {"YouTube gracias a ytm-rs, de grapedjuice", "YouTube powered by ytm-rs, by grapedjuice"},
        {"canciones", "songs"},
        {"canciones añadidas", "songs added"},
        {"canciones descargadas", "songs downloaded"},
        {"canción", "song"},
        {"canción añadida", "song added"},
        {"canción descargada", "song downloaded"},
        {"error desconocido", "unknown error"},
        {"»", "\""},
        {"»: ", "\": "},
        {"»?", "\"?"},
        {"¿Eliminar «", "Delete \""},
        {"¿Quitar ", "Remove "},
        {"¿Quitar la carpeta?", "Remove folder?"},
        {"Álbum", "Album"},
        {"Álbum desconocido", "Unknown Album"},
        {"Álbumes", "Albums"},
        {"Reproducción", "Playback"},
        {"Audio mono", "Mono Audio"},
        {"Reproducción sin cortes", "Gapless Playback"},
        {"Normalizar el volumen", "Normalize Volume"},
        {"Barra superior", "Top Bar"},
        {"Mostrar el reproductor en la barra superior", "Show the Menubar Player"},
        {"YouTube Music", "YouTube Music"},
        {"Activar YouTube Music", "Enable YouTube Music"},
        {"Cuando haya una versión nueva:", "When an update is available:"},
        {"Preguntar antes de instalar", "Ask before downloading and installing"},
        {"Instalar automáticamente", "Download and install automatically"},
        {"Buscar actualizaciones", "Check for Updates"},
        {"Descargar e instalar", "Download and Install"},
        {"Comprobando la sesión de YouTube Music…", "Checking your YouTube Music session…"},
        {"Sin sesión en YouTube Music", "Not signed in to YouTube Music"},
        {"Iniciar sesión…", "Sign In…"},
        {"Inicia sesión en el navegador que se abrió", "Sign in with the browser window that just opened"},
        {"Comprobando la sesión…", "Checking your session…"},
        {"Sesión iniciada en YouTube Music", "Signed in to YouTube Music"},
        {"Cerrar sesión", "Sign Out"},
        {"Reintentar", "Try Again"},
        {"Versión actual: ", "Current version: "},
        {"Buscando actualizaciones…", "Checking for updates…"},
        {"Tienes la última versión (", "You have the latest version ("},
        {"Hay una versión nueva: ", "A new version is available: "},
        {"Descargando la versión ", "Downloading version "},
        {"Instalando la versión ", "Installing version "},
        {" instalada. Reinicia ", " installed. Restart "},
        {" para usarla.", " to use it."},
        {"Ajustes", "Settings"},
        {"Ajustes…", "Settings…"},
        {"No se pudo comprobar si hay actualizaciones", "Could not check for updates"},
        {"GitHub devolvió una respuesta que no se entiende", "GitHub returned a response that could not be understood"},
        {"La última versión no tiene número", "The latest release has no version number"},
        {"La última versión no trae un paquete para esta arquitectura", "The latest release has no package for this architecture"},
        {"No se pudo descargar la actualización", "Could not download the update"},
        {"No se pudo instalar la actualización", "Could not install the update"},
        {"No se encontró curl para comprobar las actualizaciones", "curl was not found to check for updates"},
        {"No se pudo pedir permiso para instalar la actualización", "Could not ask for permission to install the update"},
        {"No se encontró la sesión del navegador", "The browser session was not found"},
        {"YouTube no aceptó la sesión del navegador", "YouTube did not accept the browser session"},
        {"Actualización disponible", "Update Available"},
        {"Ya está publicada la versión ", "Version "},
        {". Instálala desde Ajustes → Actualizaciones.", " is now available. Install it from Settings → Updates."},
        {"Actualización instalada", "Update Installed"},
        {"Reinicia ", "Restart "},
        {" para usar la versión ", " to use version "},
        {"Tu biblioteca", "Your Library"},
        {"No hay nada en tu biblioteca de YouTube Music", "There is nothing in your YouTube Music library"},
        {"Actualizaciones", "Updates"},
    };
    return catalog;
}

bool startsWith(std::string_view text, std::string_view prefix)
{
    return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}

const char* env(const char* name)
{
    return std::getenv(name);
}

} // namespace

void init()
{
    // CUTEFISH_MUSIC_LANG wins (APOLO_LANG is still accepted). Si no, se sigue
    // el idioma del sistema: el que Cutefish mantiene en LC_ALL, LC_MESSAGES o
    // LANG. Los idiomas sin traducción propia se quedan en inglés.
    const char* chosen = env("CUTEFISH_MUSIC_LANG");
    if (!chosen || !*chosen)
        chosen = env("APOLO_LANG");
    if (!chosen || !*chosen)
        chosen = env("LC_ALL");
    if (!chosen || !*chosen)
        chosen = env("LC_MESSAGES");
    if (!chosen || !*chosen)
        chosen = env("LANG");
    g_language = Language::English;
    if (chosen && *chosen)
        setLanguage(chosen);
}

bool setLanguage(const char* code)
{
    if (!code)
        return false;
    const std::string_view value(code);
    if (startsWith(value, "es")) {
        g_language = Language::Spanish;
        return true;
    }
    if (startsWith(value, "en")) {
        g_language = Language::English;
        return true;
    }
    return false;
}

const char* language()
{
    return g_language == Language::English ? "en" : "es";
}

const char* tr(const char* spanish)
{
    if (!spanish)
        return "";
    if (g_language == Language::Spanish)
        return spanish;
    const auto& catalog = english();
    const auto found = catalog.find(spanish);
    return found == catalog.end() ? spanish : found->second;
}

} // namespace i18n
