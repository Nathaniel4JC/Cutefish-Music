#pragma once

#include "base/dbus.h"

#include <functional>
#include <string>
#include <vector>

namespace core {

// Que solo haya una aplicación abierta. La primera se queda con un nombre en
// el bus de la sesión; las siguientes le pasan lo que se les pidió y terminan.
class Instance
{
public:
    enum class Result {
        // Es la primera, o no hay bus.
        First,
        // La otra ya lo tiene.
        Forwarded,
        // La otra no contesta.
        Failed,
    };

    explicit Instance(cutefish::base::dbus::Connection* connection);

    // `token` deja que la otra ponga su ventana al frente.
    Result start(const std::vector<std::string>& files, const std::string& token);

    // Otra copia pidió abrir la aplicación, con archivos o sin ellos.
    std::function<void(const std::vector<std::string>& files, const std::string& token)> onOpen;

private:
    void open(const std::vector<std::string>& urls, const cutefish::base::dbus::VariantMap& data);

    cutefish::base::dbus::Connection* m_connection;
    // La interfaz org.freedesktop.Application, la que esperan los escritorios.
    cutefish::base::dbus::Object m_object;
};

// Las rutas absolutas de unos argumentos, que pueden ser rutas o direcciones
// file://. Lo que no existe se descarta.
std::vector<std::string> localFiles(const std::vector<std::string>& arguments);

} // namespace core
