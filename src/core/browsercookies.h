#pragma once

#include <optional>
#include <string>

namespace core {

// Una sesión de Google encontrada en un navegador instalado.
struct BrowserSession
{
    // «Firefox», «Chromium», «Brave»…
    std::string browser;
    // Las cookies como las espera la cabecera Cookie: «nombre=valor; …».
    std::string cookie;
};

// Busca en los navegadores del usuario (Firefox y los basados en Chromium)
// una sesión de Google iniciada en music.youtube.com. Devuelve la más
// reciente que sirva para firmar peticiones de YouTube Music.
std::optional<BrowserSession> findBrowserSession();

} // namespace core
