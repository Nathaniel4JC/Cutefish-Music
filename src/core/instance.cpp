#include "core/instance.h"

#include "base/url.h"

#include <chrono>
#include <filesystem>
#include <thread>

using namespace cutefish::base;
using namespace std::chrono_literals;

namespace core {

static constexpr const char* kName = "io.github.RicardoSync.ApoloCutefish";
static constexpr const char* kPath = "/io/github/RicardoSync/ApoloCutefish";
static constexpr const char* kInterface = "org.freedesktop.Application";
static constexpr int kAttempts = 5;

std::vector<std::string> localFiles(const std::vector<std::string>& arguments)
{
    std::vector<std::string> files;
    for (const std::string& argument : arguments) {
        std::error_code error;
        const auto path = std::filesystem::canonical(url::toLocalFile(argument).value_or(argument), error);
        if (!error)
            files.push_back(path.string());
    }
    return files;
}

Instance::Instance(dbus::Connection* connection)
    : m_connection(connection)
    , m_object(connection, kPath, kInterface)
{
    if (!connection)
        return;
    m_object.addMethod("Activate", [this](dbus::VariantMap data) { open({}, data); });
    m_object.addMethod("Open", [this](std::vector<std::string> urls, dbus::VariantMap data) { open(urls, data); });
    m_object.addMethod("ActivateAction", [this](std::string, std::vector<dbus::Variant>, dbus::VariantMap data) { open({}, data); });
    m_object.publish();
}

void Instance::open(const std::vector<std::string>& urls, const dbus::VariantMap& data)
{
    const auto token = data.find("activation-token");
    if (onOpen)
        onOpen(localFiles(urls), token == data.end() ? std::string() : token->second.get<std::string>().value_or(""));
}

Instance::Result Instance::start(const std::vector<std::string>& files, const std::string& token)
{
    if (!m_connection)
        return Result::First;
    dbus::VariantMap data;
    if (!token.empty())
        data["activation-token"] = token;
    std::vector<std::string> urls;
    for (const std::string& file : files)
        urls.push_back(url::fromLocalFile(file));
    dbus::Proxy other(m_connection, kName, kPath, kInterface);
    // Puede estar arrancando.
    other.setTimeout(10s);
    for (int attempt = 0; attempt < kAttempts; ++attempt) {
        if (m_connection->requestName(kName))
            return Result::First;
        if (urls.empty() ? other.call("Activate", data) : other.call("Open", urls, data))
            return Result::Forwarded;
        // Quizá se estaba cerrando y el nombre queda libre.
        std::this_thread::sleep_for(200ms);
    }
    return Result::Failed;
}

} // namespace core
