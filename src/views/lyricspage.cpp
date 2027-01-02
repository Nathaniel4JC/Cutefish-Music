#include "views/lyricspage.h"

#include "i18n.h"

#include "core/backend.h"
#include "core/player.h"

#include "ui/blurred_copy.h"
#include "ui/cell_layout.h"
#include "ui/frame_client.h"
#include "ui/image.h"
#include "ui/image_view.h"
#include "ui/painter.h"
#include "ui/scroll_view.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

using namespace cutefish::ui;
using Clock = std::chrono::steady_clock;

namespace views {

static constexpr Color kWhite {255, 255, 255, 255};
static constexpr double kSyncedSize = 28;
static constexpr double kPlainSize = 20;
// Lo que falta por cantar de la línea que suena.
static constexpr double kUnsung = 0.35;
// A qué altura queda la línea que suena.
static constexpr double kActivePlace = 0.32;
// Tras mover la letra a mano, lo que tarda en volver a seguir la música.
static constexpr std::chrono::seconds kFollowAgain {5};
static constexpr double kLyricsRadius = 14;
// Radio de la carátula en el panel de reproducción (su placa menos el hueco).
static constexpr double kBarCoverRadius = 10;
// La carátula vuela del panel a su sitio en la letra; el resto se funde.
static constexpr double kOpenTime = 0.36;
static constexpr double kCloseTime = 0.30;

static double seconds(Clock::duration duration)
{
    return std::chrono::duration<double>(duration).count();
}

static Label* addWhiteLabel(View* parent, double size, int weight, double alpha = 1)
{
    Label* label = addLabel(parent, size, weight);
    label->setColor(ColorRecipe(kWhite.withAlpha(alpha)));
    // Al moverse o aclararse perderían el color de los bordes.
    label->setSubpixelAntialiasing(false);
    return label;
}

// Las palabras de una línea, cada una con su propio brillo.
class LineWords : public View
{
public:
    LineWords(const core::LyricLine& line, double size)
        : m_right(line.right)
        , m_space(std::round(size * 0.26))
    {
        for (const core::LyricWord& word : line.words) {
            m_words.push_back({addWhiteLabel(this, size, 700), word.start, word.end});
            m_words.back().label->setText(word.text);
        }
    }

    double heightForWidth(double width) const override { return place(width, false); }

    // Las cantadas brillan, y la que se canta se levanta un poco.
    void setPosition(double position)
    {
        for (const Word& word : m_words) {
            const double progress = std::clamp((position - word.start) / std::max(0.05, word.end - word.start), 0.0, 1.0);
            show(word, kUnsung + (1 - kUnsung) * (1 - (1 - progress) * (1 - progress)), -3 * std::sin(progress * M_PI));
        }
    }

    void setPlain()
    {
        for (const Word& word : m_words)
            show(word, 1, 0);
    }

protected:
    void layout() override { place(geometry().width, true); }

private:
    struct Word
    {
        Label* label;
        double start;
        double end;
    };

    static void show(const Word& word, double opacity, double lift)
    {
        word.label->setOpacity(opacity);
        word.label->setTransform({{0, std::abs(lift) < 0.05 ? 0 : lift}});
    }

    // Reparte las palabras en renglones; devuelve el alto.
    double place(double width, bool apply) const
    {
        double y = 0;
        for (size_t first = 0; first < m_words.size();) {
            double used = 0;
            double height = 0;
            size_t last = first;
            for (; last < m_words.size(); ++last) {
                const SizeF size = m_words[last].label->sizeHint();
                const double wanted = used + (last > first ? m_space : 0) + std::ceil(size.width);
                if (last > first && wanted > width)
                    break;
                used = wanted;
                height = std::max(height, std::ceil(size.height));
            }
            double x = m_right ? std::max(0.0, width - used) : 0;
            for (; first < last; ++first) {
                Label* label = m_words[first].label;
                const double own = std::min(std::ceil(label->sizeHint().width), width);
                if (apply)
                    label->setGeometry({x, y, own, height});
                x += own + m_space;
            }
            y += height;
        }
        return y;
    }

