#pragma once

#include "views/widgets.h"

#include "ui/search_field.h"

#include <functional>
#include <string>
#include <vector>

namespace views {

// Un buscador que ofrece antes a otro las teclas que recibe.
class SuggestingField : public cutefish::ui::SearchField
{
public:
    using SearchField::SearchField;

    // Verdadero si ya la atendió.
    std::function<bool(const cutefish::ui::KeyEvent& event)> onKey;

protected:
    bool keyPress(const cutefish::ui::KeyEvent& event) override;
};

// Las formas de terminar lo que se escribe, bajo el buscador. Lo escrito va
// en letra normal y lo que falta en negrita.
class SuggestionList : public cutefish::ui::View
{
public:
    void set(const std::string& typed, const std::vector<std::string>& texts);
    bool isEmpty() const { return m_rows.empty(); }
    // La siguiente, o la anterior; pasado el final se vuelve a lo escrito.
    // Devuelve el texto que queda elegido.
    const std::string& move(int step);

    std::function<void(const std::string& text)> onChosen;

    double height() const;
    cutefish::ui::RectF visualRect() const override;
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    class Row;

    std::string m_typed;
    std::vector<std::string> m_texts;
    std::vector<Row*> m_rows;
    int m_selected = -1;
};

} // namespace views
