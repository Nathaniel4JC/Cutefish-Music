#pragma once

#include <functional>
#include <memory>
#include <string>

namespace cutefish::ui {
class DialogWindow;
class Window;
}

namespace views {

// Pide un nombre: para crear una lista o cambiárselo.
class NameDialog
{
public:
    NameDialog(cutefish::ui::Window* parent, const std::string& title, const std::string& name,
               const std::string& acceptText);
    ~NameDialog();

    void show();
    cutefish::ui::Window* window() const;

    // Con el nombre sin espacios alrededor; nunca vacío.
    std::function<void(const std::string& name)> onAccepted;

private:
    class Content;

    void accept();

    std::unique_ptr<cutefish::ui::DialogWindow> m_dialog;
    Content* m_content;
};

} // namespace views
