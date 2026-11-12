#include "PluginEditor.h"
#include "Parameters.h"

namespace P = WinRARParams;
namespace L = WinUI::L;

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
juce::Rectangle<int> rect (WinUI::R r) { return { r.x, r.y, r.w, r.h }; }

constexpr std::array<const char*, 5> faderIds { P::threshold, P::ratio, P::attack, P::release, P::knee };
constexpr std::array<const char*, 5> faderNames { "Порог", "Соотношение", "Атака", "Релиз", "Колено" };
constexpr std::array<const char*, 5> faderTips {
    "Порог: уровень, выше которого начинается сжатие. Двойной клик — сброс.",
    "Соотношение: во сколько раз сжимается превышение порога (вверху — ∞ : 1).",
    "Атака: как быстро компрессор реагирует на превышение.",
    "Релиз: как быстро компрессор отпускает сигнал.",
    "Колено: ширина мягкого перехода вокруг порога.",
};

enum MenuIds
{
    idImport = 1, idExport, idSave, idReset, idExit,
    idArchiveParams = 10, idAutogain, idLimiter, idVintage, idOversampling, idTest, idFind, idBypass,
    idSavePreset = 20, idDeletePreset, idOpenFolder,
    idNag = 30, idHistory,
    idWizard = 40, idBuy, idAbout,
    idMethodBase = 100, idDictionaryBase = 120, idDetectorBase = 140,
    idScaleBase = 300, idPresetBase = 1000
};
}