    bool m_right;
    double m_space;
    std::vector<Word> m_words;
};

class LyricLineView : public Clickable
{
public:
    LyricLineView(const core::LyricLine& line, bool synced)
        : m_line(line)
        , m_synced(synced)
    {
        setName("lyric-line");
        if (line.words.empty())
            return;
        const double size = synced ? kSyncedSize : kPlainSize;
        if (synced) {
            m_blurred = addChild<BlurredCopy>(12, 0.45);
            m_blurred->setContent<LineWords>(line, size);
        }
        m_words = addChild<LineWords>(line, size);
        if (synced)
            setCursorShape(CursorShape::Pointer);
    }

    bool acceptsPointer() const override { return m_synced; }
    // El desenfoque sale un poco de la línea.
    RectF visualRect() const override { return localRect().adjusted(-12, -12, 12, 12); }

    double heightForWidth(double width) const override
    {
        if (m_words)
            return m_words->heightForWidth(width);
        return m_synced ? 28 : 18;
    }

    void setTarget(double opacity, double blur, bool active)
    {
        m_opacity.target = opacity;
        m_blur.target = m_blurred ? blur : 0;
        if (m_active && !active && m_words)
            m_words->setPlain();
        m_active = active;
        requestPaint();
    }

    // Se acerca a su aspecto; falso cuando ya llegó. `edge` la apaga cerca de
    // los bordes.
    bool advance(double part, double edge, double position)
    {
        const bool moving = m_opacity.advance(part) | m_blur.advance(part);
        setOpacity(m_opacity.value * edge);
        if (m_words) {
            m_words->setOpacity(1 - m_blur.value);
            if (m_active)
                m_words->setPosition(position);
        } else if (m_active) {
            m_position = position;
            requestPaint();
        }
        if (m_blurred) {
            m_blurred->setVisible(m_blur.value > 0);
            m_blurred->setOpacity(m_blur.value);
        }
        return moving;
    }

protected:
    void layout() override
    {
        for (const auto& child : children())
            child->setGeometry(localRect());
    }

    void paint(Painter& painter) override
    {
        // Tres puntos que se llenan durante un tramo sin voz.
        if (m_words || !m_synced || !m_active)
            return;
        const double progress = std::clamp((m_position - m_line.start) / std::max(0.1, m_line.end - m_line.start), 0.0, 1.0);
        for (int i = 0; i < 3; ++i) {
            const double wave = 0.5 + 0.5 * std::sin(m_position / 0.42 - i * 0.9);
            const double filled = std::clamp(progress * 3 - i, 0.0, 1.0);
            const double size = 11 * (0.85 + 0.3 * wave);
            const double offset = 7 + i * 21.0;
            const double x = m_line.right ? geometry().width - offset : offset;
            painter.fillEllipse({x - size / 2, (geometry().height - size) / 2, size, size},
                                kWhite.withAlpha(std::clamp(0.3 + 0.7 * std::max(filled, wave * 0.3), 0.0, 1.0)));
        }
    }

private:
    struct Eased
    {
        double value = 0;
        double target = 0;

        bool advance(double part)
        {
            value += (target - value) * part;
            if (std::abs(target - value) < 0.01)
                value = target;
            return value != target;
        }
    };

    core::LyricLine m_line;
    bool m_synced;
    bool m_active = false;
    double m_position = 0;
    Eased m_opacity;
    Eased m_blur;
    BlurredCopy* m_blurred = nullptr;
    LineWords* m_words = nullptr;
};

// La letra: sigue la música, y una pulsación en una línea salta a ella.
class LyricsText : public ScrollView
{
public:
    LyricsText()
        : m_content(setContent<Content>(this))
    {
        setName("lyrics-text");
        setVerticalBarPolicy(BarPolicy::AlwaysOff);
        onScrolled = [this] {
            // También lo que sigue por inercia.
            if (m_byHand)
                m_scrolled = Clock::now();
            wake();
        };
    }

