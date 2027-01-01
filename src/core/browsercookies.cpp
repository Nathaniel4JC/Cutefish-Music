#include "core/browsercookies.h"

#include <openssl/evp.h>
#include <sqlite3.h>

#include <libsecret/secret.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace core {

namespace {

namespace fs = std::filesystem;

struct Candidate
{
    fs::path database;
    std::string browser;
    // Chromium guarda las cookies cifradas; Firefox no.
    bool encrypted = false;
    fs::file_time_type modified {};
};

std::string homeDir()
{
    const char* home = std::getenv("HOME");
    return home ? home : "";
}

// openssl enc -aes-128-cbc con la clave derivada de la contraseña de Chromium.
std::string decryptChromium(const std::string& encrypted, const std::string& password, const std::string& host)
{
    // Formato: «v10» o «v11» y el texto cifrado en AES-128-CBC (v11 lo usan
    // algunos navegadores basados en Chromium, como Ardia).
    if (encrypted.size() < 4 || (encrypted.compare(0, 3, "v10") != 0 && encrypted.compare(0, 3, "v11") != 0))
        return {};
    const std::string salt = "saltysalt";
    unsigned char key[16];
    if (PKCS5_PBKDF2_HMAC(password.data(), int(password.size()), reinterpret_cast<const unsigned char*>(salt.data()),
                          int(salt.size()), 1, EVP_sha1(), int(sizeof key), key)
        != 1)
        return {};
    unsigned char iv[16];
    std::fill(std::begin(iv), std::end(iv), ' ');
    const std::string cipher = encrypted.substr(3);
    std::string plain(cipher.size() + 16, '\0');
    EVP_CIPHER_CTX* context = EVP_CIPHER_CTX_new();
    if (!context)
        return {};
    int written = 0;
    int finalWritten = 0;
    const bool ok = EVP_DecryptInit_ex(context, EVP_aes_128_cbc(), nullptr, key, iv) == 1
            && EVP_DecryptUpdate(context, reinterpret_cast<unsigned char*>(plain.data()), &written,
                                 reinterpret_cast<const unsigned char*>(cipher.data()), int(cipher.size()))
                    == 1
            && EVP_DecryptFinal_ex(context, reinterpret_cast<unsigned char*>(plain.data()) + written, &finalWritten)
                    == 1;
    EVP_CIPHER_CTX_free(context);
    if (!ok)
        return {};
    plain.resize(size_t(written + finalWritten));
    // Las versiones nuevas anteponen SHA-256 del host.
    if (plain.size() >= 32) {
        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int length = 0;
        if (EVP_Digest(host.data(), host.size(), digest, &length, EVP_sha256(), nullptr) == 1 && length == 32
            && plain.compare(0, 32, reinterpret_cast<const char*>(digest), 32) == 0)
            plain.erase(0, 32);
    }
    return plain;
}

// La contraseña con la que Chromium cifra sus cookies en Linux: la guarda en
// el llavero del escritorio, o «peanuts» si no hay llavero.
std::vector<std::string> chromiumPasswords()
{
    std::vector<std::string> passwords;
    static const SecretSchema schema = {
        "chrome_libsecret_os_crypt_password_v2", SECRET_SCHEMA_NONE, {{"application", SECRET_SCHEMA_ATTRIBUTE_STRING}},
    };
    for (const char* application : {"chrome", "chromium", "brave", "brave-browser", "microsoft-edge", "vivaldi"}) {
        GError* error = nullptr;
        gchar* secret = secret_password_lookup_sync(&schema, nullptr, &error, "application", application, nullptr);
        if (error)
            g_error_free(error);
        if (secret) {
            passwords.emplace_back(secret);
            secret_password_free(secret);
        }
    }
    passwords.emplace_back("peanuts");
    return passwords;
}

void collectCandidate(const fs::path& database, const std::string& browser, bool encrypted, std::vector<Candidate>& out)
{
    std::error_code error;
    if (!fs::exists(database, error))
        return;
    out.push_back({database, browser, encrypted, fs::last_write_time(database, error)});
}

std::vector<Candidate> candidates()
{
    const fs::path home = homeDir();
    std::vector<Candidate> out;
    std::error_code error;

    // Navegadores basados en Chromium con una carpeta por perfil.
    std::vector<std::pair<fs::path, std::string>> chromiumRoots = {
        {home / ".config/chromium", "Chromium"},
        {home / ".config/chromium-browser", "Chromium"},
        {home / ".config/google-chrome", "Chrome"},
        {home / ".config/BraveSoftware/Brave-Browser", "Brave"},
        {home / ".config/microsoft-edge", "Edge"},
        {home / ".config/vivaldi", "Vivaldi"},
        {home / ".config/net.imput.helium", "Helium"},
        {home / ".config/opera", "Opera"},
        {home / "snap/chromium/common/chromium", "Chromium"},
        {home / ".var/app/org.chromium.Chromium/config/chromium", "Chromium"},
        {home / ".var/app/com.google.Chrome/config/google-chrome", "Chrome"},
        {home / ".var/app/com.brave.Browser/config/BraveSoftware/Brave-Browser", "Brave"},
    };
    // Navegadores que guardan sus perfiles en ~/.local/share/<app>/Chromium
    // (Ardia y otros hechos con el mismo marco).
    if (fs::is_directory(home / ".local/share", error)) {
        for (const auto& entry : fs::directory_iterator(home / ".local/share", error)) {
            if (!entry.is_directory(error) || !fs::is_directory(entry.path() / "Chromium", error))
                continue;
            std::string name = entry.path().filename().string();
            if (!name.empty())
                name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
            chromiumRoots.push_back({entry.path() / "Chromium", name});
        }
    }
    // Cada perfil tiene su base de cookies; Ardia y otros guardan además las
    // de sus contenedores/extensions en Storage/ext/<contenedor>/def/Cookies.
    const auto addProfile = [&out](const fs::path& profile, const std::string& browser) {
        std::error_code ignored;
        collectCandidate(profile / "Cookies", browser, true, out);
        const fs::path extensions = profile / "Storage" / "ext";
        if (!fs::is_directory(extensions, ignored))
            return;
        for (const auto& container : fs::directory_iterator(extensions, ignored)) {
            if (container.is_directory(ignored))
                collectCandidate(container.path() / "def" / "Cookies", browser, true, out);
        }
    };
    for (const auto& [root, browser] : chromiumRoots) {
        if (!fs::is_directory(root, error))
            continue;
        collectCandidate(root / "Cookies", browser, true, out);
        for (const auto& entry : fs::directory_iterator(root, error)) {
            if (!entry.is_directory(error))
                continue;
            const std::string name = entry.path().filename().string();
            if (name == "Default" || name.rfind("Profile ", 0) == 0 || name == "Guest Profile")
                addProfile(entry.path(), browser);
        }
    }

    // Firefox y sus variantes guardan las cookies sin cifrar en cada perfil.
    const std::vector<std::pair<std::string, std::string>> firefoxRoots = {
        {".mozilla/firefox", "Firefox"},
        {".config/mozilla/firefox", "Firefox"},
        {"snap/firefox/common/.mozilla/firefox", "Firefox"},
        {".var/app/org.mozilla.firefox/.mozilla/firefox", "Firefox"},
        {".zen", "Zen"},
        {".config/zen", "Zen"},
        {".config/librewolf", "LibreWolf"},
        {".librewolf", "LibreWolf"},
    };
    for (const auto& [rootPath, browser] : firefoxRoots) {
        const fs::path root = home / rootPath;
        if (!fs::is_directory(root, error))
            continue;
        collectCandidate(root / "cookies.sqlite", browser, false, out);
        for (const auto& entry : fs::directory_iterator(root, error)) {
            if (entry.is_directory(error))
                collectCandidate(entry.path() / "cookies.sqlite", browser, false, out);
        }
    }
    std::sort(out.begin(), out.end(), [](const Candidate& a, const Candidate& b) { return a.modified > b.modified; });
    return out;
}

// Una copia de la base de datos, con su diario si lo tiene, para poder leerla
// aunque el navegador la tenga abierta.
fs::path copyDatabase(const fs::path& source, const fs::path& directory)
{
    std::error_code error;
    const fs::path target = directory / (source.filename().string() + "-" + std::to_string(std::hash<std::string> {}(source.string())));
    fs::copy_file(source, target, fs::copy_options::overwrite_existing, error);
    for (const char* suffix : {"-wal", "-shm"}) {
        const fs::path extra = source.string() + suffix;
        if (fs::exists(extra, error))
            fs::copy_file(extra, target.string() + suffix, fs::copy_options::overwrite_existing, error);
    }
    return target;
}

using Cookies = std::map<std::string, std::string>;

bool usable(const Cookies& cookies)
{
    const auto has = [&](const char* name) {
        const auto found = cookies.find(name);
        return found != cookies.end() && !found->second.empty();
    };
    return has("SAPISID") && has("__Secure-3PSID");
}

Cookies fromFirefox(const fs::path& database)
{
    Cookies cookies;
    sqlite3* db = nullptr;
    if (sqlite3_open_v2(database.c_str(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        if (db)
            sqlite3_close(db);
        return cookies;
    }
    sqlite3_stmt* statement = nullptr;
    const char* query = "SELECT name, value, host FROM moz_cookies WHERE host LIKE '%google.com' OR host LIKE '%youtube.com'"
                        " OR host LIKE '%googlevideo.com' ORDER BY lastAccessed DESC";
    if (sqlite3_prepare_v2(db, query, -1, &statement, nullptr) == SQLITE_OK) {
        while (sqlite3_step(statement) == SQLITE_ROW) {
            const std::string name = reinterpret_cast<const char*>(sqlite3_column_text(statement, 0));
            const std::string value = reinterpret_cast<const char*>(sqlite3_column_text(statement, 1));
            if (!name.empty() && !value.empty())
                cookies[name] = value;
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(db);
    return cookies;
}

Cookies fromChromium(const fs::path& database, const std::vector<std::string>& passwords)
{
    Cookies cookies;
    sqlite3* db = nullptr;
    if (sqlite3_open_v2(database.c_str(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        if (db)
            sqlite3_close(db);
        return cookies;
    }
    sqlite3_stmt* statement = nullptr;
    const char* query = "SELECT host_key, name, value, encrypted_value FROM cookies WHERE host_key LIKE '%google.com'"
                        " OR host_key LIKE '%youtube.com' OR host_key LIKE '%googlevideo.com' ORDER BY last_access_utc DESC";
    if (sqlite3_prepare_v2(db, query, -1, &statement, nullptr) == SQLITE_OK) {
        while (sqlite3_step(statement) == SQLITE_ROW) {
            const std::string host = reinterpret_cast<const char*>(sqlite3_column_text(statement, 0));
            const std::string name = reinterpret_cast<const char*>(sqlite3_column_text(statement, 1));
            std::string value = reinterpret_cast<const char*>(sqlite3_column_text(statement, 2));
            if (value.empty()) {
                const auto* blob = sqlite3_column_blob(statement, 3);
                const int size = sqlite3_column_bytes(statement, 3);
                if (blob && size > 0) {
                    const std::string encrypted(static_cast<const char*>(blob), size_t(size));
                    for (const std::string& password : passwords) {
                        value = decryptChromium(encrypted, password, host);
                        if (!value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) {
                                return c >= 32 && c != 127;
                            }))
                            break;
                        value.clear();
                    }
                }
            }
            if (!name.empty() && !value.empty() && cookies.find(name) == cookies.end())
                cookies[name] = value;
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(db);
    return cookies;
}

std::string joinCookies(const Cookies& cookies)
{
    std::string result;
    for (const auto& [name, value] : cookies) {
        if (!result.empty())
            result += "; ";
        result += name + '=' + value;
    }
    return result;
}

} // namespace

std::optional<BrowserSession> findBrowserSession()
{
    const std::vector<Candidate> found = candidates();
    if (found.empty())
        return std::nullopt;
    std::error_code error;
    const fs::path temporary = fs::temp_directory_path(error) / ("cutefish-music-cookies-" + std::to_string(std::rand()));
    fs::create_directories(temporary, error);
    const auto cleanup = [&] {
        std::error_code ignored;
        fs::remove_all(temporary, ignored);
    };
    // Solo se pide la contraseña del llavero si alguna base cifrada la usa.
    std::vector<std::string> passwords;
    for (const Candidate& candidate : found) {
        const fs::path copy = copyDatabase(candidate.database, temporary);
        Cookies cookies;
        if (candidate.encrypted) {
            if (passwords.empty())
                passwords = chromiumPasswords();
            cookies = fromChromium(copy, passwords);
        } else {
            cookies = fromFirefox(copy);
        }
        if (usable(cookies)) {
            cleanup();
            return BrowserSession {candidate.browser, joinCookies(cookies)};
        }
    }
    cleanup();
    return std::nullopt;
}

} // namespace core