WinRARCompressorAudioProcessorEditor::WinRARCompressorAudioProcessorEditor (WinRARCompressorAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), bypassTool (u8 ("Обход"), "tb_bypass")
{
    float initialScale = processor.getEditorScale();
    setLookAndFeel (&lnf);
    setOpaque (true);
    content.setOpaque (true);
    content.setBounds (0, 0, WinUI::designWidth, WinUI::designHeight);
    addAndMakeVisible (content);

    logo = XP::asset ("logo");
    banner = XP::asset ("banner");
    aboutBanner = XP::asset ("about_banner");
    aboutIcon = XP::asset ("about_icon");
    listIcon = XP::asset ("icon32");

    // Title bar and menu --------------------------------------------------
    titleBar.setBounds (rect (L::titleBar));
    titleBar.onMinimise = [this] { setUiScale (WinUI::minimumScale); };
    titleBar.onMaximise = [this] { fitLargestScale(); };
    titleBar.onClose = [this] {
        XP::showMessage (dialogs, "WinRAR Compressor",
                         u8 ("Невозможно закрыть архив: он используется другим процессом.\n\n"
                             "Процесс: ваша DAW. Закройте окно плагина средствами хоста."), XP::Icon::error);
    };
    content.addAndMakeVisible (titleBar);
    menuBar.setModel (this);
    menuBar.setBounds (rect (L::menuBar));
    content.addAndMakeVisible (menuBar);

    // Toolbar ---------------------------------------------------------------
    const char* toolNames[] { "Открыть", "Сжать", "Тест", "Просмотр", "Удалить", "Найти", "Мастер", "Инфо" };
    const char* toolImages[] { "tb_open", "tb_compress", "tb_test", "tb_view", "tb_delete", "tb_find", "tb_wizard", "tb_info" };
    const char* toolTips[] {
        "Открыть пресет из файла", "Имя и параметры архива: метод сжатия, словарь, повреждение",
        "Тест архива: задержка, сжатие, потери, повреждённые блоки", "Просмотр: кривая сжатия / история сжатия",
        "Удалить: сбросить параметры к значениям по умолчанию", "Найти порог по самому громкому фрагменту",
        "Мастер сжатия: подобрать параметры", "О программе"
    };
    for (size_t i = 0; i < tools.size(); ++i) {
        tools[i] = std::make_unique<XP::ToolButton> (u8 (toolNames[i]), toolImages[i]);
        tools[i]->setTooltip (u8 (toolTips[i]));
        tools[i]->setBounds (L::toolCentres[i] - L::toolWidth / 2, L::toolTop, L::toolWidth, L::toolHeight);
        content.addAndMakeVisible (*tools[i]);
    }
    tools[0]->onClick = [this] { importPreset(); };
    tools[1]->onClick = [this] { XP::showArchiveParameters (dialogs, processor); };
    tools[2]->onClick = [this] { XP::showTest (dialogs, processor); };
    tools[3]->setClickingTogglesState (true);
    tools[3]->onClick = [this] { graph->setHistoryMode (tools[3]->getToggleState()); };
    tools[4]->onClick = [this] { confirmReset(); };
    tools[5]->onClick = [this] { XP::showFind (dialogs, processor); };
    tools[6]->onClick = [this] { XP::showWizard (dialogs, processor); };
    tools[7]->onClick = [this] { XP::showAbout (dialogs); };
    bypassTool.setClickingTogglesState (true);
    bypassTool.setTooltip (u8 ("Обход: сравнить с исходным сигналом (задержка сохраняется)"));
    bypassTool.setBounds (rect (L::bypassButton));
    content.addAndMakeVisible (bypassTool);
    bypassAttachment = std::make_unique<BA> (processor.apvts, P::bypass, bypassTool);

    // Presets ---------------------------------------------------------------
    presetCombo.setTooltip (u8 ("Текущий пресет"));
    presetCombo.onChange = [this] {
        if (updatingPresetUi) return;
        if (const int id = presetCombo.getSelectedId(); id > 0) presets().load (id - 1);
    };
    presetCombo.setBounds (rect (L::presetCombo));
    content.addAndMakeVisible (presetCombo);
    presetList.setModel (this);
    presetList.setRowHeight (29);
    presetList.setOutlineThickness (2);
    // Viewport/scroll bar read these at construction (before our LookAndFeel), so set explicitly.
    presetList.getViewport()->setScrollBarThickness (lnf.getDefaultScrollbarWidth());
    presetList.getVerticalScrollBar().setButtonVisibility (true);
    presetList.setBounds (rect (L::presetList));
    content.addAndMakeVisible (presetList);
    saveButton.setButtonText (u8 ("Сохранить"));
    deleteButton.setButtonText (u8 ("Удалить"));
    saveButton.setTooltip (u8 ("Сохранить текущие параметры как пользовательский пресет"));
    deleteButton.setTooltip (u8 ("Удалить выбранный пользовательский пресет"));
    saveButton.onClick = [this] { savePresetDialog(); };
    deleteButton.onClick = [this] { deleteSelectedPreset(); };
    saveButton.setBounds (rect (L::saveButton));
    deleteButton.setBounds (rect (L::deleteButton));
    content.addAndMakeVisible (saveButton);
    content.addAndMakeVisible (deleteButton);
    presets().onChange = [safe = juce::Component::SafePointer<WinRARCompressorAudioProcessorEditor> (this)] {
        if (safe != nullptr) safe->refreshPresets();
    };

    // Graph and meters ----------------------------------------------------------
    graph = std::make_unique<XP::TransferGraph> (*processor.apvts.getParameter (P::threshold),
                                                 *processor.apvts.getParameter (P::ratio),
                                                 *processor.apvts.getParameter (P::knee));
    graph->setBounds (rect (L::graphPlot));
    content.addAndMakeVisible (*graph);
    meters.setBounds (rect (L::levelsGroup));
    meters.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (meters);

    // Faders ---------------------------------------------------------------------
    for (size_t i = 0; i < faders.size(); ++i) {
        auto& f = faders[i];
        const int cx = L::faderCentres[i];
        f.setBounds (cx - L::faderWidth / 2, L::faderTop, L::faderWidth, L::faderHeight);
        f.setTooltip (u8 (faderTips[i]));
        content.addAndMakeVisible (f);
        faderAttachments[i] = std::make_unique<SA> (processor.apvts, faderIds[i], f);
        auto* param = processor.apvts.getParameter (faderIds[i]);
        f.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        valueBoxes[i] = std::make_unique<XP::ValueBox> (f);
        valueBoxes[i]->setBounds (cx - L::valueBoxW / 2, L::valueBoxY, L::valueBoxW, L::valueBoxH);
        valueBoxes[i]->setTooltip (u8 ("Щёлкните, чтобы ввести значение"));
        content.addAndMakeVisible (*valueBoxes[i]);
    }

    // Additional options --------------------------------------------------------
    const std::pair<juce::ToggleButton*, const char*> checks[] {
        { &autogainBox, "Автогейн" }, { &limiterBox, "Лимитер" }, { &vintageBox, "Винтажный режим" }, { &oversamplingBox, "Oversampling" } };
    const char* checkTips[] {
        "Автоматически компенсирует громкость после сжатия",
        "Брикволл-лимитер −0.3 dBFS с упреждением 1.5 ms",
        "Программно-зависимый релиз и мягкая ламповая сатурация",
        "2× оверсемплинг для сатурации (задержка не меняется)"
    };
    for (int i = 0; i < 4; ++i) {
        checks[i].first->setButtonText (u8 (checks[i].second));
        checks[i].first->setTooltip (u8 (checkTips[i]));
        checks[i].first->setBounds (rect (L::checkFirst).translated (0, i * L::checkStep));
        content.addAndMakeVisible (*checks[i].first);
    }
    autogainAttachment = std::make_unique<BA> (processor.apvts, P::autogain, autogainBox);
    limiterAttachment = std::make_unique<BA> (processor.apvts, P::limiter, limiterBox);
    vintageAttachment = std::make_unique<BA> (processor.apvts, P::vintage, vintageBox);
    oversamplingAttachment = std::make_unique<BA> (processor.apvts, P::oversampling, oversamplingBox);
    detectorBox.addItemList (P::detectorNames(), 1);
    detectorBox.setTooltip (u8 ("Peak — по пикам, RMS — по средней громкости, Solid — «непрерывный архив»: RMS с защитой от пиков"));
    detectorBox.setBounds (rect (L::detectorCombo));
    content.addAndMakeVisible (detectorBox);
    detectorAttachment = std::make_unique<CA> (processor.apvts, P::detector, detectorBox);

    dialogs.setBounds (content.getLocalBounds());
    content.addChildComponent (dialogs);

    refreshPresets();

    // Window size ---------------------------------------------------------------
    setResizable (true, true);
    setResizeLimits (WinUI::windowWidth (WinUI::minimumScale), WinUI::windowHeight (WinUI::minimumScale),
                     WinUI::windowWidth (WinUI::maximumScale), WinUI::windowHeight (WinUI::maximumScale));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (WinUI::designWidth) / WinUI::designHeight);
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForPoint (juce::Desktop::getMousePosition().toFloat())) {
        // Leave room for the host's title bar and window borders on small screens.
        const float fitScale = juce::jmin (static_cast<float> (display->userBounds.getWidth() - 80.0f) / WinUI::windowWidth (1.0f),
                                           static_cast<float> (display->userBounds.getHeight() - 120.0f) / WinUI::windowHeight (1.0f));
        initialScale = juce::jmin (initialScale, fitScale);
    }
    setUiScale (initialScale);
    startTimerHz (30);

    if (processor.isNagEnabled())
        juce::Timer::callAfterDelay (600, [safe = juce::Component::SafePointer<WinRARCompressorAudioProcessorEditor> (this)] {
            if (safe != nullptr && ! safe->dialogs.isShowingDialog()) XP::showNag (safe->dialogs, safe->processor);
        });
}