    std::function<void(double position)> onSeek;

    void setLyrics(core::Lyrics lyrics)
    {
        for (LyricLineView* line : m_lines)
            m_content->takeChild(line);
        m_lines.clear();
        m_lyrics = std::move(lyrics);
        for (const core::LyricLine& line : m_lyrics.lines) {
            auto* view = m_content->addChild<LyricLineView>(line, m_lyrics.synced);
            view->onClicked = [this, start = line.start] {
                m_byHand = false;
                onSeek(start);
            };
            m_lines.push_back(view);
        }
        m_active = m_lyrics.lineAt(position());
        m_byHand = false;
        m_settled = false;
        retarget();
        m_content->requestLayout();
        requestLayout();
        wake();
    }

    bool isEmpty() const { return m_lines.empty(); }

    void setPosition(double position, bool playing)
    {
        m_position = position;
        m_positionTime = Clock::now();
        m_playing = playing;
        wake();
    }

    // Mueve la letra hasta donde va la música; `part` de 0 a 1 es cuánto de
    // lo que falta. Falso cuando no queda nada por mover.
    bool advance(double part)
    {
        if (m_lines.empty() || geometry().height <= 0)
            return false;
        const double now = position();
        if (m_playing && m_byHand && Clock::now() - m_scrolled > kFollowAgain) {
            m_byHand = false;
            retarget();
        }
        if (const int active = m_lyrics.lineAt(now); active != m_active) {
            m_active = active;
            retarget();
        }
        bool moving = false;
        if (m_lyrics.synced && !m_byHand) {
            const double current = scrollPosition().y;
            double next = current + (scrollTarget() - current) * part;
            if (std::abs(scrollTarget() - next) < 0.5)
                next = scrollTarget();
            setScrollPosition({0, next});
            moving = next != scrollTarget();
        }
        const double top = scrollPosition().y;
        const double height = geometry().height;
        for (LyricLineView* line : m_lines) {
            const RectF& place = line->geometry();
            // Apagada del todo antes de que el borde la corte.
            const double shown = std::min(place.bottom() - top, top + height - place.y);
            const double fade = (shown - std::min(place.height, 40.0)) / 60;
            moving |= line->advance(part, std::clamp(fade, 0.0, 1.0), now + m_lyrics.lead);
        }
        return moving;
    }

    // La posición de ahora: el motor la da a saltos.
    double position() const
    {
        return m_position + (m_playing ? std::min(0.35, seconds(Clock::now() - m_positionTime)) : 0);
    }

    // Con la página a la vista.
    void start()
    {
        m_settled = false;
        m_byHand = false;
        retarget();
        wake();
    }

    void stop() { m_ticker.reset(); }

protected:
    bool scroll(const ScrollEvent& event) override
    {
        m_scrolled = Clock::now();
        if (!std::exchange(m_byHand, true))
            retarget();
        return ScrollView::scroll(event);
    }

    void layout() override
    {
        ScrollView::layout();
        m_settled = false;
        wake();
    }

    void childrenLaidOut() override
    {
        // De golpe la primera vez y al cambiar de tamaño.
        if (!std::exchange(m_settled, true))
            advance(1);
    }

private:
    class Content : public View
    {
    public:
        explicit Content(LyricsText* owner) : m_owner(owner) {}

        double heightForWidth(double width) const override { return m_owner->place(width, false); }

    protected:
        void layout() override { m_owner->place(geometry().width, true); }

    private:
        LyricsText* m_owner;
    };

    class Ticker : public FrameClient
    {
    public:
        Ticker(Window* window, LyricsText* owner) : FrameClient(window), m_owner(owner) {}

        void wake()
        {
            if (!isTicking()) {
                m_last = 0;
                startTicking();
            }
        }

    protected:
        void tick(uint64_t time) override
        {
            const double elapsed = m_last == 0 || time <= m_last ? 1.0 / 60 : double(time - m_last) / 1e9;
            m_last = time;
            const bool moving = m_owner->advance(1 - std::exp(-elapsed / 0.16));
            // En pausa y ya en su sitio no hace falta otro cuadro.
            if (!moving && !(m_owner->m_playing && m_owner->m_lyrics.synced))
                stopTicking();
        }

