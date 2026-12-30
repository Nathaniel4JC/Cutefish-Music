#include "views/equalizerdialog.h"

#include "core/equalizer.h"
#include "core/player.h"
#include "i18n.h"
#include "views/widgets.h"

#include "ui/color_id.h"
#include "ui/color_provider.h"
#include "ui/combo_box.h"
#include "ui/dialog_window.h"
#include "ui/event.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace cutefish::ui;

namespace views {

namespace {

std::string frequencyLabel(int hz)
{
    if (hz >= 1000)
        return std::to_string(hz / 1000) + "k";
    return std::to_string(hz);
}

std::string gainLabel(double gain)
{
    const int value = static_cast<int>(std::lround(gain));
    if (value == 0)
        return "0 dB";
    return (value > 0 ? "+" : "") + std::to_string(value) + " dB";
}

std::string trimmed(const std::string& text)
{
    const size_t first = text.find_first_not_of(" \t\n\r");
    return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t\n\r") - first + 1);
}

// El nombre tal como se guarda: sin espacios alrededor ni controles.
std::string cleanPresetName(const std::string& text)
{
    std::string name = trimmed(text);
    for (char& c : name) {
        if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
    }
    return trimmed(name);
}

std::vector<std::string> presetNames(const std::vector<core::EqualizerPreset>& custom)
{
    std::vector<std::string> names;
    for (const core::EqualizerPreset& preset : core::Equalizer::presets())
        names.push_back(i18n::tr(preset.name.c_str()));
    for (const core::EqualizerPreset& preset : custom)
        names.push_back(preset.name);
    // Cuando las bandas no son de ningún preset se muestra esta opción.
    names.push_back(i18n::tr("Personalizado"));
    return names;
}

// Deslizador vertical, dibujado con los colores del toolkit. El centro de la
// pista es 0 dB; arriba suma y abajo resta. Flechas o rueda ajustan de 1 en 1
// (con Mayús, de 0.5 en 0.5) y «0» vuelve al centro.
class BandSlider : public View
{
public:
    static constexpr double kValueHeight = 20;
    static constexpr double kTrackTop = 32;
    static constexpr double kTrackHeight = 140;
    static constexpr double kFrequencyTop = 186;
    static constexpr double kFrequencyHeight = 20;
    static constexpr double kHeight = kFrequencyTop + kFrequencyHeight;

    explicit BandSlider(size_t band)
        : m_band(band)
        , m_value(addLabel(this, 9, 500))
        , m_frequency(addLabel(this, 10, 400))
    {
        setName("eq-band-" + std::to_string(band));
        m_value->setTextAlignment(Label::TextAlignment::Center);
        setTabular(m_value);
        m_frequency->setTextAlignment(Label::TextAlignment::Center);
        m_frequency->setColor(textAlpha(0.8));
        m_frequency->setText(frequencyLabel(core::Equalizer::kFrequencies[band]));
        setGain(0);
    }

    void setGain(double gain)
    {
        m_gain = std::clamp(gain, core::Equalizer::kMinGain, core::Equalizer::kMaxGain);
        m_value->setText(gainLabel(m_gain));
        m_value->setColor(m_gain != 0 ? ColorRecipe(ColorId::SliderTrackFilled) : textAlpha(0.65));
        requestPaint();
    }

    double gain() const { return m_gain; }

    std::function<void(size_t band, double gain)> onChanged;

    SizeF sizeHint() const override { return {36, kHeight}; }
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

protected:
    void layout() override
    {
        const double width = geometry().width;
        placeLabel(m_value, 0, 0, width, kValueHeight);
        placeLabel(m_frequency, 0, geometry().height - kFrequencyHeight, width, kFrequencyHeight);
    }

