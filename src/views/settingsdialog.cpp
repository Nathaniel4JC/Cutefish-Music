#include "views/settingsdialog.h"

#include "core/preferences.h"
#include "core/updater.h"
#include "core/youtubeauth.h"
#include "i18n.h"
#include "version.h"
#include "views/widgets.h"

#include "ui/combo_box.h"
#include "ui/dialog_window.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/popup_glass.h"
#include "ui/slider.h"
#include "ui/switch.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

using namespace cutefish::ui;

namespace views {

namespace {

// Medidas de las filas, compartidas por el alto pedido y el acomodo.
constexpr double kWidth = 424;
constexpr double kHeaderHeight = 22;
constexpr double kRowHeight = 32;
constexpr double kSectionGap = 10;
constexpr double kSliderHeight = 28;
constexpr double kUpdateStatusHeight = 20;
constexpr double kActionHeight = 30;
constexpr double kButtonHeight = 32;
constexpr double kPolicyLabelHeight = 18;

} // namespace

class SettingsDialog::Content : public View
{
public:
    Content(core::Preferences& preferences, core::Updater& updater, core::YouTubeAuth& youtubeAuth)
        : m_preferences(preferences)
        , m_updater(updater)
        , m_auth(youtubeAuth)
        , m_playbackHeader(addHeader(i18n::tr("Reproducción")))
        , m_monoTitle(addLabel(this, 13, 500))
        , m_mono(addChild<Switch>(""))
        , m_gaplessTitle(addLabel(this, 13, 500))
        , m_gapless(addChild<Switch>(""))
        , m_normalizeTitle(addLabel(this, 13, 500))
        , m_normalize(addChild<Switch>(""))
        , m_crossfadeTitle(addLabel(this, 13, 500))
        , m_crossfade(addChild<Switch>(""))
        , m_crossfadeSlider(addChild<Slider>())
        , m_crossfadeValue(addLabel(this, 12, 500))
        , m_menubarHeader(addHeader(i18n::tr("Barra superior")))
        , m_menubarTitle(addLabel(this, 13, 500))
        , m_menubar(addChild<Switch>(""))
        , m_youtubeHeader(addHeader(i18n::tr("YouTube Music")))
        , m_youtubeTitle(addLabel(this, 13, 500))
        , m_youtube(addChild<Switch>(""))
        , m_authStatus(addLabel(this, 12, 400))
        , m_authButton(addChild<DialogButton>())
        , m_updatesHeader(addHeader(i18n::tr("Actualizaciones")))
        , m_updateStatus(addLabel(this, 12, 400))
        , m_checkButton(addChild<DialogButton>(i18n::tr("Buscar actualizaciones")))
        , m_installButton(addChild<DialogButton>(i18n::tr("Descargar e instalar"), true))
        , m_policyLabel(addLabel(this, 12, 400))
        , m_policy(addChild<ComboBox>())
        , m_close(addChild<DialogButton>(i18n::tr("Cerrar"), true))
    {
        setName("settings");
        m_monoTitle->setText(i18n::tr("Audio mono"));
        m_gaplessTitle->setText(i18n::tr("Reproducción sin cortes"));
        m_normalizeTitle->setText(i18n::tr("Normalizar el volumen"));
        m_crossfadeTitle->setText(i18n::tr("Fundido cruzado"));
        m_menubarTitle->setText(i18n::tr("Mostrar el reproductor en la barra superior"));
        m_youtubeTitle->setText(i18n::tr("Activar YouTube Music"));
        m_policyLabel->setText(i18n::tr("Cuando haya una versión nueva:"));
        m_policyLabel->setColor(textAlpha(0.6));
        m_updateStatus->setColor(textAlpha(0.7));
        m_authStatus->setColor(textAlpha(0.7));
        m_crossfadeValue->setTextAlignment(Label::TextAlignment::Right);

        m_mono->setName("settings-mono");
        m_gapless->setName("settings-gapless");
        m_normalize->setName("settings-normalize");
        m_crossfade->setName("settings-crossfade");
        m_crossfadeSlider->setName("settings-crossfade-seconds");
        m_menubar->setName("settings-menubar-player");
        m_youtube->setName("settings-youtube");
        m_authButton->setName("settings-youtube-signin");
        m_checkButton->setName("settings-check-updates");
        m_installButton->setName("settings-install-update");
        m_policy->setName("settings-update-policy");
        m_close->setName("settings-close");
        m_updateStatus->setName("settings-update-status");
        m_authStatus->setName("settings-youtube-status");

        m_mono->onToggled = [this](bool on) { m_preferences.setMonoAudio(on); };
        m_gapless->onToggled = [this](bool on) { m_preferences.setGapless(on); };
        m_normalize->onToggled = [this](bool on) { m_preferences.setNormalizeVolume(on); };
        m_crossfade->onToggled = [this](bool on) { m_preferences.setCrossfade(on); };
        m_crossfadeSlider->setRange(1, 5);
        m_crossfadeSlider->setStepSize(1);
        m_crossfadeSlider->setStepped(true);
        m_crossfadeSlider->onMoved = [this](double value) { m_preferences.setCrossfadeSeconds(int(std::lround(value))); };
        m_menubar->onToggled = [this](bool on) { m_preferences.setMenubarPlayer(on); };
        m_youtube->onToggled = [this](bool on) { m_preferences.setYouTubeMusic(on); };

        m_policy->setItems({i18n::tr("Preguntar antes de instalar"), i18n::tr("Instalar automáticamente")});
        m_policy->setCurrentIndex(m_preferences.updatePolicy() == core::UpdatePolicy::Automatic ? 1 : 0);
        m_policy->onActivated = [this](int index) {
            m_preferences.setUpdatePolicy(index == 1 ? core::UpdatePolicy::Automatic : core::UpdatePolicy::Ask);
        };
        m_checkButton->onClicked = [this] { m_updater.check(); };
        m_installButton->onClicked = [this] { m_updater.install(); };
        m_authButton->onClicked = [this] {
            switch (m_auth.state()) {
            case core::YouTubeAuth::State::SignedIn:
                m_auth.signOut();
                break;
            case core::YouTubeAuth::State::WaitingForBrowser:
            case core::YouTubeAuth::State::SigningIn:
                m_auth.cancel();
                break;
            case core::YouTubeAuth::State::SignedOut:
            case core::YouTubeAuth::State::Failed:
            case core::YouTubeAuth::State::Unknown:
                m_auth.signIn();
                break;
            }
        };

        m_preferencesChanged = m_preferences.changed.connect([this] { syncPreferences(); });
        m_updaterChanged = m_updater.changed.connect([this] { syncUpdater(); });
        m_authChanged = m_auth.changed.connect([this] { syncAuth(); });
        syncPreferences();
        syncUpdater();
        syncAuth();
    }