WinRARCompressorAudioProcessorEditor::~WinRARCompressorAudioProcessorEditor()
{
    stopTimer();
    presets().onChange = nullptr;
    menuBar.setModel (nullptr);
    presetList.setModel (nullptr);
    setLookAndFeel (nullptr);
}

//==============================================================================
void WinRARCompressorAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (XP::C::frame);
}

void WinRARCompressorAudioProcessorEditor::resized()
{
    const auto placement = WinUI::fit (getWidth(), getHeight());
    content.setTransform (juce::AffineTransform::scale (placement.factor).translated (placement.x, placement.y));
    currentScale = WinUI::scaleForFactor (placement.factor);
    processor.setEditorScale (currentScale);
}

void WinRARCompressorAudioProcessorEditor::setUiScale (float scale)
{
    scale = WinUI::validScale (scale);
    setSize (WinUI::windowWidth (scale), WinUI::windowHeight (scale));
}

void WinRARCompressorAudioProcessorEditor::fitLargestScale()
{
    float best = WinUI::maximumScale;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        best = juce::jmin (best, static_cast<float> (display->userBounds.getWidth() - 80.0f) / WinUI::windowWidth (1.0f),
                           static_cast<float> (display->userBounds.getHeight() - 120.0f) / WinUI::windowHeight (1.0f));
    setUiScale (best);
}

