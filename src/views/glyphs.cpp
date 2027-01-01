#include "views/glyphs.h"

#include "ui/icon.h"

#include <string>
#include <utility>

namespace views {

void registerGlyphs()
{
    // El contenido de cada SVG de 24x24; los trazos heredan estos atributos.
    static constexpr std::pair<const char*, const char*> kGlyphs[] = {
        {"play", R"(<path d="M7.5 5.2v13.6a1 1 0 0 0 1.53.85l10.7-6.8a1 1 0 0 0 0-1.7L9.03 4.35A1 1 0 0 0 7.5 5.2z" fill="currentColor" stroke="none"/>)"},
        {"pause", R"(<rect x="6" y="4.5" width="4.2" height="15" rx="1.2" fill="currentColor" stroke="none"/><rect x="13.8" y="4.5" width="4.2" height="15" rx="1.2" fill="currentColor" stroke="none"/>)"},
        {"previous", R"(<path d="M11.6 6.9v10.2a.8.8 0 0 1-1.25.66L2.9 12.66a.8.8 0 0 1 0-1.32l7.45-5.1a.8.8 0 0 1 1.25.66zM21.4 6.9v10.2a.8.8 0 0 1-1.25.66l-7.45-5.1a.8.8 0 0 1 0-1.32l7.45-5.1a.8.8 0 0 1 1.25.66z" fill="currentColor" stroke="none"/>)"},
        {"next", R"(<path d="M12.4 6.9v10.2a.8.8 0 0 0 1.25.66l7.45-5.1a.8.8 0 0 0 0-1.32l-7.45-5.1a.8.8 0 0 0-1.25.66zM2.6 6.9v10.2a.8.8 0 0 0 1.25.66l7.45-5.1a.8.8 0 0 0 0-1.32l-7.45-5.1a.8.8 0 0 0-1.25.66z" fill="currentColor" stroke="none"/>)"},
        {"shuffle", R"(<path d="M3 7h3.2c1.5 0 2.8.7 3.6 1.9l4.4 6.2c.8 1.2 2.1 1.9 3.6 1.9H21M3 17h3.2c1.5 0 2.8-.7 3.6-1.9M14.2 8.9C15 7.700 16.300 7 17.800 7H21M18.500 4.300L21.200 7l-2.700 2.700M18.500 14.300l2.700 2.700-2.700 2.700"/>)"},
        {"repeat", R"(<path d="M4 11.500V10a3 3 0 0 1 3-3h13M20 12.500V14a3 3 0 0 1-3 3H4M17.300 4.300L20 7l-2.700 2.700M6.700 14.300L4 17l2.700 2.700"/>)"},
        {"repeat-one", R"(<path d="M4 11.500V10a3 3 0 0 1 3-3h13M20 12.500V14a3 3 0 0 1-3 3H4M17.300 4.300L20 7l-2.700 2.700M6.700 14.300L4 17l2.700 2.700M11 11l1.300-.9v4"/>)"},
        {"volume", R"(<path d="M3.500 9.600a1 1 0 0 1 1-1h2.600l4.050-3.400a.85.85 0 0 1 1.400.65v12.300a.85.85 0 0 1-1.400.65L7.100 15.400H4.500a1 1 0 0 1-1-1z" fill="currentColor" stroke="none"/><path d="M15.300 9.300a3.800 3.800 0 0 1 0 5.400M17.900 6.700a7.500 7.500 0 0 1 0 10.600"/>)"},
        {"muted", R"(<path d="M3.500 9.600a1 1 0 0 1 1-1h2.600l4.050-3.400a.85.85 0 0 1 1.400.65v12.300a.85.85 0 0 1-1.400.65L7.100 15.400H4.500a1 1 0 0 1-1-1z" fill="currentColor" stroke="none"/><path d="M16 9.500l5 5M21 9.500l-5 5"/>)"},
        {"song", R"(<path d="M9 17.500V6.300l10-2.300v11.200"/><circle cx="6.500" cy="17.500" r="2.500"/><circle cx="16.500" cy="15.200" r="2.500"/>)"},
        {"album", R"(<circle cx="12" cy="12" r="8.500"/><circle cx="12" cy="12" r="2.300"/>)"},
        {"artist", R"(<rect x="9" y="3" width="6" height="11" rx="3"/><path d="M5.500 11.500a6.500 6.500 0 0 0 13 0M12 18v3"/>)"},
        {"genre", R"(<path d="M4 4.800A.8.8 0 0 1 4.800 4h6.400a2 2 0 0 1 1.400.6l7 7a2 2 0 0 1 0 2.800l-5.200 5.200a2 2 0 0 1-2.800 0l-7-7a2 2 0 0 1-.6-1.400z"/><circle cx="8.500" cy="8.500" r="1.100" fill="currentColor"/>)"},
        {"online", R"(<circle cx="12" cy="12" r="8.500"/><path d="M10.200 8.700v6.600l5.400-3.300z" fill="currentColor"/>)"},
        {"cloud", R"(<path d="M7.200 18.500a4.200 4.200 0 0 1-.6-8.350 5.600 5.600 0 0 1 10.900 1.050 3.700 3.700 0 0 1-.3 7.300z"/>)"},
        {"downloaded", R"(<circle cx="12" cy="12" r="8.500"/><path d="M8.200 12.300l2.600 2.600 5-5.400"/>)"},
        {"downloading", R"(<circle cx="12" cy="12" r="8.500" stroke-dasharray="2.500 2.840"/><path d="M12 7.500v8M8.700 12.300l3.300 3.300 3.300-3.300"/>)"},
        {"recent", R"(<circle cx="12" cy="12" r="8.500"/><path d="M12 7v5.200l3.300 2"/>)"},
        {"playlist", R"(<path d="M4 6.500h12M4 11.500h8M4 16.500h6M15.500 18V10.500l4.500-1"/><circle cx="13.600" cy="18" r="1.900"/>)"},
        {"add", R"(<path d="M12 5v14M5 12h14"/>)"},
        {"folder", R"(<path d="M3.500 7a1.800 1.800 0 0 1 1.800-1.800h3.900l2.200 2.300h7.300A1.800 1.800 0 0 1 20.500 9.300v7.900a1.800 1.800 0 0 1-1.800 1.800H5.300a1.800 1.800 0 0 1-1.800-1.800z"/>)"},
        {"search", R"(<circle cx="10.500" cy="10.500" r="6"/><path d="M15 15l5 5"/>)"},
        {"down", R"(<path d="M5.500 9l6.500 6.500L18.500 9"/>)"},
        {"up", R"(<path d="M5.500 15.500L12 9l6.500 6.500"/>)"},
        {"back", R"(<path d="M14.500 5.500L8 12l6.500 6.500"/>)"},
        {"library", R"(<rect x="4" y="4" width="16" height="16" rx="2.500"/><path d="M8 9h8M8 12.500h8M8 16h5"/>)"},
        {"heart", R"(<path d="M12 20.500C11.500 20 4 15.200 3.600 9.500C3.300 6.400 5.500 4 8.300 4C9.900 4 11.200 4.900 12 6.400C12.800 4.900 14.100 4 15.700 4C18.500 4 20.700 6.400 20.400 9.500C20 15.200 12.500 20 12 20.500Z"/>)"},
        {"heart-filled", R"(<path d="M12 20.500C11.500 20 4 15.200 3.600 9.500C3.300 6.400 5.500 4 8.300 4C9.900 4 11.200 4.900 12 6.400C12.800 4.900 14.100 4 15.700 4C18.500 4 20.700 6.400 20.400 9.500C20 15.200 12.500 20 12 20.500Z" fill="currentColor" stroke="none"/>)"},
    };
    static bool registered = false;
    if (std::exchange(registered, true))
        return;
    for (const auto& [name, body] : kGlyphs) {
        cutefish::ui::Icon::registerGlyph(
                std::string("rp-") + name,
                std::string(R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.600" stroke-linecap="round" stroke-linejoin="round">)")
                        + body + "</svg>");
    }
}

} // namespace views