    void setCloseAction(std::function<void()> action) { m_close->onClicked = std::move(action); }

    SizeF sizeHint() const override { return {kWidth, contentHeight()}; }

protected:
    void layout() override
    {
        const double width = geometry().width;
        double y = 0;
        m_playbackHeader->setGeometry({0, y, width, kHeaderHeight});
        y += kHeaderHeight;
        y = placeSwitchRow(m_monoTitle, m_mono, y, width);
        y = placeSwitchRow(m_gaplessTitle, m_gapless, y, width);
        y = placeSwitchRow(m_normalizeTitle, m_normalize, y, width);
        y = placeSwitchRow(m_crossfadeTitle, m_crossfade, y, width);
        m_crossfadeSlider->setGeometry({0, y, width - 70, kSliderHeight});
        placeLabel(m_crossfadeValue, width - 66, y, 66, kSliderHeight);
        y += kSliderHeight + kSectionGap;

        m_menubarHeader->setGeometry({0, y, width, kHeaderHeight});
        y += kHeaderHeight;
        y = placeSwitchRow(m_menubarTitle, m_menubar, y, width);
        y += kSectionGap;

        m_youtubeHeader->setGeometry({0, y, width, kHeaderHeight});
        y += kHeaderHeight;
        y = placeSwitchRow(m_youtubeTitle, m_youtube, y, width);
        const double authWidth = std::ceil(m_authButton->sizeHint().width);
        const double authHeight = std::ceil(m_authButton->sizeHint().height);
        placeLabel(m_authStatus, 0, y, std::max(0.0, width - authWidth - 10), kRowHeight);
        m_authButton->setGeometry({width - authWidth, y + std::round((kRowHeight - authHeight) / 2), authWidth,
                                   authHeight});
        y += kRowHeight + kSectionGap;

        m_updatesHeader->setGeometry({0, y, width, kHeaderHeight});
        y += kHeaderHeight;
        placeLabel(m_updateStatus, 0, y, width, kUpdateStatusHeight);
        y += kUpdateStatusHeight;
        const double checkWidth = std::ceil(m_checkButton->sizeHint().width);
        const double installWidth = std::ceil(m_installButton->sizeHint().width);
        const double checkHeight = std::ceil(m_checkButton->sizeHint().height);
        const double installHeight = std::ceil(m_installButton->sizeHint().height);
        m_checkButton->setGeometry({0, y + std::round((kActionHeight - checkHeight) / 2), checkWidth, checkHeight});
        m_installButton->setGeometry(
                {width - installWidth, y + std::round((kActionHeight - installHeight) / 2), installWidth, installHeight});
        y += kActionHeight;
        placeLabel(m_policyLabel, 0, y, width, kPolicyLabelHeight);
        y += kPolicyLabelHeight;
        const double comboWidth = std::min(width, std::max(220.0, std::ceil(m_policy->sizeHint().width)));
        const double comboHeight = std::ceil(m_policy->sizeHint().height);
        m_policy->setGeometry({0, y, comboWidth, comboHeight});
        y += comboHeight + 12;
        const double closeWidth = std::ceil(m_close->sizeHint().width);
        const double closeHeight = std::ceil(m_close->sizeHint().height);
        m_close->setGeometry({width - closeWidth, y, closeWidth, closeHeight});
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
        // El mismo cristal que el ecualizador y los diálogos del toolkit.
        GlassMaterial glass = popupGlass(darkMode);
        glass.tintAlpha = 0.8;
        w->setBackgroundGlass(glass);
    }

private:
    Label* addHeader(const std::string& text)
    {
        Label* label = addLabel(this, 11, 700);
        label->setText(text);
        label->setColor(textAlpha(0.55));
        return label;
    }