//==============================================================================
void WinRARCompressorAudioProcessorEditor::paintContent (juce::Graphics& g)
{
    using namespace XP;
    g.fillAll (C::face);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    drawWindowFrame (g, content.getLocalBounds().toFloat(), static_cast<float> (L::titleBar.h), 6.0f);

    // Toolbar: grip, bottom etch and separator before "Обход".
    const auto tb = rect (L::toolbar);
    g.setColour (C::shadow);
    for (int y = tb.getY() + 8; y < tb.getBottom() - 8; y += 6) g.fillRect (14, y, 3, 3);
    g.setColour (juce::Colours::white);
    for (int y = tb.getY() + 9; y < tb.getBottom() - 7; y += 6) g.fillRect (15, y, 2, 2);
    g.setColour (C::shadow);
    g.fillRect (tb.getX(), tb.getBottom() - 4, tb.getWidth(), 2);
    g.setColour (juce::Colours::white);
    g.fillRect (tb.getX(), tb.getBottom() - 2, tb.getWidth(), 2);
    g.setColour (C::shadow);
    g.fillRect (L::toolSeparatorX, tb.getY() + 8, 2, tb.getHeight() - 20);
    g.setColour (juce::Colours::white);
    g.fillRect (L::toolSeparatorX + 2, tb.getY() + 8, 2, tb.getHeight() - 20);

    // Left panel: etched frame, logo, banner.
    const auto etched = [&g] (juce::Rectangle<int> r) {
        g.setColour (C::shadow); g.drawRect (r, 2);
        g.setColour (juce::Colours::white); g.drawRect (r.translated (2, 2), 2);
    };
    etched (rect (L::leftPanel));
    g.drawImage (logo, rect (L::logo).toFloat(), juce::RectanglePlacement::centred);
    g.drawImage (banner, rect (L::banner).toFloat(), juce::RectanglePlacement::stretchToFit);
    g.setColour (C::shadow);
    g.drawRect (rect (L::banner).expanded (1), 1);
    g.setColour (C::text);
    g.setFont (font (24.0f));
    g.drawText (u8 ("Пресет:"), rect (L::presetLabel), juce::Justification::centredLeft);

    // Graph panel: sunken frame around the black plot.
    etched (rect (L::graphPanel));

    // Levels and About groups.
    drawGroup (g, rect (L::levelsGroup), u8 ("Уровни"));
    drawGroup (g, rect (L::aboutGroup), u8 ("О программе WinRAR Compressor"));
    const auto ab = rect (L::aboutGroup);
    g.drawImage (aboutBanner, juce::Rectangle<float> (static_cast<float> (ab.getX() + 14), static_cast<float> (ab.getY() + 34),
                                                      static_cast<float> (ab.getWidth() - 28), 104.0f), juce::RectanglePlacement::stretchToFit);
    g.drawImage (aboutIcon, juce::Rectangle<float> (static_cast<float> (ab.getX() + 18), static_cast<float> (ab.getY() + 156), 64.0f, 64.0f));
    g.setColour (C::text);
    g.setFont (font (21.0f));
    const int tx = ab.getX() + 102;
    g.drawText (u8 ("WinRAR Compressor 1.0.0 (VST3 x64)"), tx, ab.getY() + 150, ab.getWidth() - 110, 26, juce::Justification::centredLeft);
    g.drawText (u8 ("Компрессия любых данных"), tx, ab.getY() + 174, ab.getWidth() - 110, 26, juce::Justification::centredLeft);
    g.drawText (u8 ("© 2024-2026 RARLAB / tyom1ch"), tx, ab.getY() + 198, ab.getWidth() - 110, 26, juce::Justification::centredLeft);
    const auto field = [&g, &ab] (int y, const char* key, const juce::String& value) {
        const auto k = u8 (key);
        const float kw = juce::GlyphArrangement::getStringWidth (font (21.0f), k);
        g.drawText (k, ab.getX() + 20, y, static_cast<int> (kw) + 4, 26, juce::Justification::centredLeft);
        g.fillRect (static_cast<float> (ab.getX() + 20), static_cast<float> (y + 23), kw, 1.5f);
        g.drawText (value, ab.getX() + 26 + static_cast<int> (kw), y, ab.getWidth() - 40 - static_cast<int> (kw), 26, juce::Justification::centredLeft);
    };
    field (ab.getY() + 247, "Формат:", "VST3");
    field (ab.getY() + 269, "Лицензия:", "Unlimited Compression License");
    g.setColour (C::groupLine);
    g.fillRect (ab.getX() + 20, ab.getY() + 308, ab.getWidth() - 40, 2);
    g.setColour (C::text);
    g.drawText (u8 ("Сжимает динамику, а не ваши файлы."), ab.getX() + 20, ab.getY() + 324, ab.getWidth() - 40, 28, juce::Justification::centredLeft);

    // Compression parameters.
    drawGroup (g, rect (L::paramsGroup), u8 ("Параметры сжатия"));
    g.setFont (font (23.0f));
    for (size_t i = 0; i < faderNames.size(); ++i) {
        const int cx = L::faderCentres[i];
        g.setColour (C::text);
        g.drawText (u8 (faderNames[i]), cx - 85, L::faderLabelY, 170, 32, juce::Justification::centred);
        if (i + 1 < faderNames.size()) {
            const int sx = (cx + L::faderCentres[i + 1]) / 2;
            g.setColour (C::groupLine);
            g.fillRect (sx, L::faderTop - 10, 2, L::faderHeight + 70);
            g.setColour (juce::Colours::white);
            g.fillRect (sx + 2, L::faderTop - 10, 1, L::faderHeight + 70);
        }
    }

    // Additional options.
    drawGroup (g, rect (L::extraGroup), u8 ("Дополнительно"));
    g.setColour (C::text);
    g.setFont (font (24.0f));
    g.drawText (u8 ("Детектор:"), rect (L::detectorLabel), juce::Justification::centredLeft);
}

