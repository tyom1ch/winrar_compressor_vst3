#include "XpWidgets.h"
#include "BinaryData.h"
#include "CompressorEngine.h"

namespace XP
{
juce::Image asset (const char* name)
{
    const juce::String resource = juce::String (name) + "_png";
    int size = 0;
    if (const char* data = BinaryData::getNamedResource (resource.toRawUTF8(), size))
        return juce::ImageCache::getFromMemory (data, size);
    jassertfalse;
    return {};
}

//==============================================================================
TitleBar::TitleBar() : icon (asset ("icon48"))
{
    for (auto* b : { &minButton, &maxButton, &closeButton }) addAndMakeVisible (b);
    minButton.setTooltip (juce::String::fromUTF8 ("Свернуть (минимальный масштаб)"));
    maxButton.setTooltip (juce::String::fromUTF8 ("Развернуть (максимальный масштаб)"));
    closeButton.setTooltip (juce::String::fromUTF8 ("Закрыть"));
    minButton.onClick = [this] { if (onMinimise) onMinimise(); };
    maxButton.onClick = [this] { if (onMaximise) onMaximise(); };
    closeButton.onClick = [this] { if (onClose) onClose(); };
}

void TitleBar::paint (juce::Graphics& g)
{
    drawCaptionBar (g, getLocalBounds().toFloat(), true, 16.0f);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (icon, juce::Rectangle<float> (14.0f, 14.0f, 38.0f, 38.0f));
    const auto f = font (31.0f, true);
    g.setFont (f);
    const auto textArea = juce::Rectangle<int> (62, 4, getWidth() - 260, getHeight() - 6);
    g.setColour (juce::Colour (0xff0a1e6e));
    g.drawText (title, textArea.translated (2, 2), juce::Justification::centredLeft, true);
    g.setColour (juce::Colours::white);
    g.drawText (title, textArea, juce::Justification::centredLeft, true);
}

void TitleBar::resized()
{
    const int s = 44, y = (getHeight() - s) / 2 + 2;
    closeButton.setBounds (getWidth() - 12 - s, y, s, s);
    maxButton.setBounds (closeButton.getX() - 8 - s, y, s, s);
    minButton.setBounds (maxButton.getX() - 8 - s, y, s, s);
}

//==============================================================================
ToolButton::ToolButton (const juce::String& caption, const char* imageName)
    : juce::Button (caption), image (asset (imageName))
{
    setTooltip (caption);
}

void ToolButton::paintButton (juce::Graphics& g, bool hover, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool pressed = down || getToggleState();
    if (pressed) {
        g.setColour (getToggleState() ? juce::Colour (0xffe1dfd3) : juce::Colour (0xffdcd9cb));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (C::shadow);
        g.drawRoundedRectangle (r, 5.0f, 2.0f);
    } else if (hover) {
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colour (0xffc7c4b6));
        g.drawRoundedRectangle (r, 5.0f, 2.0f);
    }

    const float labelH = 34.0f;
    auto pic = r.withTrimmedBottom (labelH).reduced (4.0f, 6.0f);
    if (pressed) pic.translate (2.0f, 2.0f);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    if (image.isValid()) {
        const float scale = std::min (pic.getHeight() / static_cast<float> (image.getHeight()),
                                      pic.getWidth() / static_cast<float> (image.getWidth()));
        const auto dst = juce::Rectangle<float> (static_cast<float> (image.getWidth()) * scale,
                                                 static_cast<float> (image.getHeight()) * scale).withCentre (pic.getCentre());
        g.setOpacity (isEnabled() ? 1.0f : 0.4f);
        g.drawImage (image, dst);
        g.setOpacity (1.0f);
    }
    g.setColour (isEnabled() ? C::text : C::greyText);
    g.setFont (font (24.0f));
    g.drawText (getButtonText(), r.removeFromBottom (labelH).translated (pressed ? 1.0f : 0.0f, pressed ? 1.0f : -2.0f),
                juce::Justification::centred, false);
}

