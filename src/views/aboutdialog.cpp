#include "views/aboutdialog.h"

#include "i18n.h"

#include "version.h"
#include "views/widgets.h"

#include "ui/color_provider.h"
#include "ui/dialog_window.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/window.h"

#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

using namespace cutefish::ui;

namespace views {

// Instalada, los logos están en share; sin instalar, en el código fuente.
static std::string logoPath(const std::string& name)
{
    const std::string installed = std::string(LOGOS_INSTALLED) + "/" + name;
    std::error_code error;
    return std::filesystem::exists(installed, error) ? installed : std::string(LOGOS_SOURCE) + "/" + name;
}

// El logo de la aplicación: su icono y el nombre.
class AppLogo : public View
{
public:
    static constexpr SizeF kSize {218.5, 72};

    AppLogo()
        : m_name(addLabel(this, 34, 700))
    {
        m_name->setText(version::kName);
        m_name->setTextAlignment(Label::TextAlignment::Left);
    }

protected:
    void layout() override
    {
        m_name->setGeometry({80, 4, kSize.width - 80, kSize.height - 8});
    }

    void paint(Painter& painter) override
    {
        painter.drawSvg(logoPath("app/cutefish-music.svg"), {0, 4, 64, 64});
    }

private:
    Label* m_name;
};

class AboutDialog::Content : public View
{
public:
    Content()
        : m_app(addChild<AppLogo>())
    {
        setName("about");
        addLine(version::kName, 17, 600, 1, 26);
        addLine(std::string(i18n::tr("Versión ")) + version::kVersion, 0, 400, 0.6, 20);
        addLine(version::description(), 0, 400, 1, 34);
        addLine(i18n::tr("Desarrollado por"), 0, 400, 0.6, 20);
        addLine(version::kAuthor, 0, 600, 1, 20);
        addLine(version::libraries(), 11, 400, 0.6, 18);
        addLine(version::youtube(), 11, 400, 0.6, 18);
    }

    SizeF sizeHint() const override { return {kWidth, AppLogo::kSize.height + 8 + m_height + 16}; }

protected:
    void layout() override
    {
        const double width = geometry().width;
        place(m_app, AppLogo::kSize, 0);
        double y = AppLogo::kSize.height + 8;
        for (const Line& line : m_lines) {
            placeLabel(line.label, 0, y, width, line.height);
            y += line.height;
        }
    }

private:
    static constexpr double kWidth = 320;

    struct Line
    {
        Label* label;
        double height;
    };

    void place(View* logo, SizeF size, double y)
    {
        logo->setGeometry({std::round((geometry().width - size.width) / 2), y, size.width, size.height});
    }

    void addLine(const std::string& text, double size, int weight, double alpha, double height)
    {
        Label* label = addLabel(this, size, weight);
        label->setText(text);
        label->setTextAlignment(Label::TextAlignment::Center);
        label->setColor(withAlpha(ColorId::Text, alpha));
        m_lines.push_back({label, height});
        m_height += height;
    }

    AppLogo* m_app;
    std::vector<Line> m_lines;
    double m_height = 0;
};

AboutDialog::AboutDialog(Window* parent)
    : m_dialog(std::make_unique<DialogWindow>(parent, std::string(i18n::tr("Acerca de ")) + version::kName, 360))
{
    m_dialog->setContent<Content>();
    m_dialog->window()->addShortcut(NoModifier, key::Escape, [this] { m_dialog->close(); });
}

AboutDialog::~AboutDialog() = default;

void AboutDialog::show()
{
    m_dialog->show();
}

} // namespace views
