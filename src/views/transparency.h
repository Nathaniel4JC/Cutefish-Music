#pragma once

#include "base/signal.h"

#include <memory>

namespace cutefish::appearance {
class Appearance;
}

namespace views {

// Si el escritorio pide reducir la transparencia (Configuración → Apariencia →
// Reducir transparencia). Entonces las superficies de la aplicación usan un
// color liso, sin desenfoque ni cristal sobre lo que hay detrás.
bool reduceTransparency();

// Cambia la preferencia y avisa a las ventanas y vistas abiertas. Lo usa el
// vigilante de abajo y las pruebas.
void setReduceTransparency(bool reduce);

// Cambió la preferencia: las vistas y ventanas abiertas se vuelven a pintar.
cutefish::base::Signal<>& transparencyChanged();

// Escucha a org.cutefish.Services.Appearance y mantiene el valor al día.
// Se crea una vez al arrancar la aplicación.
class TransparencyWatcher
{
public:
    TransparencyWatcher();
    ~TransparencyWatcher();

    TransparencyWatcher(const TransparencyWatcher&) = delete;
    TransparencyWatcher& operator=(const TransparencyWatcher&) = delete;

private:
    std::unique_ptr<cutefish::appearance::Appearance> m_appearance;
    cutefish::base::Subscription m_changed;
};

} // namespace views