//==============================================================================
BookFader::BookFader()
{
    setSliderStyle (juce::Slider::LinearVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setSliderSnapsToMousePosition (false);
    setVelocityBasedMode (false);
    getProperties().set ("thumbRadius", thumbRadius);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

namespace
{
void drawBook (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::ColourGradient body (c.brighter (0.35f), r.getX(), r.getY(), c.darker (0.45f), r.getX(), r.getBottom(), false);
    body.addColour (0.25, c.brighter (0.1f));
    body.addColour (0.7, c.darker (0.15f));
    g.setGradientFill (body);
    g.fillRoundedRectangle (r, 5.0f);
    // Shade toward the right edge like the mockup's rounded book spines.
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, r.getCentreX(), 0.0f,
                                             juce::Colours::black.withAlpha (0.25f), r.getRight(), 0.0f, false));
    g.fillRoundedRectangle (r, 5.0f);
    // Gold spine label on the left.
    auto label = juce::Rectangle<float> (r.getX() + 9.0f, r.getY() + 8.0f, 5.0f, r.getHeight() - 16.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffe066), label.getX(), 0.0f,
                                             juce::Colour (0xffd08a10), label.getRight(), 0.0f, false));
    g.fillRoundedRectangle (label, 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r, 5.0f, 2.0f);
}
}

void BookFader::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float bookW = std::min (72.0f, b.getWidth() - 12.0f);
    const auto stack = juce::Rectangle<float> (bookW, b.getHeight() - 14.0f).withCentre (b.getCentre());
    const float bookH = stack.getHeight() / 3.0f;
    const juce::Colour colours[] { juce::Colour (0xffd0213f), juce::Colour (0xff2c40c8), juce::Colour (0xff17963a) };
    for (int i = 0; i < 3; ++i)
        drawBook (g, juce::Rectangle<float> (stack.getX(), stack.getY() + bookH * static_cast<float> (i), stack.getWidth(), bookH - 1.0f)
                         .reduced (0.0f, 1.0f), isEnabled() ? colours[i] : colours[i].withSaturation (0.1f));

    // Belt slot (the fader track) down the middle of the stack.
    const float cx = b.getCentreX();
    const auto slot = juce::Rectangle<float> (cx - 8.0f, stack.getY() - 4.0f, 16.0f, stack.getHeight() + 8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8b23a), slot.getX(), 0.0f, juce::Colour (0xff9b6410), slot.getRight(), 0.0f, false));
    g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawRoundedRectangle (slot, 3.0f, 1.5f);
    const auto rod = juce::Rectangle<float> (cx - 3.0f, stack.getY() - 8.0f, 6.0f, stack.getHeight() + 16.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, rod.getX(), 0.0f, juce::Colour (0xff7d7d78), rod.getRight(), 0.0f, false));
    g.fillRect (rod);
    g.setColour (juce::Colour (0xff202020));
    g.fillRoundedRectangle (juce::Rectangle<float> (cx - 4.0f, rod.getY() - 2.0f, 9.0f, 6.0f), 2.0f);

    // Thumb position follows juce::Slider's own linear mapping (indent = thumb radius).
    const float top = b.getY() + static_cast<float> (thumbRadius);
    const float travel = b.getHeight() - 2.0f * static_cast<float> (thumbRadius);
    const float prop = static_cast<float> (valueToProportionOfLength (getValue()));
    const float ty = top + (1.0f - prop) * travel;
    auto thumb = juce::Rectangle<float> (38.0f, 48.0f).withCentre ({ cx, ty });
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (thumb.translated (2.0f, 3.0f), 4.0f);
    const bool hot = isMouseOverOrDragging();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, thumb.getX(), thumb.getY(),
                                             hot ? juce::Colour (0xffe8e2cc) : juce::Colour (0xffcfcfc8), thumb.getRight(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, 4.0f);
    g.setColour (juce::Colour (0xff2b2b2b));
    g.drawRoundedRectangle (thumb, 4.0f, 2.5f);
    g.fillRect (juce::Rectangle<float> (16.0f, 3.5f).withCentre (thumb.getCentre()));
}

//==============================================================================
ValueBox::ValueBox (juce::Slider& s) : slider (s)
{
    setEditable (true, false, false);
    setJustificationType (juce::Justification::centred);
    setFont (XP::font (24.0f));
    setColour (juce::Label::backgroundColourId, C::window);
    setColour (juce::Label::textWhenEditingColourId, C::text);
    setColour (juce::TextEditor::highlightColourId, C::selection);
    getProperties().set ("xpField", true);
    slider.addListener (this);
    refresh();
}

ValueBox::~ValueBox() { slider.removeListener (this); }