    double placeSwitchRow(Label* title, Switch* control, double y, double width)
    {
        placeLabel(title, 0, y, std::max(0.0, width - 56), kRowHeight);
        // El tamaño que pide el toolkit (38 × 20 más su margen).
        const SizeF hint = control->sizeHint();
        const double switchWidth = hint.width > 0 ? hint.width : 54;
        const double switchHeight = hint.height > 0 ? hint.height : 24;
        control->setGeometry({width - switchWidth, y + std::round((kRowHeight - switchHeight) / 2), switchWidth,
                              switchHeight});
        return y + kRowHeight;
    }

    double contentHeight() const
    {
        double height = kHeaderHeight + 4 * kRowHeight + kSliderHeight + kSectionGap;
        height += kHeaderHeight + kRowHeight + kSectionGap;
        height += kHeaderHeight + 2 * kRowHeight + kSectionGap;
        height += kHeaderHeight + kUpdateStatusHeight + kActionHeight + kPolicyLabelHeight
                + std::ceil(m_policy->sizeHint().height) + 12 + kButtonHeight;
        return height;
    }

    static std::string secondsText(int seconds)
    {
        return std::to_string(seconds) + " " + (seconds == 1 ? i18n::tr("segundo") : i18n::tr("segundos"));
    }

    void syncPreferences()
    {
        m_mono->setChecked(m_preferences.monoAudio());
        m_gapless->setChecked(m_preferences.gapless());
        m_normalize->setChecked(m_preferences.normalizeVolume());
        m_crossfade->setChecked(m_preferences.crossfade());
        m_crossfadeSlider->setValue(m_preferences.crossfadeSeconds());
        m_crossfadeSlider->setEnabled(m_preferences.crossfade());
        m_crossfadeValue->setText(secondsText(m_preferences.crossfadeSeconds()));
        m_crossfadeValue->setColor(m_preferences.crossfade() ? textAlpha(0.9) : textAlpha(0.4));
        m_menubar->setChecked(m_preferences.menubarPlayer());
        m_youtube->setChecked(m_preferences.youtubeMusic());
        const int policy = m_preferences.updatePolicy() == core::UpdatePolicy::Automatic ? 1 : 0;
        if (m_policy->currentIndex() != policy)
            m_policy->setCurrentIndex(policy);
        syncUpdater();
    }

    void syncUpdater()
    {
        std::string text;
        switch (m_updater.state()) {
        case core::Updater::State::Idle:
            text = std::string(i18n::tr("Versión actual: ")) + version::kVersion;
            break;
        case core::Updater::State::Checking:
            text = i18n::tr("Buscando actualizaciones…");
            break;
        case core::Updater::State::UpToDate:
            text = std::string(i18n::tr("Tienes la última versión (")) + version::kVersion + ")";
            break;
        case core::Updater::State::Available:
            text = std::string(i18n::tr("Hay una versión nueva: ")) + m_updater.latestVersion();
            break;
        case core::Updater::State::Downloading:
            text = std::string(i18n::tr("Descargando la versión ")) + m_updater.latestVersion() + "…";
            break;
        case core::Updater::State::Installing:
            text = std::string(i18n::tr("Instalando la versión ")) + m_updater.latestVersion() + "…";
            break;
        case core::Updater::State::Installed:
            text = std::string(i18n::tr("Versión ")) + m_updater.latestVersion() + i18n::tr(" instalada. Reinicia ")
                    + version::kName + i18n::tr(" para usarla.");
            break;
        case core::Updater::State::Failed:
            text = m_updater.error();
            break;
        }
        m_updateStatus->setText(text);
        m_updateStatus->setColor(m_updater.state() == core::Updater::State::Failed ? ColorRecipe(ColorId::DestructiveAction)
                                                                                   : textAlpha(0.7));
        m_checkButton->setEnabled(!m_updater.isBusy());
        m_checkButton->setVisible(!m_updater.updateAvailable());
        m_installButton->setVisible(m_updater.state() == core::Updater::State::Available);
        requestLayout();
    }

