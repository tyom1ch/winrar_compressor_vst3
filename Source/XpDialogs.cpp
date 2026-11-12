#include "XpDialogs.h"
#include "PluginProcessor.h"
#include "Parameters.h"

namespace P = WinRARParams;

namespace XP
{
namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

void drawIcon (juce::Graphics& g, juce::Rectangle<float> r, Icon icon)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    switch (icon) {
        case Icon::info:    g.drawImage (asset ("tb_info"), r, juce::RectanglePlacement::centred); return;
        case Icon::archive: g.drawImage (asset ("about_icon"), r, juce::RectanglePlacement::centred); return;
        case Icon::none:    return;
        case Icon::warning: {
            juce::Path tri;
            tri.addTriangle (r.getCentreX(), r.getY() + 2.0f, r.getRight() - 2.0f, r.getBottom() - 4.0f, r.getX() + 2.0f, r.getBottom() - 4.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffef7a), r.getX(), r.getY(), juce::Colour (0xfff2b600), r.getX(), r.getBottom(), false));
            g.fillPath (tri);
            g.setColour (juce::Colour (0xff8a6400));
            g.strokePath (tri, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved));
            g.setColour (juce::Colours::black);
            g.setFont (font (r.getHeight() * 0.62f, true));
            g.drawText ("!", r.withTrimmedTop (r.getHeight() * 0.2f), juce::Justification::centred);
            return;
        }
        case Icon::error:
        case Icon::question: {
            const bool err = icon == Icon::error;
            const auto base = err ? juce::Colour (0xffe0301e) : juce::Colour (0xff2d62d8);
            g.setGradientFill (juce::ColourGradient (base.brighter (0.6f), r.getX(), r.getY(), base.darker (0.3f), r.getRight(), r.getBottom(), false));
            g.fillEllipse (r.reduced (2.0f));
            g.setColour (juce::Colours::white);
            g.drawEllipse (r.reduced (3.0f), 2.5f);
            if (err) {
                const auto c = r.reduced (r.getWidth() * 0.32f);
                juce::Path x;
                x.startNewSubPath (c.getTopLeft()); x.lineTo (c.getBottomRight());
                x.startNewSubPath (c.getTopRight()); x.lineTo (c.getBottomLeft());
                g.strokePath (x, juce::PathStrokeType (r.getWidth() * 0.1f));
            } else {
                g.setFont (font (r.getHeight() * 0.62f, true));
                g.drawText ("?", r, juce::Justification::centred);
            }
            return;
        }
    }
}

class MessageBody : public juce::Component
{
public:
    MessageBody (const juce::String& t, Icon i, int w) : text (t), icon (i)
    {
        juce::AttributedString s;
        s.append (text, font (24.0f), C::text);
        layout.createLayout (s, static_cast<float> (w - 140));
        setSize (w, juce::jmax (110, static_cast<int> (layout.getHeight()) + 40));
    }
    void paint (juce::Graphics& g) override
    {
        drawIcon (g, { 26.0f, 22.0f, 72.0f, 72.0f }, icon);
        layout.draw (g, juce::Rectangle<float> (124.0f, 26.0f, static_cast<float> (getWidth() - 140), static_cast<float> (getHeight() - 30)));
    }
protected:
    juce::String text;
    Icon icon;
    juce::TextLayout layout;
};

// Horizontal XP trackbar with an editable value field on the right.
std::unique_ptr<juce::Slider> makeTrackbar()
{
    auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 120, 40);
    return s;
}

class RowsBody : public juce::Component
{
public:
    void addRow (const juce::String& label, juce::Component& c, int height = 44)
    {
        auto l = std::make_unique<juce::Label> (juce::String(), label);
        l->setFont (font (24.0f));
        addAndMakeVisible (*l); addAndMakeVisible (c);
        rows.push_back ({ std::move (l), &c, height });
    }
    void resized() override
    {
        int y = 20;
        for (auto& r : rows) {
            r.label->setBounds (24, y, labelWidth, r.height);
            r.control->setBounds (24 + labelWidth + 12, y, getWidth() - labelWidth - 60, r.height);
            y += r.height + 16;
        }
    }
    int contentHeight() const
    {
        int h = 20;
        for (auto& r : rows) h += r.height + 16;
        return h + 8;
    }
    int labelWidth = 330;
private:
    struct Row { std::unique_ptr<juce::Label> label; juce::Component* control; int height; };
    std::vector<Row> rows;
};
}

