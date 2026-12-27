#pragma once

#include <memory>

namespace cutefish::ui {
class DialogWindow;
class Window;
}

namespace views {

// «Acerca de»: los logos, la versión y los créditos de version.cpp.
class AboutDialog
{
public:
    explicit AboutDialog(cutefish::ui::Window* parent);
    ~AboutDialog();

    void show();

private:
    class Content;

    std::unique_ptr<cutefish::ui::DialogWindow> m_dialog;
};

} // namespace views