    void paint(Painter& painter) override
    {
        const RectF track = trackRect();
        const double radius = track.width / 2;
        painter.fillRoundedRect(track, radius, color(ColorId::SliderTrack));

        const double zero = track.y + track.height / 2;
        const double handleY = yForGain(m_gain);
        const double from = std::min(zero, handleY);
        const double to = std::max(zero, handleY);
        if (to - from > 0.5)
            painter.fillRoundedRect({track.x, from, track.width, to - from}, radius, color(ColorId::SliderTrackFilled));
        painter.drawHorizontalLine(track.x - 3, zero, track.width + 6, color(ColorId::SliderTickMark));

        const double handleRadius = 7;
        const RectF handle {track.x + radius - handleRadius, handleY - handleRadius, handleRadius * 2, handleRadius * 2};
        painter.drawShadow(handle, handleRadius, 3, color(ColorId::SliderHandleShadow), {0, 1});
        painter.drawSmoothRectangle(handle, handleRadius,
                                    color(m_pressed ? ColorId::SliderHandlePressed : ColorId::SliderHandle), 1,
                                    color(ColorId::SliderHandleBorder));
    }

    void pointerPress(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left)
            return;
        m_pressed = true;
        m_dragging = true;
        setFocus(FocusReason::Mouse);
        moveToY(event.position.y);
        requestPaint();
    }

    void pointerMove(const PointerEvent& event) override
    {
        if (m_dragging)
            moveToY(event.position.y);
    }

    void pointerRelease(const PointerEvent&) override
    {
        m_pressed = false;
        m_dragging = false;
        requestPaint();
    }

    bool scroll(const ScrollEvent& event) override
    {
        const double amount = event.value120Y != 0 ? event.value120Y / 120.0 : -event.deltaY / 24.0;
        if (amount == 0)
            return false;
        change(std::round(m_gain + amount));
        return true;
    }

    bool keyPress(const KeyEvent& event) override
    {
        const double step = (event.modifiers & ShiftModifier) ? 0.5 : 1.0;
        double next = m_gain;
        if (event.key == key::Up || event.key == key::Right)
            next += step;
        else if (event.key == key::Down || event.key == key::Left)
            next -= step;
        else if (event.key == key::PageUp)
            next += 3;
        else if (event.key == key::PageDown)
            next -= 3;
        else if (event.key == key::Home)
            next = core::Equalizer::kMaxGain;
        else if (event.key == key::End)
            next = core::Equalizer::kMinGain;
        else if (event.key == key::letter('0'))
            next = 0;
        else
            return false;
        change(next);
        return true;
    }

private:
    static constexpr double kTrackWidth = 4;

    RectF trackRect() const
    {
        return {(geometry().width - kTrackWidth) / 2, kTrackTop, kTrackWidth, kTrackHeight};
    }

    double yForGain(double gain) const
    {
        const RectF track = trackRect();
        const double fraction = (core::Equalizer::kMaxGain - gain) / (core::Equalizer::kMaxGain - core::Equalizer::kMinGain);
        return track.y + fraction * track.height;
    }

    void moveToY(double y)
    {
        const RectF track = trackRect();
        const double fraction = std::clamp((y - track.y) / track.height, 0.0, 1.0);
        const double gain = core::Equalizer::kMaxGain -
                            std::round(fraction * (core::Equalizer::kMaxGain - core::Equalizer::kMinGain));
        change(gain);
    }

    void change(double gain)
    {
        gain = std::clamp(gain, core::Equalizer::kMinGain, core::Equalizer::kMaxGain);
        if (gain == m_gain)
            return;
        setGain(gain);
        if (onChanged)
            onChanged(m_band, gain);
    }

    size_t m_band;
    double m_gain = 0;
    bool m_pressed = false;
    bool m_dragging = false;
    Label* m_value;
    Label* m_frequency;
};

} // namespace