void ValueBox::refresh()
{
    setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
}

void ValueBox::textWasEdited()
{
    auto t = getText().trim().replaceCharacter (',', '.');
    if (t.startsWith (juce::String::fromUTF8 ("∞")) || t.startsWithIgnoreCase ("inf"))
        slider.setValue (slider.getMaximum(), juce::sendNotificationSync);
    else if (t.containsAnyOf ("0123456789"))
        slider.setValue (slider.getValueFromText (t), juce::sendNotificationSync);
    refresh();
}

//==============================================================================
float LedMeters::dbToPosition (float db) noexcept
{
    // Non-linear XP-style scale: 0, -6, -12, -18, -24, -36, -inf.
    static constexpr float dbs[]  { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -60.0f };
    static constexpr float pos[]  { 0.0f, 0.18f, 0.36f, 0.54f, 0.68f, 0.80f, 1.0f };
    if (db >= 0.0f) return 0.0f;
    for (int i = 1; i < 7; ++i)
        if (db >= dbs[i]) {
            const float t = (db - dbs[i - 1]) / (dbs[i] - dbs[i - 1]);
            return pos[i - 1] + t * (pos[i] - pos[i - 1]);
        }
    return 1.0f;
}

void LedMeters::setLevels (float inDb, float outDb)
{
    if (std::abs (inDb - inLevel) > 0.05f || std::abs (outDb - outLevel) > 0.05f) {
        inLevel = inDb; outLevel = outDb; repaint();
    }
}

void LedMeters::paint (juce::Graphics& g)
{
    // Local layout mirrors the mockup "Уровни" group (component origin = group origin).
    const float top = 88.0f, bottom = 336.0f;
    const float columns[] { 74.0f, 126.0f };
    const float colW = 32.0f;
    g.setFont (font (22.0f));
    g.setColour (C::text);
    g.drawText ("IN", juce::Rectangle<float> (columns[0] - 10.0f, 42.0f, colW + 20.0f, 28.0f), juce::Justification::centred);
    g.drawText ("OUT", juce::Rectangle<float> (columns[1] - 14.0f, 42.0f, colW + 28.0f, 28.0f), juce::Justification::centred);

    const char* labels[] { "0", "-6", "-12", "-18", "-24", "-36", nullptr };
    const float labelDb[] { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -60.0f };
    for (int i = 0; i < 7; ++i) {
        const float y = top + dbToPosition (labelDb[i]) * (bottom - top);
        const juce::String text = labels[i] != nullptr ? juce::String (labels[i]) : juce::String::fromUTF8 ("-∞");
        g.drawText (text, juce::Rectangle<float> (4.0f, y - 13.0f, 46.0f, 26.0f), juce::Justification::centredRight);
        g.fillRect (juce::Rectangle<float> (52.0f, y - 1.0f, 12.0f, 2.0f));
    }

    constexpr int segments = 17;
    const float segH = (bottom - top) / static_cast<float> (segments);
    const float levels[] { inLevel, outLevel };
    for (int c = 0; c < 2; ++c) {
        const auto well = juce::Rectangle<float> (columns[c] - 3.0f, top - 4.0f, colW + 6.0f, bottom - top + 8.0f);
        g.setColour (juce::Colour (0xff1a1a14));
        g.fillRect (well);
        const float levelPos = dbToPosition (levels[c]);
        for (int s = 0; s < segments; ++s) {
            const float segTop = top + static_cast<float> (s) * segH;
            const float segPos = (static_cast<float> (s) + 0.5f) / static_cast<float> (segments);
            const bool lit = levelPos <= segPos && levels[c] > -59.0f;
            const juce::Colour base = s < 2 ? juce::Colour (0xffe8242a) : s < 6 ? juce::Colour (0xffd8d21e) : juce::Colour (0xff22c63a);
            const auto seg = juce::Rectangle<float> (columns[c], segTop + 1.5f, colW, segH - 3.0f);
            if (lit) {
                g.setGradientFill (juce::ColourGradient (base.brighter (0.4f), seg.getX(), 0.0f, base.darker (0.2f), seg.getRight(), 0.0f, false));
            } else {
                g.setColour (base.withMultipliedBrightness (0.33f).withMultipliedSaturation (0.8f));
            }
            g.fillRect (seg);
        }
    }
}

