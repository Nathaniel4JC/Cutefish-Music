#include "views/aboutdialog.h"

#include "version.h"
#include "views/widgets.h"

#include "ui/color_provider.h"
#include "ui/dialog_window.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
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

// El logo de la aplicación; el del tema oscuro acaba en "-light".
class AppLogo : public View
{
public:
    static constexpr SizeF kSize {218.5, 72};

protected:
    void paint(Painter& painter) override
    {
        const char* name = Theme::current().darkMode ? "app/icono-app-con-nombre-light.svg" : "app/icono-app-con-nombre.svg";
        painter.drawSvg(logoPath(name), localRect());
    }
};

// El logo de la empresa, con las medidas de logo-softwarescobedo.svg. Las
// letras van aparte porque el toolkit no dibuja el texto de un SVG.
class CompanyLogo : public View
{
public:
    static constexpr double kScale = 0.28;
    static constexpr SizeF kSize {740 * kScale, 200 * kScale};

    CompanyLogo()
        : m_top(addText("SOFTWARE", 34, 600, 11))
        , m_bottom(addText("ESCOBEDO", 84, 800, 1))
    {
    }

protected:
    void layout() override
    {
        placeLabel(m_top, 234 * kScale, 38 * kScale, 506 * kScale, 48 * kScale);
        placeLabel(m_bottom, 230 * kScale, 76 * kScale, 510 * kScale, 104 * kScale);
    }

    void paint(Painter& painter) override
    {
        painter.drawSvg(logoPath("isotipo-softwarescobedo.svg"), {12 * kScale, 0, 200 * kScale, 200 * kScale},
                        color(ColorId::Text));
    }

private:
    Label* addText(const std::string& text, double size, int weight, double spacing)
    {
        Label* label = addLabel(this, size * kScale, weight);
        label->setFontFamily("Noto Sans");
        label->setLetterSpacing(spacing * kScale);
        label->setText(text);
        return label;
    }

    Label* m_top;
    Label* m_bottom;
};

class AboutDialog::Content : public View
{
public:
    Content()
        : m_app(addChild<AppLogo>())
        , m_company(addChild<CompanyLogo>())
    {
        setName("about");
        addLine(version::kName, 17, 600, 1, 26);
        addLine(std::string("Versión ") + version::kVersion, 0, 400, 0.6, 20);
        addLine(version::kDescription, 0, 400, 1, 34);
        addLine("Desarrollado por", 0, 400, 0.6, 20);
        addLine(version::kAuthor, 0, 600, 1, 20);
        addLine(version::kLibraries, 11, 400, 0.6, 18);
        addLine(version::kYoutube, 11, 400, 0.6, 18);
        addLine(version::kCopyright, 11, 400, 0.6, 18);
    }

    SizeF sizeHint() const override { return {kWidth, AppLogo::kSize.height + 8 + m_height + 16 + CompanyLogo::kSize.height}; }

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
        place(m_company, CompanyLogo::kSize, y + 16);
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
    CompanyLogo* m_company;
    std::vector<Line> m_lines;
    double m_height = 0;
};

AboutDialog::AboutDialog(Window* parent)
    : m_dialog(std::make_unique<DialogWindow>(parent, std::string("Acerca de ") + version::kName, 360))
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