    private:
        LyricsText* m_owner;
        uint64_t m_last = 0;
    };

    void wake()
    {
        if (!window() || m_lines.empty() || !parent()->isVisible() || !isVisible())
            return;
        if (!m_ticker)
            m_ticker = std::make_unique<Ticker>(window(), this);
        m_ticker->wake();
    }

    // Deja sitio para que cualquier línea llegue a la altura de la que suena.
    double place(double width, bool apply) const
    {
        const double gap = m_lyrics.synced ? 24 : 6;
        double y = m_lyrics.synced ? std::round(geometry().height * kActivePlace) : 60;
        for (LyricLineView* line : m_lines) {
            const double height = line->heightForWidth(width);
            if (apply)
                line->setGeometry({0, y, width, height});
            y += height + gap;
        }
        return y + (m_lyrics.synced ? std::round(geometry().height * (1 - kActivePlace)) - 60 : 60);
    }

    double scrollTarget() const
    {
        const double y = m_lines[size_t(std::max(0, m_active))]->geometry().y - std::round(geometry().height * kActivePlace);
        return std::clamp(y, 0.0, std::max(0.0, contentSize().height - geometry().height));
    }

    // El aspecto que toca a cada línea según lo lejos que está de la que suena.
    void retarget()
    {
        for (int i = 0; i < int(m_lines.size()); ++i) {
            LyricLineView* line = m_lines[size_t(i)];
            const int distance = std::abs(i - m_active);
            if (!m_lyrics.synced)
                line->setTarget(0.92, 0, false);
            else if (i == m_active)
                line->setTarget(1, 0, true);
            else if (m_byHand)
                line->setTarget(0.6, 0, false);
            else if (distance == 1)
                line->setTarget(i < m_active ? 0.38 : 0.5, 0.6, false);
            else if (distance == 2)
                line->setTarget(i < m_active ? 0.28 : 0.38, 0.85, false);
            else
                line->setTarget(0.26, 1, false);
        }
    }

    core::Lyrics m_lyrics;
    Content* m_content;
    std::vector<LyricLineView*> m_lines;
    int m_active = -1;
    double m_position = 0;
    Clock::time_point m_positionTime;
    bool m_playing = false;
    // El usuario la movió, y cuándo.
    bool m_byHand = false;
    Clock::time_point m_scrolled;
    bool m_settled = false;
    std::unique_ptr<Ticker> m_ticker;
};

// Promedia cada punto con sus vecinos en una dirección.
static void blurRow(std::array<double, 3>* first, int step, int count, int radius)
{
    std::vector<std::array<double, 3>> source(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
        source[size_t(i)] = first[i * step];
    for (int i = 0; i < count; ++i) {
        std::array<double, 3> sum {};
        for (int j = i - radius; j <= i + radius; ++j) {
            for (size_t c = 0; c < 3; ++c)
                sum[c] += source[size_t(std::clamp(j, 0, count - 1))][c];
        }
        for (size_t c = 0; c < 3; ++c)
            first[i * step][c] = sum[c] / (2 * radius + 1);
    }
}

// La carátula muy desenfocada, y oscura para que se lea el texto blanco. Es
// pequeña: al estirarla no se nota.
static Image blurredBackdrop(const Image& cover)
{
    static constexpr int kSide = 64;
    std::vector<std::array<double, 3>> pixels(kSide * kSide);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            const int left = x * cover.width() / kSide;
            const int top = y * cover.height() / kSide;
            const int right = std::max(left + 1, (x + 1) * cover.width() / kSide);
            const int bottom = std::max(top + 1, (y + 1) * cover.height() / kSide);
            // Unas pocas muestras bastan en una imagen grande.
            const int stepX = std::max(1, (right - left) / 4);
            const int stepY = std::max(1, (bottom - top) / 4);
            std::array<double, 3> sum {};
            int count = 0;
            for (int v = top; v < bottom; v += stepY) {
                for (int u = left; u < right; u += stepX, ++count) {
                    const Color color = cover.pixel(u, v);
                    sum[0] += color.r;
                    sum[1] += color.g;
                    sum[2] += color.b;
                }
            }
            for (double& channel : sum)
                channel /= count;
            pixels[size_t(y * kSide + x)] = sum;
        }
    }
    for (int pass = 0; pass < 3; ++pass) {
        for (int i = 0; i < kSide; ++i) {
            blurRow(&pixels[size_t(i * kSide)], 1, kSide, 6);
            blurRow(&pixels[size_t(i)], kSide, kSide, 6);
        }
    }
    Image result(kSide, kSide);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            std::array<double, 3>& pixel = pixels[size_t(y * kSide + x)];
            const double light = 0.3 * pixel[0] + 0.59 * pixel[1] + 0.11 * pixel[2];
            // Colores más vivos, y ninguno tan claro que tape la letra.
            const double shade = std::min(0.62, 88 / std::max(1.0, light)) * (1.05 - 0.35 * y / kSide);
            const auto channel = [&](double value) {
                return uint8_t(std::lround(std::clamp((light + (value - light) * 1.35) * shade, 0.0, 255.0)));
            };
            result.setPixel(x, y, {channel(pixel[0]), channel(pixel[1]), channel(pixel[2]), 255});
        }
    }
    return result;
}