//==============================================================================
TransferGraph::TransferGraph (juce::RangedAudioParameter& t, juce::RangedAudioParameter& r, juce::RangedAudioParameter& k)
    : threshold (t), ratio (r), knee (k)
{
    history.fill (0.0f);
    setTooltip (juce::String::fromUTF8 ("Тяните квадраты: порог (по горизонтали) и соотношение (по вертикали). "
                                        "Двойной клик — сброс."));
}

juce::Rectangle<float> TransferGraph::axes() const
{
    const auto b = getLocalBounds().toFloat();
    return { b.getX() + 70.0f, b.getY() + 22.0f, b.getWidth() - 96.0f, b.getHeight() - 70.0f };
}

float TransferGraph::xFor (float db) const { const auto a = axes(); return a.getX() + (juce::jlimit (-60.0f, 0.0f, db) + 60.0f) / 60.0f * a.getWidth(); }
float TransferGraph::yFor (float db) const { const auto a = axes(); return a.getBottom() - (juce::jlimit (-60.0f, 0.0f, db) + 60.0f) / 60.0f * a.getHeight(); }
float TransferGraph::dbForX (float x) const { const auto a = axes(); return (x - a.getX()) / a.getWidth() * 60.0f - 60.0f; }
float TransferGraph::dbForY (float y) const { const auto a = axes(); return (a.getBottom() - y) / a.getHeight() * 60.0f - 60.0f; }

namespace
{
float paramValue (const juce::RangedAudioParameter& p) { return p.convertFrom0to1 (p.getValue()); }
float curveOut (float in, float t, float r, float k) { return in + WinRARDSP::staticGainReduction (in, t, r, k); }
}

juce::Point<float> TransferGraph::thresholdHandle() const
{
    const float t = paramValue (threshold);
    return { xFor (t), yFor (curveOut (t, t, paramValue (ratio), paramValue (knee))) };
}

juce::Point<float> TransferGraph::endHandle() const
{
    return { xFor (0.0f), yFor (curveOut (0.0f, paramValue (threshold), paramValue (ratio), paramValue (knee))) };
}

void TransferGraph::setLive (float inputDb, float grDb)
{
    liveIn = inputDb; liveGr = grDb;
    history[static_cast<size_t> (historyPos)] = grDb;
    historyPos = (historyPos + 1) % static_cast<int> (history.size());
    repaint();
}

