#pragma once

// Minimal translation layer: the application is written in Spanish, and tr()
// returns the English text for every user-visible string.
namespace i18n {

// Reads CUTEFISH_MUSIC_LANG (e.g. "en", "es") and selects the language. English
// is the default; set CUTEFISH_MUSIC_LANG=es for the original Spanish interface.
void init();

// Sets the language explicitly ("en" or "es"). Returns false for unknown codes.
bool setLanguage(const char* code);

// Active language code ("en" or "es").
const char* language();

// Translates a Spanish source string into the active language.
// Falls back to the original string if it is not in the catalog.
const char* tr(const char* spanish);

} // namespace i18n
