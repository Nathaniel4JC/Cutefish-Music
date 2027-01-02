#include "views/transparency.h"

#include "cutefish/appearance/appearance.h"

#include <utility>

namespace views {

namespace {

bool g_reduce = false;
cutefish::base::Signal<> g_changed;

} // namespace

bool reduceTransparency()
{
    return g_reduce;
}

void setReduceTransparency(bool reduce)
{
    if (reduce == g_reduce)
        return;
    g_reduce = reduce;
    g_changed.emit();
}

cutefish::base::Signal<>& transparencyChanged()
{
    return g_changed;
}

TransparencyWatcher::TransparencyWatcher()
    : m_appearance(std::make_unique<cutefish::appearance::Appearance>())
{
    // Sin el servicio de apariencia se queda el valor por defecto (sin reducir).
    setReduceTransparency(m_appearance->reduceTransparency());
    m_changed = m_appearance->changed.connect([this] {
        setReduceTransparency(m_appearance->reduceTransparency());
    });
}

TransparencyWatcher::~TransparencyWatcher() = default;

} // namespace views
