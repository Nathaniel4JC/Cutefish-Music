#pragma once

#include "core/equalizer.h"

#include <functional>
#include <memory>
#include <vector>

namespace cutefish::ui {
class DialogWindow;
class Window;
}

namespace core {
class Player;
}

namespace views {

// Ventana emergente del ecualizador: nueve bandas de 62 Hz a 16 kHz.
class EqualizerDialog
{
public:
    EqualizerDialog(cutefish::ui::Window* parent, core::Player& player,
                    std::vector<core::EqualizerPreset> customPresets = {},
                    std::function<void(const std::vector<core::EqualizerPreset>&)> onCustomPresetsChanged = {});
    ~EqualizerDialog();

    void show();
    void close();
    bool isOpen() const;
    cutefish::ui::Window* window() const;

private:
    class Content;

    std::unique_ptr<cutefish::ui::DialogWindow> m_dialog;
};

} // namespace views