//==============================================================================
DialogHost::DialogHost()
{
    setInterceptsMouseClicks (true, true);
    setVisible (false);
}

DialogHost::~DialogHost() = default;

void DialogHost::show (std::unique_ptr<DialogWindow> w)
{
    current = std::move (w);
    current->host = this;
    addAndMakeVisible (*current);
    resized();
    setVisible (true);
    toFront (false);
    if (auto* b = current->getButton (0)) b->grabKeyboardFocus();
}

void DialogHost::closeCurrent()
{
    // Defer destruction: this is usually called from inside the dialog's own callback.
    if (current == nullptr) return;
    auto* raw = current.release();
    raw->setVisible (false);
    setVisible (false);
    juce::MessageManager::callAsync ([raw] { delete raw; });
}

void DialogHost::resized()
{
    if (current != nullptr)
        current->setCentrePosition (getLocalBounds().getCentre());
}

void DialogHost::mouseDown (const juce::MouseEvent&)
{
    if (current != nullptr) current->flash();
}

//==============================================================================
struct DialogWindow::Flasher final : public juce::Timer
{
    explicit Flasher (DialogWindow& w) : owner (w) {}
    void timerCallback() override
    {
        if (--owner.flashCount <= 0) stopTimer();
        owner.repaint();
    }
    DialogWindow& owner;
};

DialogWindow::DialogWindow (const juce::String& t, std::unique_ptr<juce::Component> b,
                            const juce::StringArray& buttonNames, std::function<void (int)> result)
    : title (t), body (std::move (b)), onResult (std::move (result))
{
    flasher = std::make_unique<Flasher> (*this);
    addAndMakeVisible (*body);
    addAndMakeVisible (closeButton);
    closeButton.onClick = [this] { finish (escapeResult); };
    for (int i = 0; i < buttonNames.size(); ++i) {
        auto* btn = buttons.add (new juce::TextButton (buttonNames[i]));
        btn->onClick = [this, i] { finish (i); };
        addAndMakeVisible (btn);
    }
    const int w = juce::jmax (body->getWidth() + 2 * border, 520);
    setSize (w, captionHeight + body->getHeight() + (buttons.isEmpty() ? 16 : buttonRowHeight) + border);
}

DialogWindow::~DialogWindow() { flasher->stopTimer(); }

void DialogWindow::finish (int result)
{
    auto cb = onResult;
    auto* h = host;
    if (h != nullptr) h->closeCurrent();
    if (cb) cb (result);
}

void DialogWindow::flash()
{
    flashCount = 6;
    flasher->startTimer (90);
    getLookAndFeel().playAlertSound();
}

void DialogWindow::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (r.translated (6.0f, 6.0f).withTrimmedRight (6.0f).withTrimmedBottom (6.0f), 14.0f);
    g.setColour (C::face);
    g.fillRect (r.withTrimmedTop (static_cast<float> (captionHeight)));
    drawWindowFrame (g, r, static_cast<float> (captionHeight), static_cast<float> (border));
    auto caption = r.withHeight (static_cast<float> (captionHeight));
    drawCaptionBar (g, caption, true, 14.0f);
    if ((flashCount & 1) == 1) { g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillRect (caption.withTrimmedTop (8.0f)); }
    g.setColour (juce::Colours::white);
    g.setFont (font (27.0f, true));
    g.drawText (title, caption.withTrimmedLeft (20.0f).withTrimmedRight (70.0f), juce::Justification::centredLeft, true);
}