// Sin carátula, el degradado que la sustituye.
static Image gradientCover(const std::pair<Color, Color>& colors)
{
    Image image(16, 16);
    for (int y = 0; y < 16; ++y) {
        const auto mix = [y](uint8_t top, uint8_t bottom) { return uint8_t(top + (bottom - top) * y / 15); };
        for (int x = 0; x < 16; ++x) {
            image.setPixel(x, y, {mix(colors.first.r, colors.second.r), mix(colors.first.g, colors.second.g),
                                  mix(colors.first.b, colors.second.b), 255});
        }
    }
    return image;
}

// Avanza la transición de la letra con los fotogramas de la ventana.
class LyricsPage::Ticker : public FrameClient
{
public:
    Ticker(Window* window, LyricsPage* owner)
        : FrameClient(window)
        , m_owner(owner)
    {
    }

    // Empieza (o retoma) la transición desde donde esté.
    void restart()
    {
        m_elapsed = 0;
        m_last = 0;
        if (!isTicking())
            startTicking();
    }

protected:
    void tick(uint64_t time) override
    {
        const double elapsed = m_last == 0 || time <= m_last ? 1.0 / 60 : double(time - m_last) / 1e9;
        m_last = time;
        m_elapsed += elapsed;
        const double duration = m_owner->m_open ? kOpenTime : kCloseTime;
        const double progress = duration > 0 ? std::min(1.0, m_elapsed / duration) : 1.0;
        m_owner->animate(progress);
        if (progress >= 1.0)
            stopTicking();
    }

private:
    LyricsPage* m_owner;
    uint64_t m_last = 0;
    double m_elapsed = 0;
};

LyricsPage::LyricsPage(core::Player& player, core::Backend& backend)
    : m_player(player)
    , m_backend(backend)
    , m_backdrop(addChild<ImageView>())
    , m_cover(addChild<CoverView>(kLyricsRadius))
    , m_like(addChild<LikeButton>(player.library(), 36, 22, true))
    , m_title(addWhiteLabel(this, 20, 700))
    , m_artist(addWhiteLabel(this, 15, 400, 0.7))
    , m_text(addChild<LyricsText>())
    , m_message(addWhiteLabel(this, 20, 600, 0.85))
    , m_detail(addWhiteLabel(this, 14, 400, 0.6))
    , m_source(addWhiteLabel(this, 11, 400, 0.45))
{
    setName("lyrics");
    m_message->setName("lyrics-message");
    m_like->setName("lyrics-like");
    m_cover->setName("lyrics-cover");
    m_backdrop->setName("lyrics-backdrop");
    m_backdrop->setFillMode(ImageView::FillMode::PreserveAspectCrop);
    // La letra se mueve encima sin volver a dibujarlo.
    m_backdrop->setLayered(true);
    for (Label* label : {m_title, m_artist})
        label->setTextAlignment(Label::TextAlignment::Center);
    m_source->setTextAlignment(Label::TextAlignment::Right);
    m_text->onSeek = [this](double position) { m_player.seek(position); };
    setVisible(false);
    m_changed = player.changed.connect([this] {
        if (isOpen())
            refresh();
    });
    m_positionChanged = player.positionChanged.connect([this] {
        if (isOpen())
            m_text->setPosition(m_player.position(), m_player.isPlaying());
    });
}