void TransferGraph::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0d0f12));
    g.fillRect (b);
    const auto a = axes();

    g.setFont (font (22.0f));
    const juce::Colour grid (0xff3a3e44), label (0xffe8e8e8);
    for (int i = 0; i <= 5; ++i) {
        const float db = -60.0f + 12.0f * static_cast<float> (i);
        const float x = xFor (db), y = yFor (db);
        g.setColour (grid);
        g.drawLine (x, a.getY(), x, a.getBottom(), 1.5f);
        g.drawLine (a.getX(), y, a.getRight(), y, 1.5f);
        g.setColour (label);
        g.drawLine (x, a.getBottom(), x, a.getBottom() + 8.0f, 2.0f);
        g.drawLine (a.getX() - 10.0f, y, a.getX(), y, 2.0f);
        const juce::String xText = i == 5 ? juce::String ("0 dB") : juce::String (juce::roundToInt (db));
        g.drawText (xText, juce::Rectangle<float> (x - 34.0f, a.getBottom() + 8.0f, 68.0f, 28.0f), juce::Justification::centred);
        if (! historyMode) {
            const juce::String yText = i == 0 ? juce::String::fromUTF8 ("-∞") : i == 5 ? juce::String ("0 dB") : juce::String (juce::roundToInt (db));
            g.drawText (yText, juce::Rectangle<float> (b.getX() + 2.0f, y - 14.0f, a.getX() - 14.0f, 28.0f), juce::Justification::centredRight);
        }
    }
    g.setColour (label);
    g.drawLine (a.getX(), a.getY(), a.getX(), a.getBottom(), 2.0f);
    g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getBottom(), 2.0f);

    if (historyMode) {
        // Gain reduction history: 0 dB at the top, -24 dB at the bottom.
        g.setColour (label);
        for (int i = 0; i <= 4; ++i) {
            const float y = a.getY() + a.getHeight() * static_cast<float> (i) / 4.0f;
            g.drawText (i == 0 ? juce::String ("0 dB") : juce::String (-6 * i), juce::Rectangle<float> (b.getX() + 2.0f, y - 14.0f, a.getX() - 14.0f, 28.0f), juce::Justification::centredRight);
        }
        juce::Path p;
        const int n = static_cast<int> (history.size());
        for (int i = 0; i < n; ++i) {
            const float v = history[static_cast<size_t> ((historyPos + i) % n)];
            const float x = a.getX() + a.getWidth() * static_cast<float> (i) / static_cast<float> (n - 1);
            const float y = a.getY() + juce::jlimit (0.0f, 1.0f, -v / 24.0f) * a.getHeight();
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (juce::Colour (0xff3cff6a));
        g.strokePath (p, juce::PathStrokeType (3.0f));
        g.setColour (label);
        g.drawText (juce::String::fromUTF8 ("Сжатие: ") + juce::String (liveGr, 1) + " dB",
                    a.reduced (10.0f).removeFromBottom (30.0f), juce::Justification::bottomRight);
        return;
    }

    const float t = paramValue (threshold), r = paramValue (ratio), k = paramValue (knee);
    juce::Path curve;
    for (int i = 0; i <= 240; ++i) {
        const float in = -60.0f + 60.0f * static_cast<float> (i) / 240.0f;
        const float x = xFor (in), y = yFor (curveOut (in, t, r, k));
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    g.saveState();
    g.reduceClipRegion (a.expanded (12.0f).toNearestInt());
    g.setColour (juce::Colour (0xffeeeeee));
    g.strokePath (curve, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Live level dot on the curve.
    if (liveIn > -60.0f) {
        const auto dot = juce::Point<float> (xFor (liveIn), yFor (liveIn + liveGr));
        g.setColour (juce::Colour (0xff3cff6a));
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (dot));
    }
    for (const auto& h : { juce::Point<float> (xFor (-60.0f), yFor (curveOut (-60.0f, t, r, k))), thresholdHandle(), endHandle() }) {
        const auto sq = juce::Rectangle<float> (18.0f, 18.0f).withCentre (h);
        g.setColour (juce::Colour (0xff0d0f12)); g.fillRect (sq);
        g.setColour (juce::Colours::white); g.drawRect (sq, 2.5f);
    }
    g.restoreState();
}

void TransferGraph::setParam (juce::RangedAudioParameter& p, float value)
{
    p.setValueNotifyingHost (p.convertTo0to1 (value));
    repaint();
}

void TransferGraph::mouseMove (const juce::MouseEvent& e)
{
    const bool near = ! historyMode && (e.position.getDistanceFrom (thresholdHandle()) < 20.0f
                                        || e.position.getDistanceFrom (endHandle()) < 20.0f);
    setMouseCursor (near ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void TransferGraph::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    if (historyMode) return;
    if (e.position.getDistanceFrom (endHandle()) < 22.0f) { drag = Drag::ratio; ratio.beginChangeGesture(); }
    else if (e.position.getDistanceFrom (thresholdHandle()) < 22.0f) { drag = Drag::threshold; threshold.beginChangeGesture(); }
}

void TransferGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::threshold) {
        setParam (threshold, juce::jlimit (-60.0f, 0.0f, dbForX (e.position.x)));
    } else if (drag == Drag::ratio) {
        const float t = paramValue (threshold);
        const float out = juce::jlimit (t, 0.0f, dbForY (e.position.y));
        const float r = out - t <= 0.05f ? 20.0f : -t / (out - t);
        setParam (ratio, juce::jlimit (1.0f, 20.0f, r));
    }
}

void TransferGraph::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::threshold) threshold.endChangeGesture();
    if (drag == Drag::ratio) ratio.endChangeGesture();
    drag = Drag::none;
}

void TransferGraph::mouseDoubleClick (const juce::MouseEvent&)
{
    if (historyMode) return;
    for (auto* p : { &threshold, &ratio }) {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
    repaint();
}

//==============================================================================
IconCombo::IconCombo() : icon (asset ("icon32"))
{
    getProperties().set ("textIndent", 50);
}

void IconCombo::paintOverChildren (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (icon, juce::Rectangle<float> (32.0f, 32.0f).withCentre ({ 24.0f, static_cast<float> (getHeight()) * 0.5f }));
}
}