void DialogWindow::resized()
{
    closeButton.setBounds (getWidth() - 50, 8, 42, 42);
    body->setBounds (border, captionHeight, getWidth() - 2 * border, body->getHeight());
    const int bw = 170, bh = 46, gap = 14;
    int x = getWidth() - border - 24 - (bw + gap) * buttons.size() + gap;
    if (buttons.size() == 1) x = (getWidth() - bw) / 2;
    for (auto* b : buttons) { b->setBounds (x, getHeight() - border - bh - 16, bw, bh); x += bw + gap; }
}

void DialogWindow::mouseDown (const juce::MouseEvent& e)
{
    if (e.y < captionHeight) dragger.startDraggingComponent (this, e);
}

void DialogWindow::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mouseDownPosition.y >= captionHeight) return;
    dragger.dragComponent (this, e, nullptr);
    if (auto* p = getParentComponent())
        setBounds (getBounds().constrainedWithin (p->getLocalBounds()));
}

//==============================================================================
void showMessage (DialogHost& host, const juce::String& title, const juce::String& text, Icon icon,
                  const juce::StringArray& buttons, std::function<void (int)> onResult)
{
    auto w = std::make_unique<DialogWindow> (title, std::make_unique<MessageBody> (text, icon, 760), buttons, std::move (onResult));
    w->escapeResult = buttons.size() - 1;
    host.show (std::move (w));
}

void showAbout (DialogHost& host)
{
    showMessage (host, u8 ("О программе WinRAR Compressor"),
                 u8 ("WinRAR Compressor 1.0.0 (VST3 x64)\n"
                     "Компрессия любых данных\n"
                     "© 2024-2026 RARLAB / tyom1ch\n\n"
                     "Методы сжатия: от «Без сжатия» до «Максимального» — чем сильнее давит "
                     "компрессор, тем «лоссивее» звук.\n"
                     "Повреждённый архив: редкие цифровые глитчи на атаках.\n"
                     "Запись восстановления: сглаживает повреждения.\n\n"
                     "Сжимает динамику, а не ваши файлы."),
                 Icon::archive);
}

//==============================================================================
namespace
{
class NagBody final : public MessageBody
{
public:
    explicit NagBody (WinRARCompressorAudioProcessor& p)
        : MessageBody (u8 ("Срок действия пробной версии истёк.\n\n"
                           "Вы используете WinRAR Compressor уже 40 дней. Пожалуйста, приобретите "
                           "лицензию, чтобы и дальше сжимать динамику без угрызений совести.\n\n"
                           "Плагин продолжит работать в полном объёме. Как обычно."), Icon::archive, 800),
          processor (p)
    {
        dontShow.setButtonText (u8 ("Больше не показывать это окно"));
        dontShow.setToggleState (! processor.isNagEnabled(), juce::dontSendNotification);
        dontShow.onClick = [this] { processor.setNagEnabled (! dontShow.getToggleState()); };
        addAndMakeVisible (dontShow);
        setSize (getWidth(), getHeight() + 50);
    }
    void resized() override { dontShow.setBounds (124, getHeight() - 52, getWidth() - 140, 40); }
private:
    WinRARCompressorAudioProcessor& processor;
    juce::ToggleButton dontShow;
};
}

void showNag (DialogHost& host, WinRARCompressorAudioProcessor& p)
{
    auto* hostPtr = &host;
    auto w = std::make_unique<DialogWindow> (u8 ("Пожалуйста, приобретите WinRAR Compressor"), std::make_unique<NagBody> (p),
        juce::StringArray { u8 ("Купить"), u8 ("Закрыть") }, [hostPtr] (int result) {
            if (result == 0)
                juce::MessageManager::callAsync ([hostPtr] {
                    showMessage (*hostPtr, u8 ("Регистрация"),
                                 u8 ("Спасибо за покупку!\n\nЛицензия: Unlimited Compression License\n"
                                     "Стоимость: 0 ₽, навсегда.\n\n"
                                     "Окно с напоминанием можно отключить в меню «Настройки»."), Icon::info);
                });
        });
    w->escapeResult = 1;
    host.show (std::move (w));
}