class EqualizerDialog::Content : public View
{
public:
    Content(core::Player& player, std::vector<core::EqualizerPreset> custom,
            std::function<void(const std::vector<core::EqualizerPreset>&)> onCustomChanged)
        : m_player(player)
        , m_custom(std::move(custom))
        , m_onCustomChanged(std::move(onCustomChanged))
        , m_caption(addLabel(this, 11, 400))
        , m_preset(addChild<ComboBox>(presetNames(m_custom)))
        , m_name(addChild<TextField>())
        , m_confirm(addChild<DialogButton>(i18n::tr("Guardar"), true))
        , m_cancelSave(addChild<DialogButton>(i18n::tr("Cancelar")))
        , m_reset(addChild<DialogButton>(i18n::tr("Restablecer")))
        , m_savePreset(addChild<DialogButton>(i18n::tr("Guardar…")))
        , m_close(addChild<DialogButton>(i18n::tr("Cerrar"), true))
    {
        setName("equalizer");
        m_preset->setName("eq-preset");
        m_preset->setToolTip(i18n::tr("Presets del ecualizador"));
        m_name->setName("eq-preset-name");
        m_name->setPlaceholder(i18n::tr("Nombre del preset"));
        m_confirm->setName("eq-preset-confirm");
        m_cancelSave->setName("eq-preset-cancel");
        m_reset->setName("eq-reset");
        m_savePreset->setName("eq-save");
        m_close->setName("eq-close");
        m_caption->setText(i18n::tr("9 bandas · 62 Hz – 16 kHz · −12 a +12 dB"));
        m_caption->setTextAlignment(Label::TextAlignment::Left);
        m_caption->setColor(textAlpha(0.6));

        for (size_t i = 0; i < core::Equalizer::kBands; ++i) {
            BandSlider* band = addChild<BandSlider>(i);
            band->setGain(player.equalizer().gain(i));
            band->onChanged = [this](size_t index, double gain) { m_player.setEqualizerBand(index, gain); };
            m_bands.push_back(band);
        }
        m_preset->onActivated = [this](int index) {
            const auto& presets = core::Equalizer::presets();
            if (index >= 0 && size_t(index) < presets.size())
                m_player.setEqualizerGains(presets[size_t(index)].gains);
            else if (index >= int(presets.size()) && size_t(index - int(presets.size())) < m_custom.size())
                m_player.setEqualizerGains(m_custom[size_t(index - int(presets.size()))].gains);
            sync();
        };
        m_name->onTextChanged = [this] { m_confirm->setEnabled(!cleanPresetName(m_name->text()).empty()); };
        m_name->onAccepted = [this] { storePreset(); };
        m_confirm->onClicked = [this] { storePreset(); };
        m_cancelSave->onClicked = [this] { setSaving(false); };
        m_savePreset->onClicked = [this] { setSaving(!m_saving); };
        m_confirm->setEnabled(false);
        setSaving(false);
        syncPreset();
        m_reset->onClicked = [this] { m_player.resetEqualizer(); };
        m_changed = player.equalizerChanged.connect([this] { sync(); });
    }

    SizeF sizeHint() const override { return {kWidth, contentHeight()}; }