LyricsPage::~LyricsPage() = default;

void LyricsPage::open()
{
    if (m_open || !m_player.current())
        return;
    // La que falló se busca otra vez.
    if (m_failed)
        m_track = 0;
    // Al abrirse del todo (no al volver de un cierre a medias), la carátula
    // sale del panel de reproducción.
    const bool fromHidden = !isVisible() || m_progress <= 0.0;
    m_open = true;
    if (fromHidden) {
        m_progress = 0;
        if (coverOrigin) {
            const RectF origin = coverOrigin();
            const PointF here = mapToWindow({0, 0});
            m_flightFrom = {origin.x - here.x, origin.y - here.y, origin.width, origin.height};
        } else {
            m_flightFrom = {};
        }
    }
    m_progressFrom = m_progress;
    setVisible(true);
    refresh();
    // Ya con su geometría: el sitio de la carátula queda listo para el primer
    // fotograma y no da un salto.
    if (geometry().width > 0)
        layout();
    else
        applyTransition();
    m_text->start();
    onToggled();
    if (!window()) {
        animate(1.0);
        return;
    }
    if (!m_ticker)
        m_ticker = std::make_unique<Ticker>(window(), this);
    m_ticker->restart();
}

void LyricsPage::close()
{
    if (!m_open)
        return;
    m_open = false;
    m_text->stop();
    onToggled();
    if (!window() || m_progress <= 0.0) {
        m_progress = 0;
        applyTransition();
        setVisible(false);
        return;
    }
    m_progressFrom = m_progress;
    if (!m_ticker)
        m_ticker = std::make_unique<Ticker>(window(), this);
    m_ticker->restart();
}

void LyricsPage::animate(double progress)
{
    const double t = std::clamp(progress, 0.0, 1.0);
    const double target = m_open ? 1.0 : 0.0;
    m_progress = m_progressFrom + (target - m_progressFrom) * t;
    if (t >= 1.0)
        m_progress = target;
    applyTransition();
    if (t >= 1.0 && !m_open)
        setVisible(false);
}

void LyricsPage::applyTransition()
{
    const double p = std::clamp(m_progress, 0.0, 1.0);
    const auto smooth = [](double value) {
        value = std::clamp(value, 0.0, 1.0);
        return value * value * (3 - 2 * value);
    };
    // El fondo desenfocado entra pronto, como un fundido; el texto y lo demás
    // aparecen cuando la carátula ya va llegando a su sitio.
    m_backdrop->setOpacity(smooth(p / 0.75));
    const double content = smooth((p - 0.18) / 0.72);
    for (View* view : {static_cast<View*>(m_like), static_cast<View*>(m_title), static_cast<View*>(m_artist),
                       static_cast<View*>(m_text), static_cast<View*>(m_message), static_cast<View*>(m_detail),
                       static_cast<View*>(m_source)})
        view->setOpacity(content);
    // La carátula viaja del panel a su tamaño en la letra, creciendo de radio.
    const double travel = smooth(p);
    const auto mix = [travel](double from, double to) { return from + (to - from) * travel; };
    m_cover->setGeometry({std::round(mix(m_flightFrom.x, m_coverTarget.x)),
                          std::round(mix(m_flightFrom.y, m_coverTarget.y)),
                          std::round(mix(m_flightFrom.width, m_coverTarget.width)),
                          std::round(mix(m_flightFrom.height, m_coverTarget.height))});
    m_cover->setRadius(mix(kBarCoverRadius, kLyricsRadius));
}