//==============================================================================
namespace
{
class ArchiveParamsBody final : public RowsBody
{
public:
    explicit ArchiveParamsBody (juce::AudioProcessorValueTreeState& state)
    {
        method.addItemList (P::methodNames(), 1);
        dictionary.addItemList (P::dictionaryNames(), 1);
        addRow (u8 ("Метод сжатия:"), method);
        addRow (u8 ("Размер словаря:"), dictionary);
        addRow (u8 ("Повреждение архива:"), *corruption);
        addRow (u8 ("Запись восстановления:"), *recovery);
        addRow (u8 ("Смешивание (SFX-параллель):"), *mix);
        addRow (u8 ("Уровень на выходе:"), *output);
        using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
        using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
        attachments.push_back (std::make_unique<CA> (state, P::method, method));
        attachments.push_back (std::make_unique<CA> (state, P::dictionary, dictionary));
        attachments.push_back (std::make_unique<SA> (state, P::corruption, *corruption));
        attachments.push_back (std::make_unique<SA> (state, P::recovery, *recovery));
        attachments.push_back (std::make_unique<SA> (state, P::mix, *mix));
        attachments.push_back (std::make_unique<SA> (state, P::output, *output));
        method.setTooltip (u8 ("Чем выше метод, тем больше цифровых потерь при сильной компрессии"));
        dictionary.setTooltip (u8 ("Окно детектора уровня: больше словарь — плавнее реакция"));
        corruption->setTooltip (u8 ("Вероятность цифровых глитчей на атаках (0% — никогда)"));
        recovery->setTooltip (u8 ("Сглаживает и приглушает повреждения"));
        setSize (900, contentHeight() + 60);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (C::text);
        g.setFont (font (21.0f));
        g.drawText (u8 ("Параметры применяются сразу. Все значения доступны для автоматизации."),
                    juce::Rectangle<int> (24, getHeight() - 50, getWidth() - 48, 36), juce::Justification::centredLeft);
    }
private:
    juce::ComboBox method, dictionary;
    std::unique_ptr<juce::Slider> corruption = makeTrackbar(), recovery = makeTrackbar(), mix = makeTrackbar(), output = makeTrackbar();
    std::vector<std::shared_ptr<void>> attachments; // destroyed before the controls
};
}

void showArchiveParameters (DialogHost& host, WinRARCompressorAudioProcessor& p)
{
    host.show (std::make_unique<DialogWindow> (u8 ("Имя и параметры архива"), std::make_unique<ArchiveParamsBody> (p.apvts),
                                               juce::StringArray { "OK" }, nullptr));
}