    void setCloseAction(std::function<void()> action) { m_close->onClicked = std::move(action); }

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double top = topHeight();
        const double comboWidth = std::clamp(std::ceil(m_preset->sizeHint().width), 126.0, 176.0);
        m_preset->setGeometry({width - comboWidth, 0, comboWidth, top});
        placeLabel(m_caption, 0, (top - kCaptionHeight) / 2, std::max(0.0, width - comboWidth - 12), kCaptionHeight);
        const double y = top + 12;
        const double gap = 8;
        const double columnWidth = (width - gap * (m_bands.size() - 1)) / m_bands.size();
        for (size_t i = 0; i < m_bands.size(); ++i)
            m_bands[i]->setGeometry({i * (columnWidth + gap), y, columnWidth, BandSlider::kHeight});
        double buttonY = y + BandSlider::kHeight + 16;
        if (m_saving) {
            const double rowY = y + BandSlider::kHeight + 10;
            const double fieldHeight = std::ceil(m_name->sizeHint().height);
            const double confirmWidth = std::ceil(m_confirm->sizeHint().width);
            const double cancelWidth = std::ceil(m_cancelSave->sizeHint().width);
            const double actionHeight = std::max(std::ceil(m_confirm->sizeHint().height),
                                                 std::ceil(m_cancelSave->sizeHint().height));
            const double rowHeight = std::max(fieldHeight, actionHeight);
            const double fieldWidth = std::max(0.0, width - confirmWidth - cancelWidth - 16);
            m_name->setGeometry({0, rowY + std::round((rowHeight - fieldHeight) / 2), fieldWidth, fieldHeight});
            m_confirm->setGeometry({width - confirmWidth - cancelWidth - 8,
                                    rowY + std::round((rowHeight - actionHeight) / 2), confirmWidth, actionHeight});
            m_cancelSave->setGeometry({width - cancelWidth, rowY + std::round((rowHeight - actionHeight) / 2),
                                       cancelWidth, actionHeight});
            buttonY = rowY + rowHeight + 10;
        }
        const double buttonHeight = std::ceil(m_close->sizeHint().height);
        const double third = std::floor((width - 2 * gap) / 3);
        m_reset->setGeometry({0, buttonY, third, buttonHeight});
        m_savePreset->setGeometry({third + gap, buttonY, third, buttonHeight});
        m_close->setGeometry({width - third, buttonY, third, buttonHeight});
        // El compositor desenfoca el fondo tras toda la ventana redondeada.
        if (Window* w = window(); w && w->backgroundGlassAvailable()) {
            const SizeF size = w->size();
            if (size.width > 0 && size.height > 0)
                w->setBackgroundBlur({0, 0, size.width, size.height}, Theme::current().windowRadius);
        }
    }

    void paint(Painter&) override
    {
        Window* w = window();
        if (!w || !w->backgroundGlassAvailable())
            return;
        const bool darkMode = Theme::current().darkMode;
        if (m_darkMode == darkMode)
            return;
        m_darkMode = darkMode;
        // El mismo cristal que los diálogos del toolkit, con su tinte.
        GlassMaterial glass = popupGlass(darkMode);
        glass.tintAlpha = 0.8;
        w->setBackgroundGlass(glass);
    }

