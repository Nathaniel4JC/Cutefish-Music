#include "views/namedialog.h"

#include "i18n.h"

#include "ui/dialog_window.h"
#include "ui/text_field.h"
#include "ui/window.h"

#include <cmath>

using namespace cutefish::ui;

namespace views {

static std::string trimmed(const std::string& text)
{
    const size_t first = text.find_first_not_of(" \t");
    return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

class NameDialog::Content : public View
{
public:
    Content(const std::string& name, const std::string& acceptText)
        : field(addChild<TextField>(name))
        , cancel(addChild<DialogButton>(i18n::tr("Cancelar")))
        , accept(addChild<DialogButton>(acceptText, true))
    {
        field->setName("name");
        accept->setName("accept");
        field->setPlaceholder(i18n::tr("Nombre de la lista"));
        field->onTextChanged = [this] { accept->setEnabled(!trimmed(field->text()).empty()); };
        field->onTextChanged();
    }

    SizeF sizeHint() const override { return {300, fieldHeight() + 16 + buttonHeight()}; }

    TextField* field;
    DialogButton* cancel;
    DialogButton* accept;

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double half = std::floor((width - 10) / 2);
        field->setGeometry({0, 0, width, fieldHeight()});
        cancel->setGeometry({0, fieldHeight() + 16, half, buttonHeight()});
        accept->setGeometry({width - half, fieldHeight() + 16, half, buttonHeight()});
    }

private:
    double fieldHeight() const { return std::ceil(field->sizeHint().height); }
    double buttonHeight() const { return std::ceil(accept->sizeHint().height); }
};

NameDialog::NameDialog(Window* parent, const std::string& title, const std::string& name, const std::string& acceptText)
    : m_dialog(std::make_unique<DialogWindow>(parent, title, 340))
    , m_content(m_dialog->setContent<Content>(name, acceptText))
{
    m_content->field->onAccepted = [this] { accept(); };
    m_content->accept->onClicked = [this] { accept(); };
    m_content->cancel->onClicked = [this] { m_dialog->close(); };
}

NameDialog::~NameDialog() = default;

void NameDialog::show()
{
    m_dialog->show();
    m_content->field->setFocus(FocusReason::Other);
    m_content->field->selectAll();
}

Window* NameDialog::window() const
{
    return m_dialog->window();
}

void NameDialog::accept()
{
    const std::string name = trimmed(m_content->field->text());
    if (name.empty())
        return;
    m_dialog->close();
    onAccepted(name);
}

} // namespace views