//==============================================================================
namespace
{
class TestBody final : public juce::Component, private juce::Timer
{
public:
    explicit TestBody (WinRARCompressorAudioProcessor& p) : processor (p)
    {
        startEvents = processor.meters.corruptEvents.load();
        setSize (860, 470);
        startTimerHz (20);
    }
    void timerCallback() override
    {
        progress = juce::jmin (1.0f, progress + 0.05f);
        maxGr = juce::jmin (maxGr, processor.meters.grDb.load());
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (C::text);
        g.setFont (font (24.0f));
        g.drawText (u8 ("Тестирование архива «Мастер-шина.rar»"), 24, 16, getWidth() - 48, 34, juce::Justification::centredLeft);
        drawProgress (g, { 24.0f, 58.0f, static_cast<float> (getWidth() - 48), 34.0f }, progress);
        if (progress < 1.0f) {
            g.drawText (juce::String (juce::roundToInt (progress * 100.0f)) + "%", 24, 100, getWidth() - 48, 30, juce::Justification::centredRight);
            return;
        }
        const auto& state = processor.apvts;
        const auto choiceText = [&state] (const char* id) { return state.getParameter (id)->getCurrentValueAsText(); };
        const double sr = processor.getCurrentSampleRate();
        const int latency = processor.getLatency();
        const int errors = processor.meters.corruptEvents.load() - startEvents;
        const juce::String lines[] {
            u8 ("Частота дискретизации:  ") + juce::String (juce::roundToInt (sr)) + u8 (" Гц"),
            u8 ("Задержка:  ") + juce::String (latency) + u8 (" сэмплов (") + juce::String (1000.0 * latency / juce::jmax (1.0, sr), 2) + " ms)",
            u8 ("Метод сжатия:  ") + choiceText (P::method) + u8 (",  словарь ") + choiceText (P::dictionary),
            u8 ("Сжатие сейчас / максимум:  ") + juce::String (processor.meters.grDb.load(), 1) + " / " + juce::String (maxGr, 1) + " dB",
            u8 ("Цифровые потери:  ") + juce::String (juce::roundToInt (processor.meters.loss.load() * 100.0f)) + "%",
            u8 ("Повреждённые блоки с начала теста:  ") + juce::String (errors),
        };
        int y = 108;
        for (const auto& l : lines) { g.drawText (l, 24, y, getWidth() - 48, 32, juce::Justification::centredLeft); y += 38; }
        g.setFont (font (25.0f, true));
        const bool corrupted = errors > 0 || processor.apvts.getRawParameterValue (P::corruption)->load() > 0.0f;
        g.setColour (corrupted ? juce::Colour (0xffc01818) : juce::Colour (0xff107010));
        g.drawText (corrupted ? u8 ("Архив повреждён, но звучит интересно. Запись восстановления: ")
                                    + choiceTextPct (P::recovery)
                              : u8 ("Ошибок не обнаружено."),
                    24, y + 8, getWidth() - 48, 36, juce::Justification::centredLeft);
    }
private:
    juce::String choiceTextPct (const char* id) const { return processor.apvts.getParameter (id)->getCurrentValueAsText(); }
    WinRARCompressorAudioProcessor& processor;
    float progress = 0.0f, maxGr = 0.0f;
    int startEvents = 0;
};
}

void showTest (DialogHost& host, WinRARCompressorAudioProcessor& p)
{
    host.show (std::make_unique<DialogWindow> (u8 ("Тест архива"), std::make_unique<TestBody> (p),
                                               juce::StringArray { u8 ("Закрыть") }, nullptr));
}