void LyricsPage::refresh()
{
    const core::Track* track = m_player.current();
    if (!track) {
        close();
        return;
    }
    m_cover->setAlbum(track->groupArtist(), track->album, track->cover);
    m_like->setTrack(track->id);
    m_title->setText(track->title);
    m_artist->setText(track->artist);
    updateBackdrop(*track);
    m_text->setPosition(m_player.position(), m_player.isPlaying());
    if (track->id != m_track)
        requestLyrics(*track);
    requestLayout();
}

void LyricsPage::requestLyrics(const core::Track& track)
{
    m_track = track.id;
    m_failed = false;
    const int request = ++m_request;
    m_text->setLyrics({});
    m_source->setText({});
    showMessage(i18n::tr("Buscando la letra…"));
    m_backend.call("lyrics", core::lyricsParams(track),
                   [this, request, alive = std::weak_ptr(m_alive)](const cutefish::base::json::Value& result,
                                                                   const std::string& error) {
                       if (alive.expired() || request != m_request)
                           return;
                       core::Lyrics lyrics = core::parseLyrics(result);
                       if (!error.empty()) {
                           m_failed = true;
                           showMessage(i18n::tr("No se pudo buscar la letra"), error);
                       } else if (lyrics.lines.empty()) {
                           showMessage(i18n::tr("Esta canción no tiene letra disponible"));
                       } else {
                           showMessage({});
                           m_source->setText(i18n::tr("Letra de ") + lyrics.source);
                           m_text->setPosition(m_player.position(), m_player.isPlaying());
                           m_text->setLyrics(std::move(lyrics));
                       }
                   });
}

void LyricsPage::showMessage(const std::string& text, const std::string& detail)
{
    m_message->setText(text);
    m_detail->setText(detail);
    requestLayout();
}

void LyricsPage::updateBackdrop(const core::Track& track)
{
    const std::pair<Color, Color> colors = coverColors(track.groupArtist(), track.album);
    const std::string key = track.cover + '\n' + std::to_string(colors.first.argb());
    if (key == m_backdropKey)
        return;
    m_backdropKey = key;
    // Leer una carátula grande tarda.
    m_backdropJob = cutefish::base::runInThread(
            [path = track.cover, colors] {
                const Image cover = path.empty() ? Image() : Image::fromFile(path);
                return blurredBackdrop(cover.isNull() ? gradientCover(colors) : cover);
            },
            [this](const Image& image) { m_backdrop->setImage(image); });
}

void LyricsPage::layout()
{
    const double width = geometry().width;
    const double height = geometry().height;
    m_backdrop->setGeometry(localRect());

    static constexpr double kTop = 52;
    const double margin = std::round(std::clamp(width * 0.05, 32.0, 72.0));
    const double side = std::round(std::max(120.0, std::min({width * 0.34, height - kTop - 130, 440.0})));
    const double top = std::round(kTop + std::max(0.0, (height - kTop - side - 96) / 2));
    m_coverTarget = {margin, top, side, side};
    placeLabel(m_title, margin, top + side + 18, side, 28);
    placeLabel(m_artist, margin, top + side + 46, side, 22);
    m_like->setGeometry({std::round(margin + (side - 36) / 2), top + side + 76, 36, 36});

    const double left = margin + side + margin;
    const double room = std::max(0.0, width - left - margin);
    m_text->setGeometry({left, kTop, room, std::max(0.0, height - kTop - 24)});
    placeLabel(m_message, left, height / 2 - 14, room, 28);
    placeLabel(m_detail, left, height / 2 + 18, room, 22);
    placeLabel(m_source, left, height - 24, width - left - 16, 18);
    // Coloca la carátula según el avance de la transición (en reposo, en su
    // sitio de la letra) y reparte las opacidades.
    applyTransition();
}

} // namespace views