//==============================================================================
void WinRARCompressorAudioProcessorEditor::timerCallback()
{
    // State may be restored while the editor is already open.
    if (std::abs (processor.getEditorScale() - currentScale) > 0.001f)
        setUiScale (processor.getEditorScale());

    const auto decay = [] (float display, float peak) {
        const float db = juce::Decibels::gainToDecibels (peak, -120.0f);
        return db > display ? db : juce::jmax (-120.0f, display - 1.6f); // ~48 dB/s fall
    };
    inDisplay = decay (inDisplay, processor.meters.inPeak.exchange (0.0f));
    outDisplay = decay (outDisplay, processor.meters.outPeak.exchange (0.0f));
    meters.setLevels (inDisplay, outDisplay);
    graph->setLive (processor.meters.levelDb.load(), processor.meters.grDb.load());
}

//==============================================================================
bool WinRARCompressorAudioProcessorEditor::paramOn (const char* id) const
{
    return processor.apvts.getRawParameterValue (id)->load() > 0.5f;
}

int WinRARCompressorAudioProcessorEditor::choiceIndex (const char* id) const
{
    return juce::roundToInt (processor.apvts.getRawParameterValue (id)->load());
}

void WinRARCompressorAudioProcessorEditor::toggleParam (const char* id)
{
    if (auto* p = processor.apvts.getParameter (id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost (paramOn (id) ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

void WinRARCompressorAudioProcessorEditor::setChoice (const char* id, int index)
{
    if (auto* p = processor.apvts.getParameter (id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (index)));
        p->endChangeGesture();
    }
}

juce::StringArray WinRARCompressorAudioProcessorEditor::getMenuBarNames()
{
    return { u8 ("Файл"), u8 ("Компрессия"), u8 ("Пресеты"), u8 ("Настройки"), u8 ("Справка") };
}

juce::PopupMenu WinRARCompressorAudioProcessorEditor::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;
    switch (index) {
        case 0:
            m.addItem (idImport, u8 ("Открыть пресет из файла…"));
            m.addItem (idExport, u8 ("Экспорт пресета в файл…"));
            m.addItem (idSave, u8 ("Сохранить пресет в список…"));
            m.addSeparator();
            m.addItem (idReset, u8 ("Сбросить все параметры"));
            m.addSeparator();
            m.addItem (idExit, u8 ("Выход"));
            break;
        case 1: {
            m.addItem (idArchiveParams, u8 ("Параметры архива…"));
            juce::PopupMenu methods, dictionaries, detectors;
            const auto methodNames = P::methodNames();
            for (int i = 0; i < methodNames.size(); ++i)
                methods.addItem (idMethodBase + i, methodNames[i], true, choiceIndex (P::method) == i);
            const auto dictNames = P::dictionaryNames();
            for (int i = 0; i < dictNames.size(); ++i)
                dictionaries.addItem (idDictionaryBase + i, dictNames[i], true, choiceIndex (P::dictionary) == i);
            const auto detNames = P::detectorNames();
            for (int i = 0; i < detNames.size(); ++i)
                detectors.addItem (idDetectorBase + i, detNames[i], true, choiceIndex (P::detector) == i);
            m.addSubMenu (u8 ("Метод сжатия"), methods);
            m.addSubMenu (u8 ("Размер словаря"), dictionaries);
            m.addSubMenu (u8 ("Детектор"), detectors);
            m.addSeparator();
            m.addItem (idAutogain, u8 ("Автогейн"), true, paramOn (P::autogain));
            m.addItem (idLimiter, u8 ("Лимитер"), true, paramOn (P::limiter));
            m.addItem (idVintage, u8 ("Винтажный режим"), true, paramOn (P::vintage));
            m.addItem (idOversampling, "Oversampling", true, paramOn (P::oversampling));
            m.addSeparator();
            m.addItem (idTest, u8 ("Тест архива…"));
            m.addItem (idFind, u8 ("Найти порог…"));
            m.addItem (idBypass, u8 ("Обход"), true, paramOn (P::bypass));
            break;
        }
        case 2: {
            const auto& entries = presets().getEntries();
            bool userHeader = false;
            for (int i = 0; i < entries.size(); ++i) {
                const auto& e = entries.getReference (i);
                if (! e.factory && ! userHeader) { m.addSeparator(); m.addSectionHeader (u8 ("Мои пресеты")); userHeader = true; }
                m.addItem (idPresetBase + i, e.name, true, e.name == presets().getCurrentName());
            }
            m.addSeparator();
            m.addItem (idSavePreset, u8 ("Сохранить текущий…"));
            m.addItem (idDeletePreset, u8 ("Удалить выбранный"));
            m.addItem (idOpenFolder, u8 ("Открыть папку пресетов"));
            break;
        }
        case 3: {
            juce::PopupMenu scales;
            for (const int percent : WinUI::scalePercents)
                scales.addItem (idScaleBase + percent, juce::String (percent) + "%", true,
                                juce::roundToInt (currentScale * 100.0f) == percent);
            m.addSubMenu (u8 ("Масштаб интерфейса"), scales);
            m.addItem (idHistory, u8 ("График: история сжатия"), true, graph->isHistoryMode());
            m.addSeparator();
            m.addItem (idNag, u8 ("Напоминать о покупке лицензии"), true, processor.isNagEnabled());
            break;
        }
        case 4:
            m.addItem (idWizard, u8 ("Мастер сжатия…"));
            m.addItem (idBuy, u8 ("Купить лицензию…"));
            m.addSeparator();
            m.addItem (idAbout, u8 ("О программе…"));
            break;
        default: break;
    }
    return m;
}

void WinRARCompressorAudioProcessorEditor::menuItemSelected (int id, int)
{
    if (id >= idPresetBase) { presets().load (id - idPresetBase); return; }
    if (id >= idScaleBase) { setUiScale (static_cast<float> (id - idScaleBase) * 0.01f); return; }
    if (id >= idDetectorBase) { setChoice (P::detector, id - idDetectorBase); return; }
    if (id >= idDictionaryBase) { setChoice (P::dictionary, id - idDictionaryBase); return; }
    if (id >= idMethodBase) { setChoice (P::method, id - idMethodBase); return; }
    switch (id) {
        case idImport: importPreset(); break;
        case idExport: exportPreset(); break;
        case idSave: case idSavePreset: savePresetDialog(); break;
        case idReset: confirmReset(); break;
        case idExit: titleBar.onClose(); break;
        case idArchiveParams: XP::showArchiveParameters (dialogs, processor); break;
        case idAutogain: toggleParam (P::autogain); break;
        case idLimiter: toggleParam (P::limiter); break;
        case idVintage: toggleParam (P::vintage); break;
        case idOversampling: toggleParam (P::oversampling); break;
        case idTest: XP::showTest (dialogs, processor); break;
        case idFind: XP::showFind (dialogs, processor); break;
        case idBypass: toggleParam (P::bypass); break;
        case idDeletePreset: deleteSelectedPreset(); break;
        case idOpenFolder: {
            auto folder = PresetManager::getUserPresetFolder();
            folder.createDirectory();
            folder.startAsProcess();
            break;
        }
        case idNag: processor.setNagEnabled (! processor.isNagEnabled()); break;
        case idHistory:
            tools[3]->setToggleState (! graph->isHistoryMode(), juce::dontSendNotification);
            graph->setHistoryMode (tools[3]->getToggleState());
            break;
        case idWizard: XP::showWizard (dialogs, processor); break;
        case idBuy: XP::showNag (dialogs, processor); break;
        case idAbout: XP::showAbout (dialogs); break;
        default: break;
    }
}

//==============================================================================
int WinRARCompressorAudioProcessorEditor::getNumRows()
{
    return presets().getEntries().size();
}

void WinRARCompressorAudioProcessorEditor::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& entries = presets().getEntries();
    if (! juce::isPositiveAndBelow (row, entries.size())) return;
    const auto& e = entries.getReference (row);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (listIcon, juce::Rectangle<float> (8.0f, (static_cast<float> (height) - 26.0f) * 0.5f, 26.0f, 26.0f));
    const float textX = 44.0f;
    g.setFont (XP::font (23.0f));
    const float textW = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), e.name);
    if (selected) {
        g.setColour (XP::C::selection);
        g.fillRect (juce::Rectangle<float> (textX - 4.0f, 1.0f, juce::jmin (textW + 10.0f, static_cast<float> (width) - textX), static_cast<float> (height) - 2.0f));
    }
    g.setColour (selected ? juce::Colours::white : (e.factory ? XP::C::text : juce::Colour (0xff0b3a8a)));
    g.drawText (e.name, juce::Rectangle<float> (textX, 0.0f, static_cast<float> (width) - textX - 4.0f, static_cast<float> (height)),
                juce::Justification::centredLeft, true);
}