    void syncAuth()
    {
        std::string status;
        std::string action;
        bool enabled = true;
        switch (m_auth.state()) {
        case core::YouTubeAuth::State::Unknown:
            status = i18n::tr("Comprobando la sesión de YouTube Music…");
            action = i18n::tr("Iniciar sesión…");
            enabled = false;
            break;
        case core::YouTubeAuth::State::SignedOut:
            status = i18n::tr("Sin sesión en YouTube Music");
            action = i18n::tr("Iniciar sesión…");
            break;
        case core::YouTubeAuth::State::WaitingForBrowser:
            status = i18n::tr("Inicia sesión en el navegador que se abrió");
            action = i18n::tr("Cancelar");
            break;
        case core::YouTubeAuth::State::SigningIn:
            status = i18n::tr("Comprobando la sesión…");
            action = i18n::tr("Cancelar");
            break;
        case core::YouTubeAuth::State::SignedIn:
            status = i18n::tr("Sesión iniciada en YouTube Music");
            action = i18n::tr("Cerrar sesión");
            break;
        case core::YouTubeAuth::State::Failed:
            status = m_auth.error();
            action = i18n::tr("Reintentar");
            break;
        }
        m_authStatus->setText(status);
        m_authStatus->setColor(m_auth.state() == core::YouTubeAuth::State::Failed ? ColorRecipe(ColorId::DestructiveAction)
                                                                                  : textAlpha(0.7));
        m_authButton->setText(action);
        m_authButton->setEnabled(enabled);
        requestLayout();
    }

    core::Preferences& m_preferences;
    core::Updater& m_updater;
    core::YouTubeAuth& m_auth;

    Label* m_playbackHeader;
    Label* m_monoTitle;
    Switch* m_mono;
    Label* m_gaplessTitle;
    Switch* m_gapless;
    Label* m_normalizeTitle;
    Switch* m_normalize;
    Label* m_crossfadeTitle;
    Switch* m_crossfade;
    Slider* m_crossfadeSlider;
    Label* m_crossfadeValue;
    Label* m_menubarHeader;
    Label* m_menubarTitle;
    Switch* m_menubar;
    Label* m_youtubeHeader;
    Label* m_youtubeTitle;
    Switch* m_youtube;
    Label* m_authStatus;
    DialogButton* m_authButton;
    Label* m_updatesHeader;
    Label* m_updateStatus;
    DialogButton* m_checkButton;
    DialogButton* m_installButton;
    Label* m_policyLabel;
    ComboBox* m_policy;
    DialogButton* m_close;
    cutefish::base::Subscription m_preferencesChanged;
    cutefish::base::Subscription m_updaterChanged;
    cutefish::base::Subscription m_authChanged;
    std::optional<bool> m_darkMode;
};

SettingsDialog::SettingsDialog(Window* parent, core::Preferences& preferences, core::Updater& updater,
                               core::YouTubeAuth& youtubeAuth)
    : m_dialog(std::make_unique<DialogWindow>(parent, i18n::tr("Ajustes"), 464))
{
    if (Window* w = m_dialog->window(); w && w->backgroundGlassAvailable())
        PopupGlass::prepare(*w);
    Content* content = m_dialog->setContent<Content>(preferences, updater, youtubeAuth);
    content->setCloseAction([this] { m_dialog->close(); });
    m_dialog->window()->addShortcut(NoModifier, key::Escape, [this] { m_dialog->close(); });
}

SettingsDialog::~SettingsDialog() = default;

void SettingsDialog::show()
{
    m_dialog->show();
}

void SettingsDialog::close()
{
    m_dialog->close();
}

bool SettingsDialog::isOpen() const
{
    return m_dialog->window() != nullptr && !m_dialog->window()->isHidden();
}

Window* SettingsDialog::window() const
{
    return m_dialog->window();
}

} // namespace views