private:
    double topHeight() const { return std::ceil(m_preset->sizeHint().height); }

    double contentHeight() const
    {
        double height = topHeight() + 12 + BandSlider::kHeight;
        if (m_saving)
            height += 10 + std::max(std::ceil(m_name->sizeHint().height), std::ceil(m_confirm->sizeHint().height)) + 10;
        else
            height += 16;
        return height + std::ceil(m_close->sizeHint().height);
    }

    void sync()
    {
        for (size_t i = 0; i < m_bands.size(); ++i)
            m_bands[i]->setGain(m_player.equalizer().gain(i));
        syncPreset();
    }

    void syncPreset()
    {
        const auto& gains = m_player.equalizer().gains();
        const auto& builtins = core::Equalizer::presets();
        const int current = m_preset->currentIndex();
        const auto matches = [&](int index) {
            if (index >= 0 && size_t(index) < builtins.size())
                return builtins[size_t(index)].gains == gains;
            if (index >= int(builtins.size()) && size_t(index - int(builtins.size())) < m_custom.size())
                return m_custom[size_t(index - int(builtins.size()))].gains == gains;
            return false;
        };
        int match = matches(current) ? current : -1;
        for (size_t i = 0; i < builtins.size() && match < 0; ++i) {
            if (builtins[i].gains == gains)
                match = int(i);
        }
        for (size_t i = 0; i < m_custom.size() && match < 0; ++i) {
            if (m_custom[i].gains == gains)
                match = int(builtins.size() + i);
        }
        const int shown = match >= 0 ? match : int(builtins.size() + m_custom.size());
        if (m_preset->currentIndex() != shown)
            m_preset->setCurrentIndex(shown);
    }

    void setSaving(bool saving)
    {
        m_saving = saving;
        if (saving) {
            const int current = m_preset->currentIndex();
            const size_t builtins = core::Equalizer::presets().size();
            if (current >= int(builtins) && size_t(current - int(builtins)) < m_custom.size()) {
                m_name->setText(m_custom[size_t(current - int(builtins))].name);
                m_name->selectAll();
            } else {
                m_name->clear();
            }
            m_confirm->setEnabled(!cleanPresetName(m_name->text()).empty());
        }
        for (View* view : {static_cast<View*>(m_name), static_cast<View*>(m_confirm), static_cast<View*>(m_cancelSave)})
            view->setVisible(saving);
        requestLayout();
        if (saving)
            m_name->setFocus(FocusReason::Other);
    }

    void storePreset()
    {
        const std::string name = cleanPresetName(m_name->text());
        if (name.empty())
            return;
        const std::array<double, core::Equalizer::kBands> gains = m_player.equalizer().gains();
        bool replaced = false;
        for (core::EqualizerPreset& preset : m_custom) {
            if (preset.name == name) {
                preset.gains = gains;
                replaced = true;
                break;
            }
        }
        if (!replaced)
            m_custom.push_back(core::EqualizerPreset {name, gains, true});
        const size_t builtins = core::Equalizer::presets().size();
        size_t index = 0;
        for (size_t i = 0; i < m_custom.size(); ++i) {
            if (m_custom[i].name == name)
                index = i;
        }
        setSaving(false);
        m_preset->setItems(presetNames(m_custom));
        m_preset->setCurrentIndex(int(builtins + index));
        syncPreset();
        if (m_onCustomChanged)
            m_onCustomChanged(m_custom);
        requestLayout();
    }

    static constexpr double kWidth = 396;
    static constexpr double kCaptionHeight = 18;

    core::Player& m_player;
    std::vector<core::EqualizerPreset> m_custom;
    std::function<void(const std::vector<core::EqualizerPreset>&)> m_onCustomChanged;
    Label* m_caption;
    ComboBox* m_preset;
    TextField* m_name;
    DialogButton* m_confirm;
    DialogButton* m_cancelSave;
    DialogButton* m_reset;
    DialogButton* m_savePreset;
    DialogButton* m_close;
    std::vector<BandSlider*> m_bands;
    cutefish::base::Subscription m_changed;
    std::optional<bool> m_darkMode;
    bool m_saving = false;
};

EqualizerDialog::EqualizerDialog(Window* parent, core::Player& player,
                                 std::vector<core::EqualizerPreset> customPresets,
                                 std::function<void(const std::vector<core::EqualizerPreset>&)> onCustomPresetsChanged)
    : m_dialog(std::make_unique<DialogWindow>(parent, i18n::tr("Ecualizador"), 436))
{
    // Como ConfirmDialog: cristal del compositor si está disponible; si no,
    // la ventana conserva su fondo opaco del tema.
    if (Window* w = m_dialog->window(); w && w->backgroundGlassAvailable())
        PopupGlass::prepare(*w);
    Content* content = m_dialog->setContent<Content>(player, std::move(customPresets), std::move(onCustomPresetsChanged));
    content->setCloseAction([this] { m_dialog->close(); });
    m_dialog->window()->addShortcut(NoModifier, key::Escape, [this] { m_dialog->close(); });
    m_dialog->window()->addShortcut(ControlModifier | ShiftModifier, key::letter('e'), [this] { m_dialog->close(); });
}

EqualizerDialog::~EqualizerDialog() = default;

void EqualizerDialog::show()
{
    m_dialog->show();
}

void EqualizerDialog::close()
{
    m_dialog->close();
}

bool EqualizerDialog::isOpen() const
{
    return m_dialog->window() != nullptr && !m_dialog->window()->isHidden();
}

Window* EqualizerDialog::window() const
{
    return m_dialog->window();
}

} // namespace views