void WinRARCompressorAudioProcessorEditor::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (! updatingPresetUi) presets().load (row);
}

void WinRARCompressorAudioProcessorEditor::refreshPresets()
{
    const juce::ScopedValueSetter<bool> guard (updatingPresetUi, true);
    const auto& entries = presets().getEntries();
    presetCombo.clear (juce::dontSendNotification);
    for (int i = 0; i < entries.size(); ++i)
        presetCombo.addItem (entries.getReference (i).name, i + 1);
    const int current = presets().indexOf (presets().getCurrentName());
    if (current >= 0) presetCombo.setSelectedId (current + 1, juce::dontSendNotification);
    else presetCombo.setText (presets().getCurrentName(), juce::dontSendNotification);
    presetList.updateContent();
    if (current >= 0) { presetList.selectRow (current, true, true); presetList.scrollToEnsureRowIsOnscreen (current); }
    else presetList.deselectAllRows();
    presetList.repaint();
}

void WinRARCompressorAudioProcessorEditor::savePresetDialog()
{
    XP::showSavePreset (dialogs, presets().getCurrentName(), [this] (const juce::String& name) {
        if (! presets().saveUser (name))
            XP::showMessage (dialogs, u8 ("Ошибка"), u8 ("Не удалось сохранить пресет в папку\n")
                             + PresetManager::getUserPresetFolder().getFullPathName(), XP::Icon::error);
    });
}