//==============================================================================
namespace
{
void setParam (juce::AudioProcessorValueTreeState& state, const char* id, float value)
{
    if (auto* p = state.getParameter (id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void applyWizard (WinRARCompressorAudioProcessor& proc, int source, int strength)
{
    struct T { float t, r, a, rel, k; int det, method, dict; bool vintage, limiter; float corruption; };
    static constexpr T templates[] {
        { -24.0f, 3.0f,  6.0f, 150.0f, 8.0f, 1, 0, 3, true,  false, 0.0f },   // vocal
        { -22.0f, 4.0f, 12.0f,  80.0f, 4.0f, 0, 2, 2, false, false, 0.0f },   // drums
        { -20.0f, 4.0f, 25.0f, 220.0f, 6.0f, 1, 1, 5, true,  true,  0.0f },   // bass / 808
        { -10.0f, 1.6f, 30.0f, 250.0f, 10.0f, 1, 0, 5, false, true, 0.0f },   // master bus
        { -16.0f, 2.0f, 20.0f, 120.0f, 6.0f, 1, 0, 6, true,  false, 0.0f },   // group bus
        { -28.0f, 8.0f,  2.0f,  70.0f, 0.0f, 0, 5, 2, false, false, 25.0f },  // lo-fi
    };
    const auto& t = templates[juce::jlimit (0, 5, source)];
    static constexpr float thresholdShift[] { 6.0f, 0.0f, -8.0f };
    static constexpr float ratioScale[] { 0.7f, 1.0f, 1.8f };
    strength = juce::jlimit (0, 2, strength);
    auto& s = proc.apvts;
    setParam (s, P::threshold, juce::jlimit (-60.0f, 0.0f, t.t + thresholdShift[strength]));
    setParam (s, P::ratio, juce::jlimit (1.2f, 20.0f, t.r * ratioScale[strength]));
    setParam (s, P::attack, t.a);
    setParam (s, P::release, t.rel);
    setParam (s, P::knee, t.k);
    setParam (s, P::detector, static_cast<float> (t.det));
    setParam (s, P::method, static_cast<float> (juce::jmin (5, t.method + (strength == 2 && t.method > 0 ? 1 : 0))));
    setParam (s, P::dictionary, static_cast<float> (t.dict));
    setParam (s, P::vintage, t.vintage ? 1.0f : 0.0f);
    setParam (s, P::limiter, t.limiter ? 1.0f : 0.0f);
    setParam (s, P::corruption, t.corruption);
    setParam (s, P::autogain, 1.0f);
    setParam (s, P::mix, 100.0f);
    proc.presets.setCurrentName (u8 ("Мастер: ") + juce::StringArray { u8 ("вокал"), u8 ("барабаны"), u8 ("бас / 808"),
                                                                        u8 ("мастер-шина"), u8 ("шина"), u8 ("лоу-фай") }[source]);
    if (proc.presets.onChange) proc.presets.onChange();
}

class WizardBody final : public juce::Component
{
public:
    WizardBody()
    {
        const char* names[] { "Вокал", "Барабаны", "Бас / 808", "Мастер-шина", "Группа / шина", "Лоу-фай" };
        for (int i = 0; i < 6; ++i) {
            auto* b = sources.add (new juce::ToggleButton (u8 (names[i])));
            b->setRadioGroupId (77);
            b->setClickingTogglesState (true);
            addAndMakeVisible (b);
        }
        sources[0]->setToggleState (true, juce::dontSendNotification);
        strength.addItemList ({ u8 ("Лёгкая"), u8 ("Средняя"), u8 ("Сильная") }, 1);
        strength.setSelectedId (2, juce::dontSendNotification);
        addAndMakeVisible (strength);
        setSize (820, 420);
    }
    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (asset ("tb_wizard"), juce::Rectangle<float> (24.0f, 24.0f, 96.0f, 96.0f), juce::RectanglePlacement::centred);
        g.setColour (C::text);
        g.setFont (font (24.0f));
        g.drawText (u8 ("Мастер подберёт параметры сжатия. Что будем сжимать?"), 140, 20, getWidth() - 160, 34, juce::Justification::centredLeft);
        g.drawText (u8 ("Степень сжатия:"), 140, 330, 220, 40, juce::Justification::centredLeft);
        drawGroup (g, { 140, 60, getWidth() - 164, 256 }, u8 ("Тип данных"), 22.0f);
    }
    void resized() override
    {
        for (int i = 0; i < sources.size(); ++i)
            sources[i]->setBounds (164 + (i / 3) * 300, 96 + (i % 3) * 66, 280, 44);
        strength.setBounds (370, 330, 300, 42);
    }
    int getSource() const { for (int i = 0; i < sources.size(); ++i) if (sources[i]->getToggleState()) return i; return 0; }
    int getStrength() const { return strength.getSelectedId() - 1; }
private:
    juce::OwnedArray<juce::ToggleButton> sources;
    juce::ComboBox strength;
};
}

void showWizard (DialogHost& host, WinRARCompressorAudioProcessor& p)
{
    auto body = std::make_unique<WizardBody>();
    auto* bodyPtr = body.get();
    auto* proc = &p;
    auto w = std::make_unique<DialogWindow> (u8 ("Мастер сжатия"), std::move (body),
        juce::StringArray { u8 ("Готово"), u8 ("Отмена") }, [bodyPtr, proc] (int result) {
            if (result == 0) applyWizard (*proc, bodyPtr->getSource(), bodyPtr->getStrength());
        });
    w->escapeResult = 1;
    host.show (std::move (w));
}

//==============================================================================
namespace
{
class FindBody final : public juce::Component, private juce::Timer
{
public:
    explicit FindBody (WinRARCompressorAudioProcessor& p) : processor (p)
    {
        processor.startLearning();
        setSize (820, 250);
        startTimerHz (20);
    }
    std::function<void()> onFinished;
    void timerCallback() override
    {
        elapsed += 0.05f;
        if (processor.hasLearnResult()) {
            stopTimer();
            const float peak = processor.takeLearnResultDb();
            if (peak < -59.0f) {
                result = u8 ("Сигнал не найден. Запустите воспроизведение и повторите поиск.");
            } else {
                const float threshold = juce::jlimit (-60.0f, 0.0f, std::round (peak - 8.0f));
                setParam (processor.apvts, P::threshold, threshold);
                result = u8 ("Найден пик ") + juce::String (peak, 1) + u8 (" dB. Порог установлен: ")
                       + juce::String (threshold, 1) + u8 (" dB (≈ 8 dB сжатия на пиках).");
            }
            if (onFinished) onFinished();
        } else if (elapsed > 6.0f && result.isEmpty()) {
            stopTimer();
            result = u8 ("Аудио не обрабатывается. Включите воспроизведение и повторите поиск.");
            if (onFinished) onFinished();
        }
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (asset ("tb_find"), juce::Rectangle<float> (24.0f, 24.0f, 80.0f, 80.0f), juce::RectanglePlacement::centred);
        g.setColour (C::text);
        g.setFont (font (24.0f));
        if (result.isEmpty()) {
            g.drawText (u8 ("Поиск оптимального порога… Играйте самый громкий фрагмент."), 124, 24, getWidth() - 140, 34, juce::Justification::centredLeft);
            drawProgress (g, { 124.0f, 80.0f, static_cast<float> (getWidth() - 148), 34.0f }, elapsed / 3.0f);
        } else {
            g.drawFittedText (result, 124, 24, getWidth() - 140, 120, juce::Justification::topLeft, 3);
        }
    }
private:
    WinRARCompressorAudioProcessor& processor;
    float elapsed = 0.0f;
    juce::String result;
};
}

void showFind (DialogHost& host, WinRARCompressorAudioProcessor& p)
{
    auto body = std::make_unique<FindBody> (p);
    auto* bodyPtr = body.get();
    auto w = std::make_unique<DialogWindow> (u8 ("Найти порог"), std::move (body), juce::StringArray { u8 ("Закрыть") }, nullptr);
    auto* winPtr = w.get();
    bodyPtr->onFinished = [winPtr] { if (auto* b = winPtr->getButton (0)) b->setButtonText ("OK"); };
    host.show (std::move (w));
}

//==============================================================================
namespace
{
class SaveBody final : public juce::Component
{
public:
    explicit SaveBody (const juce::String& suggested)
    {
        editor.setFont (font (24.0f));
        editor.setText (suggested, false);
        editor.setSelectAllWhenFocused (true);
        editor.setIndents (8, 8);
        addAndMakeVisible (editor);
        setSize (760, 150);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (C::text);
        g.setFont (font (24.0f));
        g.drawText (u8 ("Имя пресета:"), 24, 16, 300, 34, juce::Justification::centredLeft);
    }
    void resized() override { editor.setBounds (24, 58, getWidth() - 48, 44); }
    juce::TextEditor editor;
};
}

void showSavePreset (DialogHost& host, const juce::String& suggestedName, std::function<void (const juce::String&)> onSave)
{
    auto body = std::make_unique<SaveBody> (suggestedName);
    auto* bodyPtr = body.get();
    auto w = std::make_unique<DialogWindow> (u8 ("Сохранить пресет"), std::move (body),
        juce::StringArray { u8 ("Сохранить"), u8 ("Отмена") }, [bodyPtr, onSave] (int result) {
            if (result == 0 && onSave && bodyPtr->editor.getText().trim().isNotEmpty())
                onSave (bodyPtr->editor.getText().trim());
        });
    w->escapeResult = 1;
    bodyPtr->editor.onReturnKey = [win = w.get()] { win->finish (0); };
    host.show (std::move (w));
    bodyPtr->editor.grabKeyboardFocus();
}
}
