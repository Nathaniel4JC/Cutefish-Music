#pragma once

namespace version {

extern const char* const kName;
extern const char* const kVersion;
extern const char* const kAuthor;

// Translated at call time so CUTEFISH_MUSIC_LANG takes effect.
const char* description();
const char* libraries();
const char* youtube();

} // namespace version