void WinRARCompressorAudioProcessorEditor::deleteSelectedPreset()
{
    const int row = presetList.getSelectedRow();
    const auto& entries = presets().getEntries();
    if (! juce::isPositiveAndBelow (row, entries.size())) return;
    const auto entry = entries.getReference (row);
    if (entry.factory) {
        XP::showMessage (dialogs, u8 ("Удаление"), u8 ("Заводской пресет «") + entry.name
                         + u8 ("» удалить нельзя: он защищён от записи.\n\nУдалять можно только свои пресеты."), XP::Icon::warning);
        return;
    }
    XP::showMessage (dialogs, u8 ("Подтверждение удаления"),
                     u8 ("Вы действительно хотите отправить «") + entry.name + u8 ("» в корзину?"), XP::Icon::question,
                     { u8 ("Да"), u8 ("Нет") }, [this, row] (int result) { if (result == 0) presets().deleteUser (row); });
}

void WinRARCompressorAudioProcessorEditor::confirmReset()
{
    XP::showMessage (dialogs, u8 ("Удаление"),
                     u8 ("Удалить все настройки и вернуть параметры по умолчанию?\n\nОтменить это действие будет нельзя (кроме Ctrl+Z в вашей DAW)."),
                     XP::Icon::question, { u8 ("Да"), u8 ("Нет") },
                     [this] (int result) { if (result == 0) presets().resetToDefault(); });
}

void WinRARCompressorAudioProcessorEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Открыть пресет WinRAR Compressor"), PresetManager::getUserPresetFolder(),
                                                   juce::String ("*") + PresetManager::fileExtension);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<WinRARCompressorAudioProcessorEditor> (this)] (const juce::FileChooser& fc) {
            if (safe == nullptr || fc.getResult() == juce::File()) return;
            if (! safe->presets().importFrom (fc.getResult()))
                XP::showMessage (safe->dialogs, u8 ("Ошибка"), u8 ("Архив повреждён или имеет неизвестный формат:\n")
                                 + fc.getResult().getFileName(), XP::Icon::error);
        });
}

void WinRARCompressorAudioProcessorEditor::exportPreset()
{
    const auto suggested = PresetManager::getUserPresetFolder().getChildFile (presets().getCurrentName() + PresetManager::fileExtension);
    chooser = std::make_unique<juce::FileChooser> (u8 ("Экспорт пресета"), suggested, juce::String ("*") + PresetManager::fileExtension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<WinRARCompressorAudioProcessorEditor> (this)] (const juce::FileChooser& fc) {
            if (safe == nullptr || fc.getResult() == juce::File()) return;
            auto file = fc.getResult().withFileExtension (PresetManager::fileExtension);
            if (! safe->presets().exportTo (file))
                XP::showMessage (safe->dialogs, u8 ("Ошибка"), u8 ("Не удалось записать файл:\n") + file.getFullPathName(), XP::Icon::error);
        });
}
