// Shoals (Life Pass Filter) — editor. Widgets shared with Facet / Sediments, views of its own.
#include "PluginEditor.h"

using namespace shoalsui;

namespace
{
    const Theme& themeOf (juce::Component& c)
    {
        if (auto* l = dynamic_cast<shoalsui::LookAndFeel*> (&c.getLookAndFeel())) return l->theme();
        static Theme fallback = Settings().makeTheme();
        return fallback;
    }
    Settings* settingsOf (juce::Component& c)
    {
        if (auto* l = dynamic_cast<shoalsui::LookAndFeel*> (&c.getLookAndFeel())) return &l->settings;
        return nullptr;
    }
    juce::Font bodyFont (juce::Component& c, float h, bool bold = false)
    {
        if (auto* s = settingsOf (c)) return s->body (h, bold);
        return juce::Font (juce::FontOptions (h));
    }
    juce::Font displayFont (juce::Component& c, float h)
    {
        if (auto* s = settingsOf (c)) return s->display (h);
        return juce::Font (juce::FontOptions (h, juce::Font::bold));
    }
    void focusRing (juce::Graphics& g, juce::Rectangle<float> r, const Theme& t)
    {
        g.setColour (t.focus);
        g.strokePath (chamfer (r.reduced (1.0f), 8.0f), juce::PathStrokeType (2.0f));
    }
}

//==============================================================================
// LookAndFeel
//==============================================================================
void LookAndFeel::refresh()
{
    t = settings.makeTheme();
    setColour (juce::ResizableWindow::backgroundColourId, t.bg);
    setColour (juce::Label::textColourId, t.text);
    setColour (juce::ComboBox::textColourId, t.text);
    setColour (juce::ComboBox::backgroundColourId, t.panel2);
    setColour (juce::ComboBox::outlineColourId, t.line);
    setColour (juce::ComboBox::arrowColourId, t.dim);
    setColour (juce::PopupMenu::backgroundColourId, t.panel2);
    setColour (juce::PopupMenu::textColourId, t.text);
    setColour (juce::PopupMenu::headerTextColourId, t.dim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, t.value);
    setColour (juce::PopupMenu::highlightedTextColourId, t.light ? t.panel2 : t.bg);
    setColour (juce::TextButton::buttonColourId, t.panel2);
    setColour (juce::TextButton::textColourOffId, t.text);
    setColour (juce::TextButton::textColourOnId, t.bg);
    setColour (juce::ToggleButton::textColourId, t.text);
    setColour (juce::Slider::textBoxTextColourId, t.dim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::outlineWhenEditingColourId, t.focus);
    setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, t.value.withAlpha (0.4f));
    setColour (juce::TextEditor::textColourId, t.text);
    setColour (juce::TextEditor::backgroundColourId, t.panel2);
    setColour (juce::TextEditor::focusedOutlineColourId, t.focus);
    setColour (juce::CaretComponent::caretColourId, t.value);
    setColour (juce::TooltipWindow::backgroundColourId, t.panel2);
    setColour (juce::TooltipWindow::textColourId, t.text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    const auto r   = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (5.0f);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c   = r.getCentre();
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (float) s.valueToProportionOfLength (0.0) : 0.0f;
    const float lo = juce::jmin (from, pos), hi = juce::jmax (from, pos);
    const juce::Colour on = s.isEnabled() ? t.value : t.dim;

    // segmented HUD arc
    constexpr int segs = 25;
    const float segAng = (end - start) / (float) segs;
    for (int i = 0; i < segs; ++i)
    {
        const float mid = ((float) i + 0.5f) / (float) segs;
        const bool lit = (mid >= lo && mid <= hi) || (i == 0 && pos <= 0.0f && ! bipolar && false);
        juce::Path seg;
        seg.addCentredArc (c.x, c.y, rad, rad, 0.0f, start + (float) i * segAng + 0.035f, start + (float) (i + 1) * segAng - 0.035f, true);
        g.setColour (lit ? on : t.line);
        g.strokePath (seg, juce::PathStrokeType (lit ? 4.5f : 3.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    }

    // hub: chamfered square, pointer
    const float hub = rad * 0.52f;
    g.setColour (t.panel2);
    auto hubR = juce::Rectangle<float> (hub * 2.0f, hub * 2.0f).withCentre (c);
    g.fillPath (chamfer (hubR, hub * 0.45f, true, false, true, false));
    g.setColour (t.line);
    g.strokePath (chamfer (hubR, hub * 0.45f, true, false, true, false), juce::PathStrokeType (1.0f));

    const float ang = start + pos * (end - start);
    g.setColour (t.text);
    g.drawLine ({ c.getPointOnCircumference (hub * 0.15f, ang), c.getPointOnCircumference (rad * 0.80f, ang) }, 2.0f);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    const auto path = chamfer (r, 7.0f);
    g.setColour (on ? t.value : (over ? t.line.brighter (0.15f) : t.panel2));
    g.fillPath (path);
    g.setColour (on ? t.value : t.line);
    g.strokePath (path, juce::PathStrokeType (1.0f));

    // state is also shown as a filled / empty square and ON / OFF, never by colour alone
    const juce::Colour ink = on ? (t.light ? t.panel2 : t.bg) : t.text;
    if (b.getButtonText().isEmpty())
    {
        auto inner = r.withSizeKeepingCentre (54.0f, r.getHeight());
        auto sq = inner.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.3f);
        g.setColour (ink);
        if (on) g.fillRect (sq); else g.drawRect (sq, 1.5f);
        g.setFont (settings.display (15.0f));
        g.drawText (on ? "ON" : "OFF", inner, juce::Justification::centredLeft);
        if (b.hasKeyboardFocus (true)) focusRing (g, b.getLocalBounds().toFloat(), t);
        return;
    }
    auto box = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.3f);
    g.setColour (ink);
    if (on) g.fillRect (box); else g.drawRect (box, 1.5f);
    g.setFont (settings.display (14.0f));
    auto stateR = r.removeFromRight (34.0f);
    g.drawText (on ? "ON" : "OFF", stateR, juce::Justification::centred);
    g.setFont (settings.body (13.0f, true));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

    if (b.hasKeyboardFocus (true)) focusRing (g, b.getLocalBounds().toFloat(), t);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const auto path = chamfer (r, 8.0f);
    const bool on = b.getToggleState() || down;
    const auto onCol = b.getProperties().contains ("warnWhenOn") ? t.warn : t.value;
    g.setColour (on ? onCol : (over ? t.line : t.panel2));
    g.fillPath (path);
    g.setColour (on ? onCol : t.line);
    g.strokePath (path, juce::PathStrokeType (1.2f));
    if (b.hasKeyboardFocus (false)) focusRing (g, b.getLocalBounds().toFloat(), t);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    g.setColour ((b.getToggleState() || down) ? (t.light ? t.panel2 : t.bg) : t.text);
    g.setFont (settings.display (15.0f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 2), juce::Justification::centred, 1, 0.8f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    const auto path = chamfer (r, 6.0f);
    g.setColour (t.panel2);
    g.fillPath (path);
    const bool f = box.hasKeyboardFocus (false);
    g.setColour (f ? t.focus : t.line);
    g.strokePath (path, juce::PathStrokeType (f ? 2.0f : 1.0f));

    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 5.0f, ay - 2.5f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 5.0f, ay - 2.5f);
    g.setColour (box.isEnabled() ? t.value : t.dim);
    g.strokePath (arrow, juce::PathStrokeType (2.0f));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (6, 1, box.getWidth() - 28, box.getHeight() - 2);
    l.setFont (settings.body (14.0f));
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (t.panel2);
    g.setColour (t.line);
    g.drawRect (0, 0, w, h, 1);
}

//==============================================================================
// Controls
//==============================================================================
Control::Control (const juce::String& paramID, const juce::String& label, const juce::String& a11y)
    : id (paramID), labelText (label), hint (describe (paramID)), a11yTitle (a11y.isEmpty() ? label : a11y)
{
    addMouseListener (this, true);
}

void Control::mouseEnter (const juce::MouseEvent&) { showHint(); }

void Control::focusChanged (bool f)
{
    focused = f;
    repaint();
    if (f) showHint();
}

void Control::showHint()
{
    if (auto* c = findParentComponentOfClass<Content>()) c->showHint (labelText, hint);
}

void Control::paintOverChildren (juce::Graphics& g)
{
    if (focused) focusRing (g, getLocalBounds().toFloat(), themeOf (*this));
}

//------------------------------------------------------------------------------
bool Knob::S::keyPressed (const juce::KeyPress& k)
{
    const int kc = k.getKeyCode();
    const bool fine = k.getModifiers().isShiftDown();
    double d = 0.0;
    if (kc == juce::KeyPress::upKey || kc == juce::KeyPress::rightKey)        d = fine ? 0.002 : 0.01;
    else if (kc == juce::KeyPress::downKey || kc == juce::KeyPress::leftKey)  d = fine ? -0.002 : -0.01;
    else if (kc == juce::KeyPress::pageUpKey)   d = 0.1;
    else if (kc == juce::KeyPress::pageDownKey) d = -0.1;
    else if (kc == juce::KeyPress::homeKey) { setValue (getMinimum(), juce::sendNotificationSync); return true; }
    else if (kc == juce::KeyPress::endKey)  { setValue (getMaximum(), juce::sendNotificationSync); return true; }
    else if (kc == juce::KeyPress::deleteKey || kc == juce::KeyPress::backspaceKey)
    {
        setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
        return true;
    }
    else if (k.getTextCharacter() == 'm' || k.getTextCharacter() == 'M')
    {
        if (onLearn) onLearn();
        return true;
    }
    else return juce::Slider::keyPressed (k);

    const double cur = getValue();
    double nv = proportionOfLengthToValue (juce::jlimit (0.0, 1.0, valueToProportionOfLength (cur) + d));
    const double interval = getInterval();
    if (interval > 0.0)
    {
        nv = getMinimum() + interval * std::round ((nv - getMinimum()) / interval);
        if (std::abs (nv - cur) < interval * 0.5) nv = cur + (d > 0.0 ? interval : -interval);
    }
    setValue (juce::jlimit (getMinimum(), getMaximum(), nv), juce::sendNotificationSync);
    return true;
}

Knob::Knob (ShoalsProcessor& p, const juce::String& paramID, const juce::String& label, const juce::String& a11y, bool isCompact)
    : Control (paramID, label, a11y), proc (p), compact (isCompact)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    if (compact) slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 16);
    else         slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 17);
    slider.setWantsKeyboardFocus (true);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setTitle (a11yTitle);
    slider.setDescription (hint);
    slider.setHelpText ("Arrows adjust, Shift for fine, Page Up and Down for big steps, Delete resets, M for MIDI learn.");
    slider.onFocusChange = [this] (bool f) { focusChanged (f); };
    slider.onMenu  = [this] { showMenu(); };
    slider.onLearn = [this]
    {
        proc.startMidiLearn (id);
        if (auto* c = findParentComponentOfClass<Content>()) c->announce ("MIDI learn for " + labelText + ": move a controller.");
    };
    addAndMakeVisible (slider);

    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramID, slider);
    if (auto* prm = p.apvts.getParameter (paramID))
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    lastMapping = proc.midiLearnInfo (id);
    startTimerHz (6);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (compact ? 16 : 19);
    slider.setBounds (r.withTrimmedBottom (2));
}

void Knob::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto top = getLocalBounds().removeFromTop (19).toFloat();
    if (learning)
    {
        g.setColour (t.warn);
        g.drawRect (getLocalBounds().toFloat().reduced (1.0f), 1.5f);
        g.setFont (displayFont (*this, 13.0f));
        g.drawText ("MOVE A CONTROL", top, juce::Justification::centred);
        return;
    }
    g.setColour (t.text);
    g.setFont (bodyFont (*this, 13.0f, true));
    g.drawFittedText (labelText, top.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    if (lastMapping.isNotEmpty())
    {
        g.setColour (t.mod);
        g.setFont (bodyFont (*this, 10.0f, true));
        g.drawText (lastMapping.replace ("CC ", "CC"), getLocalBounds().toFloat().removeFromRight (30.0f).removeFromTop (36.0f).withTrimmedTop (18.0f),
                    juce::Justification::centredRight);
    }
}

void Knob::timerCallback()
{
    const bool l = proc.isLearning (id);
    const auto mapping = proc.midiLearnInfo (id);
    if (l != learning || mapping != lastMapping)
    {
        if (learning && ! l && mapping.isNotEmpty() && mapping != lastMapping)
            if (auto* c = findParentComponentOfClass<Content>()) c->announce (labelText + " mapped to " + mapping);
        learning = l;
        lastMapping = mapping;
        repaint();
    }
}

void Knob::showMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (lastMapping.isEmpty() ? labelText + ": no MIDI mapping" : labelText + ": " + lastMapping);
    m.addItem (1, "MIDI learn (then move a controller)");
    m.addItem (2, "Clear MIDI mapping", lastMapping.isNotEmpty());
    m.addSeparator();
    m.addItem (3, "Reset to default");
    juce::Component::SafePointer<Knob> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slider), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->slider.onLearn();
        if (r == 2) safe->proc.clearMidiLearn (safe->id);
        if (r == 3) safe->slider.setValue (safe->slider.getDoubleClickReturnValue(), juce::sendNotificationSync);
    });
}

//------------------------------------------------------------------------------
Action::Action (const juce::String& paramID, const juce::String& label, const juce::String& buttonText,
                const juce::String& a11y, const juce::String& description)
    : Control (paramID, label, a11y)
{
    hint = description;
    button.setButtonText (buttonText);
    button.setTitle (a11yTitle);
    button.setDescription (description);
    button.setWantsKeyboardFocus (true);
    button.onFocusChange = [this] (bool f) { focusChanged (f); };
    addAndMakeVisible (button);
}

void Action::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (16);
    button.setBounds (r.withSizeKeepingCentre (r.getWidth() - 6, 30).withY (r.getY() + juce::jmax (1, (r.getHeight() - 30) / 2 - 4)));
}

void Action::paint (juce::Graphics& g)
{
    g.setColour (themeOf (*this).text);
    g.setFont (bodyFont (*this, 12.5f, true));
    g.drawFittedText (labelText, getLocalBounds().removeFromTop (16), juce::Justification::centred, 1, 0.8f);
}

//------------------------------------------------------------------------------
Choice::Choice (ShoalsProcessor& p, const juce::String& paramID, const juce::String& label, const juce::String& a11y)
    : Control (paramID, label, a11y)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (paramID)))
        box.addItemList (c->choices, 1);
    box.setWantsKeyboardFocus (true);
    box.setTitle (a11yTitle);
    box.setDescription (hint);
    box.onFocusChange = [this] (bool f) { focusChanged (f); };
    addAndMakeVisible (box);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, paramID, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (19);
    box.setBounds (r.withSizeKeepingCentre (r.getWidth() - 6, 30).withY (r.getY() + juce::jmax (2, (r.getHeight() - 30) / 2 - 8)));
}

void Choice::paint (juce::Graphics& g)
{
    g.setColour (themeOf (*this).text);
    g.setFont (bodyFont (*this, 13.0f, true));
    g.drawFittedText (labelText, getLocalBounds().removeFromTop (19), juce::Justification::centred, 1, 0.8f);
}

Toggle::Toggle (ShoalsProcessor& p, const juce::String& paramID, const juce::String& label, const juce::String& a11y)
    : Control (paramID, label, a11y)
{
    btn.setClickingTogglesState (true);
    btn.setWantsKeyboardFocus (true);
    btn.setTitle (a11yTitle);
    btn.setDescription (hint);
    btn.onFocusChange = [this] (bool f) { focusChanged (f); };
    addAndMakeVisible (btn);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramID, btn);
}

void Toggle::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (19);
    btn.setBounds (r.withSizeKeepingCentre (r.getWidth() - 6, 32).withY (r.getY() + juce::jmax (2, (r.getHeight() - 32) / 2 - 8)));
}

void Toggle::paint (juce::Graphics& g)
{
    g.setColour (themeOf (*this).text);
    g.setFont (bodyFont (*this, 13.0f, true));
    g.drawFittedText (labelText, getLocalBounds().removeFromTop (19), juce::Justification::centred, 1, 0.8f);
}


//------------------------------------------------------------------------------
void Section::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto path = chamfer (r, 16.0f);
    g.setColour (t.panel);
    g.fillPath (path);
    g.setColour (t.line);
    g.strokePath (path, juce::PathStrokeType (1.0f));

    g.setColour (t.value);
    g.setFont (displayFont (*this, 22.0f));
    g.drawText (number, 12, 6, 34, 24, juce::Justification::left);
    g.fillRect (12.0f, 30.0f, 22.0f, 3.0f);
    g.setColour (t.text);
    g.setFont (displayFont (*this, 18.0f));
    g.drawText (title, 44, 7, getWidth() - 100, 24, juce::Justification::left);
    if (note.isNotEmpty())
    {
        g.setColour (t.warn);
        g.setFont (displayFont (*this, 14.0f));
        g.drawText (note, juce::Rectangle<float> (r.getRight() - 120.0f, 8.0f, 106.0f, 20.0f), juce::Justification::centredRight);
    }
    else if (t.decor) drawChevrons (g, { r.getRight() - 52.0f, 12.0f, 40.0f, 12.0f }, 3, t.dim);
}

void Section::resized()
{
    for (size_t i = 0; i < cells.size(); ++i)
        if (cells[i] != nullptr)
            cells[i]->setBounds (10 + (int) (i % (size_t) cols) * cw, 36 + (int) (i / (size_t) cols) * ch, cw, ch);
}

//==============================================================================
// Panels
//==============================================================================
void Panel::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    g.fillAll (t.bg.withAlpha (0.86f));
    const auto c = card().toFloat();
    const auto path = chamfer (c, 22.0f);
    g.setColour (t.panel2);
    g.fillPath (path);
    g.setColour (t.value);
    g.strokePath (path, juce::PathStrokeType (1.5f));
    g.setColour (t.text);
    g.setFont (displayFont (*this, 28.0f));
    g.drawText (title, c.reduced (26.0f, 16.0f).removeFromTop (34.0f), juce::Justification::centredLeft);
    g.setColour (t.value);
    g.fillRect (c.getX() + 26.0f, c.getY() + 52.0f, 40.0f, 3.0f);
}

//==============================================================================
// Shared drawing helpers
//==============================================================================
namespace
{
    juce::Colour streamColour (const Theme& t, int k)
    {
        if (! t.decor || t.value.getSaturation() < 0.05f) return t.value;   // high contrast / monochrome
        const float h = t.value.getHue();
        return juce::Colour::fromHSV (std::fmod (h + 0.085f * (float) k, 1.0f), juce::jmin (0.85f, t.value.getSaturation()),
                                      t.light ? 0.62f : 0.98f, 1.0f);
    }
    float paramVal (ShoalsProcessor& p, const juce::String& id) { return p.getParam (id); }
    juce::String sId (int k, const char* f) { return "s" + juce::String (k + 1) + "_" + f; }
}

//==============================================================================
// XY pad
//==============================================================================
XYPad::XYPad (ShoalsProcessor& p)
    : proc (p), px (*p.apvts.getParameter ("padX")), py (*p.apvts.getParameter ("padY"))
{
    setTitle ("XY pad");
    setDescription (describe ("pad"));
    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

juce::Rectangle<float> XYPad::padArea() const { return getLocalBounds().toFloat().reduced (2.0f); }
static juce::Rectangle<float> dotArea (juce::Rectangle<float> a) { return a.reduced (9.0f); }

juce::String XYPad::valueText() const
{
    return "X " + juce::String (px.convertFrom0to1 (px.getValue()), 2) + ", Y " + juce::String (py.convertFrom0to1 (py.getValue()), 2)
         + ". " + proc.padReadout();
}

namespace
{
    struct PadValue : public juce::AccessibilityTextValueInterface
    {
        explicit PadValue (XYPad& p) : pad (p) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return pad.valueText(); }
        void setValueAsString (const juce::String&) override {}
        XYPad& pad;
    };
}

std::unique_ptr<juce::AccessibilityHandler> XYPad::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider,
        juce::AccessibilityActions(), juce::AccessibilityHandler::Interfaces { std::make_unique<PadValue> (*this) });
}

void XYPad::set (const juce::MouseEvent& e)
{
    const auto a = dotArea (padArea());
    const float x = juce::jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth());
    const float y = juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - a.getY()) / a.getHeight());
    px.setValueNotifyingHost (x);
    py.setValueNotifyingHost (y);
}

void XYPad::mouseDown (const juce::MouseEvent& e) { px.beginChangeGesture(); py.beginChangeGesture(); set (e); }
void XYPad::mouseDrag (const juce::MouseEvent& e) { set (e); }
void XYPad::mouseUp (const juce::MouseEvent&)    { px.endChangeGesture(); py.endChangeGesture(); }
void XYPad::mouseEnter (const juce::MouseEvent&)
{
    if (auto* c = findParentComponentOfClass<Content>()) c->showHint ("XY pad", describe ("pad"));
}
void XYPad::focusGained (FocusChangeType)
{
    repaint();
    if (auto* c = findParentComponentOfClass<Content>()) c->showHint ("XY pad", describe ("pad"));
}

void XYPad::nudge (float dx, float dy)
{
    px.beginChangeGesture(); py.beginChangeGesture();
    px.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, px.getValue() + dx));
    py.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, py.getValue() + dy));
    px.endChangeGesture(); py.endChangeGesture();
    if (auto* h = getAccessibilityHandler()) h->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
}

bool XYPad::keyPressed (const juce::KeyPress& k)
{
    const float s = k.getModifiers().isShiftDown() ? 0.01f : 0.05f;
    if (k.isKeyCode (juce::KeyPress::leftKey))  { nudge (-s, 0); return true; }
    if (k.isKeyCode (juce::KeyPress::rightKey)) { nudge (s, 0);  return true; }
    if (k.isKeyCode (juce::KeyPress::upKey))    { nudge (0, s);  return true; }
    if (k.isKeyCode (juce::KeyPress::downKey))  { nudge (0, -s); return true; }
    const auto ch = k.getTextCharacter();
    if (ch >= '1' && ch <= '4')
    {
        const int c = ch - '1';
        nudge ((c % 2 ? 1.0f : 0.0f) - px.getValue(), (c >= 2 ? 1.0f : 0.0f) - py.getValue());
        if (auto* ct = findParentComponentOfClass<Content>()) ct->announce ("Corner " + juce::String::charToString ((juce::juce_wchar) ('A' + c)) + ": " + proc.cornerNames[(size_t) c]);
        return true;
    }
    return false;
}

void XYPad::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto a = padArea();
    g.setColour (t.panel2);
    g.fillRect (a);
    g.setColour (t.line);
    for (int i = 1; i < 4; ++i)
    {
        g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) i / 4.0f), a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) i / 4.0f), a.getX(), a.getRight());
    }
    g.drawRect (a, 1.0f);

    // corners: A bottom left, B bottom right, C top left, D top right
    const auto w = proc.padWeights();
    g.setFont (bodyFont (*this, 11.5f));
    for (int c = 0; c < 4; ++c)
    {
        const bool right = c % 2 == 1, top = c >= 2;
        auto box = juce::Rectangle<float> (a.getWidth() * 0.5f - 6.0f, 30.0f)
                       .withPosition (right ? a.getCentreX() + 2.0f : a.getX() + 4.0f, top ? a.getY() + 3.0f : a.getBottom() - 33.0f);
        g.setColour (t.value.withAlpha (0.25f + 0.75f * w[(size_t) c]));
        g.setFont (displayFont (*this, 15.0f));
        const auto letter = juce::String::charToString ((juce::juce_wchar) ('A' + c));
        g.drawText (letter, box.removeFromTop (15.0f), right ? juce::Justification::topRight : juce::Justification::topLeft);
        g.setColour (t.dim);
        g.setFont (bodyFont (*this, 10.5f));
        g.drawFittedText (proc.cornerNames[(size_t) c], box.toNearestInt(), right ? juce::Justification::topRight : juce::Justification::topLeft, 1, 0.7f);
    }

    // the dot (eased toward the value), halo while moving, ring when offsets exist
    const juce::Point<float> target (px.getValue(), py.getValue());
    const auto* s = settingsOf (*this);
    shown = (s != nullptr && s->reducedMotion) ? target : shown + (target - shown) * 0.5f;
    const auto da = dotArea (a);
    const juce::Point<float> pt (da.getX() + shown.x * da.getWidth(), da.getBottom() - shown.y * da.getHeight());
    if (proc.padMoving())
    {
        g.setColour (t.mod.withAlpha (0.25f));
        g.fillEllipse (juce::Rectangle<float> (34.0f, 34.0f).withCentre (pt));
    }
    if (proc.padHasOffsets())
    {
        g.setColour (t.warn);
        g.drawEllipse (juce::Rectangle<float> (24.0f, 24.0f).withCentre (pt), 1.5f);
    }
    g.setColour (t.value);
    g.fillEllipse (juce::Rectangle<float> (13.0f, 13.0f).withCentre (pt));
    g.setColour (t.bg);
    g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (pt));
    if (hasKeyboardFocus (false)) focusRing (g, getLocalBounds().toFloat(), t);
}

//==============================================================================
// Map
//==============================================================================
MapView::MapView (ShoalsProcessor& p) : proc (p)
{
    setTitle ("Map");
    setDescription (describe ("map"));
    startTimerHz (30);
}

void MapView::timerCallback()
{
    const int hz = displayRate == 0 ? 30 : displayRate == 1 ? 8 : 0;
    if (hz == 0) { if (isTimerRunning()) { stopTimer(); repaint(); } return; }
    if (getTimerInterval() != 1000 / hz) startTimerHz (hz);

    // view window: every loop and the playhead, eased so it does not jump
    if (dragStream < 0 && proc.engine.hasSample.load())
    {
        const int n = (int) paramVal (proc, "streams");
        double lo = proc.engine.viewPlayhead.load(), hi = lo;
        for (int k = 0; k < n; ++k)
        {
            const auto& v = proc.engine.viewStreams[(size_t) k];
            lo = juce::jmin (lo, (double) v.loopStart.load());
            hi = juce::jmax (hi, (double) (v.loopStart.load() + v.loopLen.load()));
        }
        double len = juce::jmax (0.02, (hi - lo) * 1.25);
        double start = (lo + hi) * 0.5 - len * 0.5;
        viewStart += (start - viewStart) * 0.2;
        viewLen   += (len - viewLen) * 0.2;
    }
    repaint();
}

juce::Rectangle<float> MapView::laneArea (int k) const
{
    const float h = lanes.getHeight() / (float) shoals::kStreams;
    return { lanes.getX() + 20.0f, lanes.getY() + h * (float) k, lanes.getWidth() - 20.0f - 78.0f, h - 2.0f };
}
float  MapView::xFor (double frac) const { const auto a = laneArea (0); return a.getX() + (float) ((frac - viewStart) / viewLen) * a.getWidth(); }
double MapView::fracFor (float x) const  { const auto a = laneArea (0); return viewStart + (double) ((x - a.getX()) / a.getWidth()) * viewLen; }

int MapView::hit (juce::Point<float> pt, int& part) const
{
    const int n = (int) paramVal (const_cast<ShoalsProcessor&> (proc), "streams");
    for (int k = 0; k < n; ++k)
    {
        const auto lane = laneArea (k);
        if (pt.y < lane.getY() || pt.y > lane.getBottom()) continue;
        const auto& v = proc.engine.viewStreams[(size_t) k];
        const float x0 = xFor (v.loopStart.load()), x1 = xFor (v.loopStart.load() + v.loopLen.load());
        if (std::abs (pt.x - x0) < 6.0f) { part = -1; return k; }
        if (std::abs (pt.x - x1) < 6.0f) { part = 1; return k; }
        if (pt.x > x0 && pt.x < x1) { part = 0; return k; }
    }
    return -1;
}

void MapView::mouseEnter (const juce::MouseEvent&)
{
    if (auto* c = findParentComponentOfClass<Content>()) c->showHint ("Map", describe ("map"));
}

void MapView::mouseMove (const juce::MouseEvent& e)
{
    int part = 0;
    const int k = hit (e.position, part);
    setMouseCursor (k < 0 ? juce::MouseCursor::NormalCursor
                          : part == 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
}

void MapView::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isAltDown())
    {
        displayRate = (displayRate + 1) % 3;
        if (displayRate < 2 && ! isTimerRunning()) startTimerHz (30);
        if (auto* c = findParentComponentOfClass<Content>())
            c->announce (juce::String ("Display: ") + (displayRate == 0 ? "Full" : displayRate == 1 ? "Eco" : "Off"));
        repaint();
        return;
    }
    dragStream = hit (e.position, dragPart);
    if (dragStream < 0) return;
    proc.pushLoopUndo();
    dragStartX = e.position.x;
    startOffset = paramVal (proc, sId (dragStream, "offset"));
    startWidth  = paramVal (proc, sId (dragStream, "width"));
    if (auto* prm = proc.apvts.getParameter (sId (dragStream, dragPart == 0 ? "offset" : "width"))) prm->beginChangeGesture();
}

void MapView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStream < 0) return;
    const float secs = proc.engine.viewSampleSeconds.load();
    const double dFrac = fracFor (e.position.x) - fracFor (dragStartX);
    if (dragPart == 0)
    {
        // the loop lands where it is dropped, whatever Distance +/- does
        const float dpm = paramVal (proc, "distPM");
        const float scale = juce::jmax (0.05f, dpm < 0.0f ? 1.0f + dpm : 1.0f + 3.0f * dpm);
        if (auto* prm = proc.apvts.getParameter (sId (dragStream, "offset")))
            prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (-60.0f, 60.0f, startOffset + (float) (dFrac * secs) / scale)));
    }
    else
    {
        const auto& v = proc.engine.viewStreams[(size_t) dragStream];
        const double startLen = juce::jmax (1.0e-6, (double) v.loopLen.load());
        const double newLen = juce::jmax (1.0e-6, startLen + (dragPart > 0 ? dFrac : -dFrac) * 2.0);
        if (auto* prm = proc.apvts.getParameter (sId (dragStream, "width")))
            prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (0.005f, 60.0f, startWidth * (float) (newLen / startLen))));
        dragStartX = e.position.x;
        startWidth = paramVal (proc, sId (dragStream, "width"));
    }
}

void MapView::mouseUp (const juce::MouseEvent&)
{
    if (dragStream >= 0)
        if (auto* prm = proc.apvts.getParameter (sId (dragStream, dragPart == 0 ? "offset" : "width"))) prm->endChangeGesture();
    dragStream = -1;
}

void MapView::mouseDoubleClick (const juce::MouseEvent& e)
{
    int part = 0;
    const int k = hit (e.position, part);
    if (k < 0) return;
    proc.pushLoopUndo();
    proc.setParam (sId (k, "offset"), 0.0f);
    proc.setParam (sId (k, "width"), 1.0f);
    dragStream = -1;
}

void MapView::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat();
    g.setColour (t.panel);
    g.fillPath (chamfer (r, 14.0f));
    g.setColour (t.line);
    g.strokePath (chamfer (r.reduced (0.5f), 14.0f), juce::PathStrokeType (1.0f));
    r = r.reduced (10.0f, 8.0f);

    const auto& peaks = proc.peaks;
    const bool has = proc.engine.hasSample.load() && ! peaks.empty();
    const int nBins = (int) peaks.size() / 2;

    // overview strip: the whole sample, the part shown below
    auto strip = r.removeFromTop (34.0f);
    g.setColour (t.panel2);
    g.fillRect (strip);
    if (! has)
    {
        g.setColour (t.dim);
        g.setFont (bodyFont (*this, 14.0f));
        g.drawText ("Drop a sample here, on the Space view, or use LOAD SAMPLE", strip, juce::Justification::centred);
    }
    else
    {
        g.setColour (t.dim.withAlpha (0.8f));
        for (int x = 0; x < (int) strip.getWidth(); ++x)
        {
            const int b = juce::jlimit (0, nBins - 1, (int) ((float) x / strip.getWidth() * (float) nBins));
            const float lo = peaks[(size_t) b * 2], hi = peaks[(size_t) b * 2 + 1];
            g.drawVerticalLine ((int) strip.getX() + x, strip.getCentreY() - hi * strip.getHeight() * 0.48f,
                                strip.getCentreY() - lo * strip.getHeight() * 0.48f + 1.0f);
        }
        const float vx0 = strip.getX() + (float) juce::jlimit (0.0, 1.0, viewStart) * strip.getWidth();
        const float vx1 = strip.getX() + (float) juce::jlimit (0.0, 1.0, viewStart + viewLen) * strip.getWidth();
        g.setColour (t.value.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float> (vx0, strip.getY(), juce::jmax (2.0f, vx1 - vx0), strip.getHeight()));
        g.setColour (t.value);
        g.drawRect (juce::Rectangle<float> (vx0, strip.getY(), juce::jmax (2.0f, vx1 - vx0), strip.getHeight()), 1.0f);
        g.setColour (t.text);
        const float phx = strip.getX() + proc.engine.viewPlayhead.load() * strip.getWidth();
        g.fillRect (phx - 1.0f, strip.getY(), 2.0f, strip.getHeight());
    }

    // status line
    auto status = r.removeFromTop (22.0f);
    g.setFont (bodyFont (*this, 12.5f));
    g.setColour (t.dim);
    if (has)
    {
        const bool frozen = paramVal (proc, "freeze") > 0.5f || paramVal (proc, "freezeAll") > 0.5f;
        const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
        juce::String s;
        s << proc.sampleName << dot << juce::String (proc.sampleSeconds, 1) << " s" << dot << "playhead "
          << (frozen ? juce::String ("frozen") : juce::String (proc.engine.viewSpeedX.load(), 2) + " x")
          << dot << "scan " << juce::String (proc.engine.viewScanMin.load(), 2) << " .. " << juce::String (proc.engine.viewScanMax.load(), 2) << " x"
          << dot << "distance " << juce::String (paramVal (proc, "distance"), 2) << " s";
        const float fit = proc.engine.viewFit.load();
        if (fit < 0.99f) s << dot << "fitted " << juce::String (fit, 2) << " x";
        g.drawText (s, status, juce::Justification::centredLeft);
    }
    if (displayRate > 0)
    {
        g.setColour (t.warn);
        g.drawText (displayRate == 1 ? "DISPLAY ECO" : "DISPLAY OFF", status, juce::Justification::centredRight);
    }

    lanes = r;
    if (displayRate == 2 || ! has) return;

    const int n = (int) paramVal (proc, "streams");
    const double w = juce::jmax (1.0e-6, viewLen);
    for (int k = 0; k < shoals::kStreams; ++k)
    {
        const auto lane = laneArea (k);
        const bool on = k < n;
        const auto col = streamColour (t, k);
        const bool heard = proc.streamAudible (k);
        g.setColour (! on ? t.dim.withAlpha (0.5f) : heard ? t.text : t.warn);
        g.setFont (displayFont (*this, 14.0f));
        g.drawText (on && ! heard ? juce::String ("M") : juce::String (k + 1),
                    juce::Rectangle<float> (lanes.getX(), lane.getY(), 18.0f, lane.getHeight()), juce::Justification::centred);
        g.setColour (t.panel2);
        g.fillRect (lane);
        if (! on) continue;

        // the sample around the loops
        g.setColour (t.dim.withAlpha (0.45f));
        for (int x = 0; x < (int) lane.getWidth(); x += 2)
        {
            double f = viewStart + (double) x / lane.getWidth() * w;
            if (f < 0.0 || f >= 1.0) continue;
            const int b = juce::jlimit (0, nBins - 1, (int) (f * nBins));
            const float hi = peaks[(size_t) b * 2 + 1], lo = peaks[(size_t) b * 2];
            g.drawVerticalLine ((int) lane.getX() + x, lane.getCentreY() - hi * lane.getHeight() * 0.45f,
                                lane.getCentreY() - lo * lane.getHeight() * 0.45f + 1.0f);
        }

        const auto& v = proc.engine.viewStreams[(size_t) k];
        const float x0 = xFor (v.loopStart.load()), x1 = xFor (v.loopStart.load() + v.loopLen.load());
        auto box = juce::Rectangle<float> (x0, lane.getY() + 1.0f, juce::jmax (3.0f, x1 - x0), lane.getHeight() - 2.0f)
                       .getIntersection (lane);
        const float lvl = juce::jlimit (0.0f, 1.0f, v.level.load());
        g.setColour (col.withAlpha (0.10f + 0.25f * lvl));
        g.fillRect (box);
        g.setColour (col);
        g.drawRect (box, dragStream == k ? 2.0f : 1.0f);

        // grains as they start (small ticks), the reading point (dot)
        g.setColour (col.withAlpha (0.8f));
        for (int i = 0; i < shoals::kMaxGrains; ++i)
            if (proc.engine.viewGrainStream[(size_t) i].load() == k)
            {
                const float gx = xFor (proc.engine.viewGrainPos[(size_t) i].load());
                if (gx >= lane.getX() && gx <= lane.getRight())
                    g.drawVerticalLine ((int) gx, lane.getBottom() - 6.0f, lane.getBottom() - 1.0f);
            }
        double rp = v.read.load();
        // a wrapped reading point is drawn inside its box
        const double ls = v.loopStart.load(), ll = v.loopLen.load();
        while (rp < ls) rp += 1.0;
        while (rp > ls + ll + 1.0e-9 && rp - 1.0 >= ls) rp -= 1.0;
        const float rx = xFor (rp);
        if (rx >= lane.getX() && rx <= lane.getRight())
        {
            g.setColour (t.text);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ rx, lane.getCentreY() }));
        }

        // read-out column: scan speed and direction, loop width
        const float sc = v.scan.load();
        auto ro = juce::Rectangle<float> (lane.getRight() + 4.0f, lane.getY(), 74.0f, lane.getHeight());
        g.setColour (t.dim);
        g.setFont (bodyFont (*this, 11.0f));
        const auto arrow = juce::String::fromUTF8 (std::abs (sc) < 0.005f ? "\xc2\xb7" : sc > 0 ? "\xe2\x86\x92" : "\xe2\x86\x90");
        g.drawText (juce::String (std::abs (sc), 2) + "x " + arrow, ro.removeFromTop (ro.getHeight() * 0.5f), juce::Justification::centredLeft);
        const float ws = v.widthSec.load();
        g.drawText (ws < 1.0f ? juce::String (juce::roundToInt (ws * 1000.0f)) + " ms" : juce::String (ws, 2) + " s", ro, juce::Justification::centredLeft);
    }

    // playhead across the lanes
    const float phx = xFor (proc.engine.viewPlayhead.load());
    const auto all = laneArea (0).getUnion (laneArea (shoals::kStreams - 1));
    if (phx >= all.getX() && phx <= all.getRight())
    {
        g.setColour (t.text.withAlpha (0.6f));
        g.drawVerticalLine ((int) phx, all.getY(), all.getBottom());
    }
}

//==============================================================================
// Space view
//==============================================================================
SpaceView::SpaceView (ShoalsProcessor& p) : proc (p)
{
    setTitle ("Space");
    setDescription (describe ("space"));
    startTimerHz (15);
}

bool SpaceView::roomMode() const
{
    const int o = (int) std::lround (const_cast<ShoalsProcessor&> (proc).getParam ("output"));
    return o != 0 && o != shoals::kStemsChoice;
}

void SpaceView::mouseEnter (const juce::MouseEvent&)
{
    if (auto* c = findParentComponentOfClass<Content>())
        c->showHint ("Space", describe ("space") + (roomMode() ? "  With Place by: Each stream, drag the numbers." : ""));
}

juce::Rectangle<float> SpaceView::circleArea() const
{
    auto r = getLocalBounds().toFloat().reduced (14.0f);
    r.removeFromTop (30.0f);
    const float s = juce::jmin (r.getWidth(), r.getHeight() - 20.0f);
    return juce::Rectangle<float> (s, s).withCentre ({ r.getCentreX(), r.getY() + s * 0.5f });
}

juce::Point<float> SpaceView::pointFor (float az, float el) const
{
    const auto c = circleArea();
    const float rad = c.getWidth() * 0.5f * (1.0f - 0.55f * std::abs (el) / 90.0f);
    const float a = juce::degreesToRadians (az);
    return { c.getCentreX() + rad * std::sin (a), c.getCentreY() - rad * std::cos (a) };
}

int SpaceView::streamAt (juce::Point<float> pt) const
{
    if (! roomMode() || (int) std::lround (const_cast<ShoalsProcessor&> (proc).getParam ("placeBy")) != shoals::PlaceEachStream) return -1;
    const int n = (int) const_cast<ShoalsProcessor&> (proc).getParam ("streams");
    for (int k = 0; k < n; ++k)
    {
        const float az = const_cast<ShoalsProcessor&> (proc).getParam (sId (k, "az"));
        const float el = const_cast<ShoalsProcessor&> (proc).getParam (sId (k, "el"));
        if (pointFor (az, el).getDistanceFrom (pt) < 12.0f) return k;
    }
    return -1;
}

void SpaceView::setStreamAz (int k, juce::Point<float> pt)
{
    const auto c = circleArea().getCentre();
    const float az = juce::radiansToDegrees (std::atan2 (pt.x - c.x, c.y - pt.y));
    if (auto* prm = proc.apvts.getParameter (sId (k, "az"))) prm->setValueNotifyingHost (prm->convertTo0to1 (az));
}

void SpaceView::mouseDown (const juce::MouseEvent& e)
{
    dragStream = streamAt (e.position);
    if (dragStream >= 0)
        if (auto* prm = proc.apvts.getParameter (sId (dragStream, "az"))) prm->beginChangeGesture();
}
void SpaceView::mouseDrag (const juce::MouseEvent& e) { if (dragStream >= 0) setStreamAz (dragStream, e.position); }
void SpaceView::mouseUp (const juce::MouseEvent&)
{
    if (dragStream >= 0)
        if (auto* prm = proc.apvts.getParameter (sId (dragStream, "az"))) prm->endChangeGesture();
    dragStream = -1;
}

void SpaceView::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat();
    g.setColour (t.panel);
    g.fillPath (chamfer (r, 14.0f));
    g.setColour (t.line);
    g.strokePath (chamfer (r.reduced (0.5f), 14.0f), juce::PathStrokeType (1.0f));
    r = r.reduced (12.0f, 8.0f);
    auto head = r.removeFromTop (22.0f);
    g.setColour (t.text);
    g.setFont (displayFont (*this, 16.0f));
    g.drawText ("SPACE", head, juce::Justification::centredLeft);
    g.setColour (t.dim);
    g.setFont (bodyFont (*this, 10.5f));
    g.drawText (roomMode() ? juce::String (shoals::outputNames()[(int) std::lround (proc.getParam ("output"))])
                           : juce::String::fromUTF8 ("pan \xc2\xb7 level \xc2\xb7 line = motion, band = after Couple"),
                head.withTrimmedLeft (58.0f), juce::Justification::centredRight);
    if (! proc.engine.hasSample.load())
    {
        g.setColour (t.dim);
        g.setFont (bodyFont (*this, 13.0f));
        g.drawText ("drop samples here", r.removeFromTop (20.0f), juce::Justification::centred);
    }
    if (roomMode()) paintRoom (g, r); else paintLanes (g, r);
}

void SpaceView::paintLanes (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& t = themeOf (*this);
    const int n = (int) proc.getParam ("streams");
    const float h = r.getHeight() / (float) shoals::kStreams;
    for (int k = 0; k < shoals::kStreams; ++k)
    {
        auto lane = juce::Rectangle<float> (r.getX(), r.getY() + h * (float) k, r.getWidth(), h - 3.0f);
        const bool on = k < n;
        g.setColour (on ? t.text : t.dim.withAlpha (0.5f));
        g.setFont (displayFont (*this, 13.0f));
        g.drawText (juce::String (k + 1), lane.removeFromLeft (14.0f), juce::Justification::centred);
        g.setColour (t.panel2);
        g.fillRect (lane);
        g.setColour (t.line);
        g.drawVerticalLine ((int) lane.getCentreX(), lane.getY(), lane.getBottom());
        if (! on) continue;
        const auto& v = proc.engine.viewStreams[(size_t) k];
        const auto col = heard ? streamColour (t, k) : t.dim;
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (lane.toNearestInt());
        const float pan = std::sin (juce::degreesToRadians (v.az.load()));
        const float x = lane.getCentreX() + pan * lane.getWidth() * 0.45f;
        const float lvl = juce::jlimit (0.0f, 1.0f, v.level.load());
        // level: a filled hill at the pan position
        juce::Path hill;
        const float hw = lane.getWidth() * 0.16f, top = lane.getBottom() - lvl * (lane.getHeight() - 4.0f);
        hill.startNewSubPath (x - hw, lane.getBottom());
        hill.quadraticTo (x, top - (lane.getBottom() - top) * 0.6f, x + hw, lane.getBottom());
        hill.closeSubPath();
        g.setColour (col.withAlpha (0.55f));
        g.fillPath (hill);
        // motion: a line; band: what Couple and Rest leave
        g.setColour (t.text.withAlpha (0.8f));
        g.drawHorizontalLine ((int) (lane.getBottom() - v.motion.load() * (lane.getHeight() - 4.0f)), lane.getX() + 2.0f, lane.getX() + 26.0f);
        g.setColour (col);
        g.fillRect (juce::Rectangle<float> (lane.getRight() - 6.0f, lane.getBottom() - v.band.load() * lane.getHeight(), 4.0f, v.band.load() * lane.getHeight()));
    }
}

void SpaceView::paintRoom (juce::Graphics& g, juce::Rectangle<float>)
{
    const auto& t = themeOf (*this);
    const auto c = circleArea();
    g.setColour (t.panel2);
    g.fillEllipse (c);
    g.setColour (t.line);
    g.drawEllipse (c, 1.0f);
    g.drawEllipse (c.reduced (c.getWidth() * 0.275f * 0.5f), 0.5f);
    g.setColour (t.value);
    const auto front = pointFor (0.0f, 0.0f);
    g.fillRect (juce::Rectangle<float> (14.0f, 3.0f).withCentre (front.translated (0.0f, -6.0f)));
    g.setColour (t.dim);
    g.setFont (bodyFont (*this, 10.0f));
    g.drawText ("front", juce::Rectangle<float> (60.0f, 12.0f).withCentre (front.translated (0.0f, -15.0f)), juce::Justification::centred);

    // grains where they are heard: filled above ear level, hollow below
    for (int i = 0; i < shoals::kMaxGrains; ++i)
    {
        const int k = proc.engine.viewGrainStream[(size_t) i].load();
        if (k < 0) continue;
        const float el = proc.engine.viewGrainEl[(size_t) i].load();
        const auto pt = pointFor (proc.engine.viewGrainAz[(size_t) i].load(), el);
        g.setColour (streamColour (t, k).withAlpha (0.75f));
        auto dot = juce::Rectangle<float> (5.0f, 5.0f).withCentre (pt);
        if (el >= -1.0f) g.fillEllipse (dot); else g.drawEllipse (dot, 1.0f);
    }

    // stream handles (draggable with Place by: Each stream)
    const bool each = (int) std::lround (proc.getParam ("placeBy")) == shoals::PlaceEachStream;
    const int n = (int) proc.getParam ("streams");
    for (int k = 0; k < n; ++k)
    {
        const float az = each ? proc.getParam (sId (k, "az")) : proc.engine.viewStreams[(size_t) k].az.load();
        const float el = each ? proc.getParam (sId (k, "el")) : proc.engine.viewStreams[(size_t) k].el.load();
        const auto pt = pointFor (az, el);
        auto b = juce::Rectangle<float> (18.0f, 18.0f).withCentre (pt);
        g.setColour (each ? streamColour (t, k) : t.panel);
        g.fillEllipse (b);
        g.setColour (each ? t.bg : streamColour (t, k));
        if (! each) g.drawEllipse (b, 1.0f);
        g.setFont (displayFont (*this, 12.0f));
        g.drawText (juce::String (k + 1), b, juce::Justification::centred);
    }

    // setup note: the track's channel count
    const int need = proc.engine.viewOutChannels.load(), have = proc.engine.viewTrackChannels.load();
    auto note = getLocalBounds().toFloat().reduced (12.0f).removeFromBottom (18.0f);
    g.setFont (bodyFont (*this, 11.0f));
    g.setColour (have < need ? t.warn : t.dim);
    g.drawText (have < need ? "Set the track to " + juce::String (need) + " channels (now " + juce::String (have) + ")"
                            : juce::String (need) + " channels", note, juce::Justification::centred);
}

//==============================================================================
// Shape view
//==============================================================================
void ShapeView::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat();
    g.setColour (t.panel2);
    g.fillRect (r);
    g.setColour (t.line);
    g.drawRect (r, 1.0f);
    r = r.reduced (8.0f, 6.0f);
    auto title = r.removeFromTop (18.0f);
    const float all = proc.getParam ("shape");
    auto draw = [&] (float shape, juce::Colour col, float thick)
    {
        juce::Path p;
        for (int i = 0; i <= 64; ++i)
        {
            const float x = (float) i / 64.0f;
            const auto pt = juce::Point<float> (r.getX() + x * r.getWidth(), r.getBottom() - shoals::windowShape (x, shape) * r.getHeight());
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (thick));
    };
    g.setFont (bodyFont (*this, 11.5f));
    if (stream < 0)
    {
        const int n = (int) proc.getParam ("streams");
        for (int k = 0; k < n; ++k)
            draw (juce::jlimit (0.0f, 1.0f, proc.getParam (sId (k, "shape")) + all), streamColour (t, k).withAlpha (0.7f), 1.5f);
        g.setColour (t.dim);
        g.drawText ("grain windows of the active streams", title, juce::Justification::centredLeft);
    }
    else
    {
        const float s = juce::jlimit (0.0f, 1.0f, proc.getParam (sId (stream, "shape")) + all);
        draw (s, streamColour (t, stream), 2.0f);
        g.setColour (t.dim);
        g.drawText ("window: " + shoals::shapeName (s) + "  (" + juce::String (s, 2) + ")", title, juce::Justification::centredLeft);
    }
}

//==============================================================================
// Per stream bars
//==============================================================================
namespace { const char* rowFields[] = { "tone", "vol", "dens", "scan" }; const char* rowNames[] = { "Tone", "Volume", "Density", "Speed" }; }

BarEditor::BarEditor (ShoalsProcessor& p) : proc (p)
{
    setTitle ("Per stream bars");
    setDescription (describe ("bars"));
    setWantsKeyboardFocus (true);
    startTimerHz (15);
}

juce::String BarEditor::paramFor (int k) const { return sId (k, rowFields[row]); }

juce::String BarEditor::readout() const
{
    const int k = hover >= 0 ? hover : selected;
    if (auto* prm = proc.apvts.getParameter (paramFor (k)))
        return "Stream " + juce::String (k + 1) + juce::String::fromUTF8 ("  \xc2\xb7  ") + rowNames[row] + " " + prm->getCurrentValueAsText();
    return {};
}

namespace
{
    struct BarsValue : public juce::AccessibilityTextValueInterface
    {
        explicit BarsValue (BarEditor& b) : bars (b) {}
        bool isReadOnly() const override { return true; }
        juce::String getCurrentValueAsString() const override { return bars.readout(); }
        void setValueAsString (const juce::String&) override {}
        BarEditor& bars;
    };
}

std::unique_ptr<juce::AccessibilityHandler> BarEditor::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider,
        juce::AccessibilityActions(), juce::AccessibilityHandler::Interfaces { std::make_unique<BarsValue> (*this) });
}

void BarEditor::mouseEnter (const juce::MouseEvent&)
{
    if (auto* c = findParentComponentOfClass<Content>()) c->showHint ("Per stream", describe ("bars"));
}
void BarEditor::focusGained (FocusChangeType)
{
    repaint();
    if (auto* c = findParentComponentOfClass<Content>()) c->showHint ("Per stream", describe ("bars"));
}

void BarEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto a = barsArea();
    hover = juce::jlimit (0, shoals::kStreams - 1, (int) ((e.position.x - a.getX()) / a.getWidth() * shoals::kStreams));
}

void BarEditor::drawAt (juce::Point<float> pt)
{
    const auto a = barsArea();
    const int k = juce::jlimit (0, shoals::kStreams - 1, (int) ((pt.x - a.getX()) / a.getWidth() * shoals::kStreams));
    const float v = juce::jlimit (0.0f, 1.0f, 1.0f - (pt.y - a.getY()) / a.getHeight());
    if (auto* prm = proc.apvts.getParameter (paramFor (k)))
    {
        if (touched.insert (k).second) prm->beginChangeGesture();
        prm->setValueNotifyingHost (v);
    }
    selected = hover = k;
}

void BarEditor::mouseDown (const juce::MouseEvent& e) { touched.clear(); drawAt (e.position); }
void BarEditor::mouseDrag (const juce::MouseEvent& e) { drawAt (e.position); }
void BarEditor::mouseUp (const juce::MouseEvent&)
{
    for (int k : touched) if (auto* prm = proc.apvts.getParameter (paramFor (k))) prm->endChangeGesture();
    touched.clear();
}

bool BarEditor::keyPressed (const juce::KeyPress& key)
{
    const float step = key.getModifiers().isShiftDown() ? 0.005f : 0.025f;
    auto nudge = [this] (float d, bool absolute)
    {
        if (auto* prm = proc.apvts.getParameter (paramFor (selected)))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (absolute ? d : juce::jlimit (0.0f, 1.0f, prm->getValue() + d));
            prm->endChangeGesture();
        }
        if (auto* h = getAccessibilityHandler()) h->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    };
    if (key.isKeyCode (juce::KeyPress::leftKey))  { selected = juce::jmax (0, selected - 1); hover = -1; if (auto* c = findParentComponentOfClass<Content>()) c->announce (readout()); return true; }
    if (key.isKeyCode (juce::KeyPress::rightKey)) { selected = juce::jmin (shoals::kStreams - 1, selected + 1); hover = -1; if (auto* c = findParentComponentOfClass<Content>()) c->announce (readout()); return true; }
    if (key.isKeyCode (juce::KeyPress::upKey))    { nudge (step, false); return true; }
    if (key.isKeyCode (juce::KeyPress::downKey))  { nudge (-step, false); return true; }
    if (key.isKeyCode (juce::KeyPress::deleteKey) || key.isKeyCode (juce::KeyPress::backspaceKey))
    {
        if (auto* prm = proc.apvts.getParameter (paramFor (selected))) nudge (prm->getDefaultValue(), true);
        return true;
    }
    const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    if (ch == 'm' || ch == 's')
    {
        const auto id = sId (selected, ch == 'm' ? "mute" : "solo");
        const bool on = proc.getParam (id) < 0.5f;
        proc.setParam (id, on ? 1.0f : 0.0f);
        if (auto* c = findParentComponentOfClass<Content>())
            c->announce ("Stream " + juce::String (selected + 1) + (ch == 'm' ? " mute " : " solo ") + (on ? "on" : "off"));
        return true;
    }
    return false;
}

void BarEditor::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    g.setColour (t.panel2);
    g.fillRect (getLocalBounds());
    const auto a = barsArea();
    const int n = (int) proc.getParam ("streams");
    const float bw = a.getWidth() / (float) shoals::kStreams;
    auto* prm0 = proc.apvts.getParameter (paramFor (0));
    const bool bipolar = prm0 != nullptr && prm0->getNormalisableRange().start < 0.0f;
    const float zero = bipolar && prm0 ? prm0->convertTo0to1 (0.0f) : 0.0f;
    const float zy = a.getBottom() - zero * a.getHeight();
    g.setColour (t.line);
    g.drawHorizontalLine ((int) zy, a.getX(), a.getRight());
    for (int k = 0; k < shoals::kStreams; ++k)
    {
        auto* prm = proc.apvts.getParameter (paramFor (k));
        if (prm == nullptr) continue;
        const float v = prm->getValue();
        const float y = a.getBottom() - v * a.getHeight();
        auto bar = juce::Rectangle<float> (a.getX() + bw * (float) k + 4.0f, juce::jmin (y, zy), bw - 8.0f, std::abs (zy - y) + 1.0f);
        const auto col = streamColour (t, k);
        const bool heard = proc.streamAudible (k);
        g.setColour (k < n ? (heard ? col.withAlpha (k == selected || k == hover ? 0.95f : 0.65f) : t.dim.withAlpha (0.45f))
                           : t.dim.withAlpha (0.3f));
        g.fillRect (bar);
        g.setColour (t.dim);
        g.setFont (displayFont (*this, 13.0f));
        g.drawText (juce::String (k + 1), juce::Rectangle<float> (a.getX() + bw * (float) k, a.getBottom() - 16.0f, bw, 16.0f), juce::Justification::centred);
        if (k == selected && hasKeyboardFocus (false))
        {
            g.setColour (t.focus);
            g.drawRect (juce::Rectangle<float> (a.getX() + bw * (float) k + 1.0f, a.getY(), bw - 2.0f, a.getHeight()), 2.0f);
        }
    }
}

//==============================================================================
// LFO trace
//==============================================================================
void LfoTrace::timerCallback()
{
    hist[(size_t) head] = proc.engine.viewLfo[(size_t) k].load();
    head = (head + 1) % (int) hist.size();
    repaint();
}

void LfoTrace::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (t.panel2);
    g.fillRect (r);
    g.setColour (t.line);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    const float last = hist[(size_t) ((head + (int) hist.size() - 1) % (int) hist.size())];
    if (last < -1.5f)
    {
        g.setColour (t.dim);
        g.setFont (bodyFont (*this, 12.0f));
        g.drawText ("off", r, juce::Justification::centred);
        return;
    }
    juce::Path p;
    bool started = false;
    for (int i = 0; i < (int) hist.size(); ++i)
    {
        const float v = hist[(size_t) ((head + i) % (int) hist.size())];
        if (v < -1.5f) { started = false; continue; }
        const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) (hist.size() - 1), r.getCentreY() - v * r.getHeight() * 0.45f);
        if (! started) { p.startNewSubPath (pt); started = true; } else p.lineTo (pt);
    }
    g.setColour (t.mod);
    g.strokePath (p, juce::PathStrokeType (1.5f));
}

//==============================================================================
// Banks
//==============================================================================
BanksPage::BanksPage (ShoalsProcessor& p) : proc (p)
{
    setTitle ("Banks");
    setFocusContainerType (FocusContainerType::focusContainer);
    for (auto* l : { &bankList, &cellList })
    {
        l->setRowHeight (24);
        l->setWantsKeyboardFocus (true);
        l->setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (*l);
    }
    bankList.setTitle ("Banks");
    cellList.setTitle ("Sounds in this bank");

    auto setup = [this] (juce::TextButton& b, const juce::String& desc, std::function<void()> fn)
    {
        b.setTitle (b.getButtonText());
        b.setDescription (desc);
        b.setWantsKeyboardFocus (true);
        b.onClick = fn;
        addAndMakeVisible (b);
    };
    setup (userBtn, "Show your own sounds (User banks and Kept).", [this] { showingUser = true; bank = juce::jlimit (0, juce::jmax (0, bankCount() - 1), lastUserBank); refresh(); });
    setup (factoryBtn, "Show the factory sounds (read-only).", [this] { showingUser = false; bank = 0; refresh(); });
    setup (applyBtn, "Play the chosen sound. Double-click or Enter on a sound does the same.", [this] { apply(); });
    setup (saveBtn, "Put the sound you hear into the chosen User cell (asks before replacing). With no cell chosen, makes a new one.", [this]
    {
        auto& lib = proc.library;
        if (! showingUser || bank >= (int) lib.banks.size()) { say ("Choose a User bank first."); return; }
        const int row = cellList.getSelectedRow();
        auto& cells = lib.banks[(size_t) bank].cells;
        if (row < 0 || row >= (int) cells.size())
        {
            lib.saveNew (bank, proc.captureSound(), proc.currentName);
            say ("Saved as a new cell."); refresh(); return;
        }
        if (! confirm (saveBtn, "replace " + cells[(size_t) row].name)) return;
        lib.remember ("Save");
        cells[(size_t) row].sound = proc.captureSound();
        lib.save();
        say ("Saved into " + cells[(size_t) row].name + ".");
        refresh();
    });
    setup (saveNewBtn, "Always makes a new cell with the sound you hear, named after the sound it came from.", [this]
    {
        const int target = showingUser && bank < (int) proc.library.banks.size() ? bank : lastUserBank;
        const auto [b, c] = proc.library.saveNew (target, proc.captureSound(), proc.currentName);
        if (b >= 0)
        {
            proc.currentName = proc.library.banks[(size_t) b].cells[(size_t) c].name;
            say ("Saved " + proc.currentName + " in " + proc.library.banks[(size_t) b].name + ".");
            showingUser = true; bank = b; lastUserBank = b;
            refresh();
            cellList.selectRow (c);
        }
        else say (proc.library.message);
    });
    setup (nameBtn, "Rename the chosen User cell.", [this]
    {
        auto& lib = proc.library;
        const int row = cellList.getSelectedRow();
        if (! showingUser || bank >= (int) lib.banks.size() || row < 0 || row >= (int) lib.banks[(size_t) bank].cells.size()) { say ("Choose a User cell first."); return; }
        auto* w = new juce::AlertWindow ("Name", "New name for this sound:", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", lib.banks[(size_t) bank].cells[(size_t) row].name);
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<BanksPage> safe (this);
        const int b = bank;
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, b, row] (int r)
        {
            if (safe == nullptr || r != 1) return;
            auto& l = safe->proc.library;
            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isEmpty() || b >= (int) l.banks.size() || row >= (int) l.banks[(size_t) b].cells.size()) return;
            l.remember ("Name");
            l.banks[(size_t) b].cells[(size_t) row].name = name;
            l.save();
            safe->refresh();
        }), true);
    });
    setup (resetBtn, "Empties the User bank you see (asks first).", [this]
    {
        auto& lib = proc.library;
        if (! showingUser || bank >= (int) lib.banks.size()) { say ("Choose a User bank first."); return; }
        if (! confirm (resetBtn, "empty " + lib.banks[(size_t) bank].name)) return;
        lib.remember ("Reset");
        lib.banks[(size_t) bank].cells.clear();
        lib.save(); say ("Bank emptied."); refresh();
    });
    setup (copyBtn, "Copies the chosen cell, factory cells too.", [this]
    {
        if (auto* c = chosenCell()) { clipboard = *c; say ("Copied " + c->name + "."); refresh(); }
    });
    setup (pasteBtn, "Puts the copy into the chosen cell of the User bank you see (asks before replacing), or into a new cell.", [this]
    {
        auto& lib = proc.library;
        if (! clipboard || ! showingUser || bank >= (int) lib.banks.size()) { say ("Copy a cell, then show a User bank."); return; }
        auto& cells = lib.banks[(size_t) bank].cells;
        const int row = cellList.getSelectedRow();
        if (row >= 0 && row < (int) cells.size())
        {
            if (! confirm (pasteBtn, "replace " + cells[(size_t) row].name)) return;
            lib.remember ("Paste");
            cells[(size_t) row] = *clipboard;
        }
        else
        {
            if ((int) cells.size() >= shoals::kCellsPerBank) { say ("This bank is full."); return; }
            lib.remember ("Paste");
            cells.push_back (*clipboard);
        }
        lib.save(); say ("Pasted."); refresh();
    });
    setup (deleteBtn, "Removes the chosen User cell (asks first).", [this]
    {
        auto& lib = proc.library;
        const int row = cellList.getSelectedRow();
        std::vector<shoals::Cell>* cells = nullptr;
        if (showingUser && bank < (int) lib.banks.size()) cells = &lib.banks[(size_t) bank].cells;
        else if (showingUser) cells = &lib.kept;
        if (cells == nullptr || row < 0 || row >= (int) cells->size()) { say ("Choose a User cell first."); return; }
        if (! confirm (deleteBtn, "delete " + (*cells)[(size_t) row].name)) return;
        lib.remember ("Delete");
        cells->erase (cells->begin() + row);
        lib.save(); say ("Deleted."); refresh();
    });
    setup (undoBtn, "Takes back the last Banks edit.", [this]
    {
        if (proc.library.undo()) { say ("Undone: " + proc.library.undoWhat + "."); refresh(); }
    });
    setup (cellNowBtn, "What A, B, C and D take: the chosen cell, or the sound playing now.", [this]
    {
        takeNow = ! takeNow;
        cellNowBtn.setButtonText (takeNow ? "TAKE: NOW" : "TAKE: CELL");
    });
    for (int c = 0; c < 4; ++c)
    {
        auto& b = cornerBtns[(size_t) c];
        b.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + c)));
        setup (b, "Put a sound on pad corner " + b.getButtonText() + ". Shift-click: back to its default sound.", [this, c]
        {
            if (juce::ModifierKeys::currentModifiers.isShiftDown()) { proc.resetCorner (c); say ("Corner reset."); refresh(); return; }
            if (takeNow) proc.setCorner (c, proc.captureSound(), proc.currentName);
            else if (auto* cell = chosenCell()) proc.setCorner (c, cell->sound, cell->name);
            else { say ("Choose a cell first."); return; }
            say (juce::String ("Corner ") + (char) ('A' + c) + ": " + proc.cornerNames[(size_t) c] + ".");
            refresh();
        });
    }
    setup (exportBtn, "Writes all your User banks to one file you choose, to back up or share.", [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Export User banks", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                                                .getChildFile ("Shoals banks.json"), "*.json");
        juce::Component::SafePointer<BanksPage> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || fc.getResult() == juce::File()) return;
            safe->say (safe->proc.library.exportTo (fc.getResult()));
        });
    });
    setup (importBtn, "Adds the banks of an export file to yours: into empty banks first, never over a filled bank.", [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Import banks", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
        juce::Component::SafePointer<BanksPage> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || fc.getResult() == juce::File()) return;
            safe->say (safe->proc.library.importFrom (fc.getResult()));
            safe->refresh();
        });
    });
    refresh();
    startTimerHz (4);
}

BanksPage::~BanksPage() = default;

int BanksPage::bankCount() const
{
    if (! showingUser) return (int) proc.factory.size();
    return (int) proc.library.banks.size() + 1;   // + Kept
}

const std::vector<shoals::Cell>* BanksPage::cellsOf (int b) const
{
    if (! showingUser) return juce::isPositiveAndBelow (b, (int) proc.factory.size()) ? &proc.factory[(size_t) b].cells : nullptr;
    if (juce::isPositiveAndBelow (b, (int) proc.library.banks.size())) return &proc.library.banks[(size_t) b].cells;
    return &proc.library.kept;
}

const shoals::Cell* BanksPage::chosenCell() const
{
    const auto* cells = cellsOf (bank);
    const int row = cellList.getSelectedRow();
    return cells != nullptr && juce::isPositiveAndBelow (row, (int) cells->size()) ? &(*cells)[(size_t) row] : nullptr;
}

juce::String BanksPage::cornerLetterFor (const shoals::Cell& c) const
{
    juce::String s;
    for (int k = 0; k < 4; ++k) if (proc.cornerNames[(size_t) k] == c.name) s << (char) ('A' + k);
    return s;
}

void BanksPage::apply()
{
    if (auto* c = chosenCell())
    {
        int factoryIndex = -1;
        if (! showingUser)
            for (int i = 0; i < proc.numFactorySounds(); ++i)
                if (&proc.factoryCell (i) == c) { factoryIndex = i; break; }
        proc.chooseSound (c->sound, c->name, factoryIndex);
        if (auto* ct = findParentComponentOfClass<Content>()) ct->announce ("Playing " + c->name);
    }
}

void BanksPage::say (const juce::String& s) { status = s; statusAt = juce::Time::getMillisecondCounter(); repaint(); if (auto* c = findParentComponentOfClass<Content>()) c->announce (s); }

bool BanksPage::confirm (juce::TextButton& b, const juce::String& what)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (armed == &b && now - armedAt < 4000) { armed = nullptr; refresh(); return true; }
    armed = &b; armedAt = now;
    say ("Click again to " + what + ".");
    refresh();
    return false;
}

void BanksPage::refresh()
{
    bank = juce::jlimit (0, juce::jmax (0, bankCount() - 1), bank);
    if (showingUser && bank < (int) proc.library.banks.size()) lastUserBank = bank;
    bankList.updateContent();
    bankList.selectRow (bank, true, true);
    cellList.updateContent();
    cellList.repaint();
    bankList.repaint();
    userBtn.setToggleState (showingUser, juce::dontSendNotification);
    factoryBtn.setToggleState (! showingUser, juce::dontSendNotification);
    const bool userBank = showingUser && bank < (int) proc.library.banks.size();
    saveBtn.setEnabled (userBank); nameBtn.setEnabled (userBank); resetBtn.setEnabled (userBank);
    deleteBtn.setEnabled (showingUser); pasteBtn.setEnabled (clipboard.has_value() && userBank);
    undoBtn.setEnabled (proc.library.hasUndo);
    undoBtn.setTooltip (proc.library.hasUndo ? "Undo " + proc.library.undoWhat : juce::String());
    for (auto* b : { &saveBtn, &resetBtn, &pasteBtn, &deleteBtn })
        b->setButtonText (armed == b ? "SURE?" : b == &saveBtn ? "SAVE" : b == &resetBtn ? "RESET" : b == &pasteBtn ? "PASTE" : "DELETE");
    repaint();
}

void BanksPage::timerCallback()
{
    if (armed != nullptr && juce::Time::getMillisecondCounter() - armedAt > 4000) { armed = nullptr; refresh(); }
    if (status.isNotEmpty() && juce::Time::getMillisecondCounter() - statusAt > 8000) { status.clear(); repaint(); }
}

int BanksPage::BankModel::getNumRows() { return o.bankCount(); }
juce::String BanksPage::BankModel::getNameForRow (int row)
{
    if (! o.showingUser) return o.proc.factory[(size_t) row].name;
    return row < (int) o.proc.library.banks.size() ? o.proc.library.banks[(size_t) row].name : juce::String ("Kept");
}
void BanksPage::BankModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel)
{
    const auto& t = themeOf (o);
    if (sel) { g.setColour (t.value.withAlpha (0.25f)); g.fillRect (0, 0, w, h); }
    g.setColour (sel ? t.text : t.dim);
    g.setFont (bodyFont (o, 14.0f, sel));
    const auto* cells = o.cellsOf (row);
    g.drawText (getNameForRow (row) + (cells != nullptr ? "  (" + juce::String ((int) cells->size()) + ")" : juce::String()),
                8, 0, w - 12, h, juce::Justification::centredLeft);
}
void BanksPage::BankModel::selectedRowsChanged (int row)
{
    if (row < 0 || row == o.bank) return;
    o.bank = row;
    o.refresh();
}

int BanksPage::CellModel::getNumRows() { auto* c = o.cellsOf (o.bank); return c ? (int) c->size() : 0; }
juce::String BanksPage::CellModel::getNameForRow (int row)
{
    auto* c = o.cellsOf (o.bank);
    return c && row < (int) c->size() ? (*c)[(size_t) row].name : juce::String();
}
void BanksPage::CellModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel)
{
    const auto& t = themeOf (o);
    auto* c = o.cellsOf (o.bank);
    if (c == nullptr || row >= (int) c->size()) return;
    const auto& cell = (*c)[(size_t) row];
    const bool playing = cell.name == o.proc.currentName;
    if (sel) { g.setColour (t.value.withAlpha (0.25f)); g.fillRect (0, 0, w, h); }
    g.setColour (playing ? t.value : sel ? t.text : t.dim);
    g.setFont (bodyFont (o, 14.0f, sel || playing));
    g.drawText (juce::String (row + 1) + "  " + cell.name, 8, 0, w - 50, h, juce::Justification::centredLeft);
    g.setColour (t.mod);
    g.drawText (o.cornerLetterFor (cell), w - 46, 0, 40, h, juce::Justification::centredRight);
}
void BanksPage::CellModel::listBoxItemDoubleClicked (int, const juce::MouseEvent&) { o.apply(); }
void BanksPage::CellModel::returnKeyPressed (int) { o.apply(); }

void BanksPage::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    r.removeFromTop (30);
    auto left = r.removeFromLeft (220);
    auto toggles = left.removeFromTop (32);
    userBtn.setBounds (toggles.removeFromLeft (108).reduced (2));
    factoryBtn.setBounds (toggles.reduced (2));
    bankList.setBounds (left.withTrimmedTop (4));
    r.removeFromLeft (10);
    auto mid = r.removeFromLeft (380);
    cellList.setBounds (mid);
    r.removeFromLeft (14);
    auto grid = r;
    const int bw = 112, bh = 34;
    juce::TextButton* rows[][4] = { { &applyBtn, &saveBtn, &saveNewBtn, &nameBtn },
                                    { &copyBtn, &pasteBtn, &deleteBtn, &resetBtn },
                                    { &undoBtn, &cellNowBtn, &exportBtn, &importBtn } };
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 4; ++x)
            rows[y][x]->setBounds (grid.getX() + x * (bw + 6), grid.getY() + y * (bh + 8), bw, bh);
    for (int c = 0; c < 4; ++c)
        cornerBtns[(size_t) c].setBounds (grid.getX() + c * (56 + 6), grid.getY() + 3 * (bh + 8) + 30, 56, bh);
}

void BanksPage::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat();
    g.setColour (t.panel);
    g.fillPath (chamfer (r, 16.0f));
    g.setColour (t.line);
    g.strokePath (chamfer (r.reduced (0.5f), 16.0f), juce::PathStrokeType (1.0f));
    g.setColour (t.value);
    g.setFont (displayFont (*this, 22.0f));
    g.drawText ("09", 12, 6, 34, 24, juce::Justification::left);
    g.fillRect (12.0f, 30.0f, 22.0f, 3.0f);
    g.setColour (t.text);
    g.setFont (displayFont (*this, 18.0f));
    g.drawText ("BANKS", 44, 7, 120, 24, juce::Justification::left);
    const auto msg = status.isNotEmpty() ? status : proc.library.message;
    g.setColour (status.isNotEmpty() ? t.text : t.warn);
    g.setFont (bodyFont (*this, 13.0f));
    g.drawText (msg, 170, 7, getWidth() - 190, 24, juce::Justification::centredLeft);
    g.setColour (t.panel2);
    g.fillRect (bankList.getBounds());
    g.fillRect (cellList.getBounds());
    g.setColour (t.dim);
    g.setFont (bodyFont (*this, 12.0f, true));
    const int gx = applyBtn.getX();
    g.drawText ("PAD CORNERS", gx, cornerBtns[0].getY() - 24, 200, 20, juce::Justification::centredLeft);
    g.setFont (bodyFont (*this, 11.5f));
    g.drawFittedText ("A " + proc.cornerNames[0] + "   B " + proc.cornerNames[1] + "\nC " + proc.cornerNames[2] + "   D " + proc.cornerNames[3],
                      gx, cornerBtns[0].getBottom() + 4, 480, 34, juce::Justification::topLeft, 2);
    g.drawFittedText ("Your User banks live in one file shared by every Shoals: " + proc.library.file().getFullPathName(),
                      gx + 260, cornerBtns[0].getY(), getWidth() - gx - 280, 34, juce::Justification::centredLeft, 2);
}

//==============================================================================
// Panels
//==============================================================================
DisplayPanel::DisplayPanel (Settings& s) : Panel ("DISPLAY & ACCESSIBILITY"), settings (s)
{
    cardW = 620; cardH = 520;
    auto setup = [this] (juce::ComboBox& b, const juce::StringArray& items, const juce::String& name, std::function<void (int)> apply)
    {
        b.addItemList (items, 1);
        b.setTitle (name);
        b.setWantsKeyboardFocus (true);
        b.onChange = [this, &b, apply] { apply (b.getSelectedItemIndex()); settings.changed(); };
        addAndMakeVisible (b);
    };
    setup (themeBox,   themeNames(),   "Theme",   [this] (int i) { settings.theme = i; });
    setup (paletteBox, paletteNames(), "Colours", [this] (int i) { settings.palette = i; });
    setup (fontBox,    fontNames(),    "Font",    [this] (int i) { settings.font = i; });
    setup (scaleBox,   scaleNames(),   "Size",    [this] (int i) { settings.scaleIndex = i; });
    rateBox.addItemList ({ "Full", "Eco", "Off" }, 1);
    rateBox.setTitle ("Display rate");
    rateBox.setDescription ("How often the map redraws. Eco and Off save computer power; the sound is the same.");
    rateBox.onChange = [this] { displayRate = rateBox.getSelectedItemIndex(); if (onDisplayRate) onDisplayRate (displayRate); };
    addAndMakeVisible (rateBox);

    auto setupToggle = [this] (juce::ToggleButton& b, const juce::String& desc, std::function<void (bool)> apply)
    {
        b.setClickingTogglesState (true);
        b.setWantsKeyboardFocus (true);
        b.setTitle (b.getButtonText());
        b.setDescription (desc);
        b.onClick = [this, &b, apply] { apply (b.getToggleState()); settings.changed(); };
        addAndMakeVisible (b);
    };
    setupToggle (styledBtn, "Use the condensed display font for headings. Turn off to use your reading font everywhere.", [this] (bool v) { settings.styled = v; });
    setupToggle (motionBtn, "Stops the easing of the pad dot.", [this] (bool v) { settings.reducedMotion = v; });
    setupToggle (hintsBtn,  "Shows what the control under the mouse or keyboard does, at the bottom of the window.", [this] (bool v) { settings.hints = v; });

    closeBtn.setTitle ("Done");
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeBtn);
    setDescription ("Display settings apply to every Shoals window and are remembered.");
    settings.addListener (this);
    sync();
}

void DisplayPanel::sync()
{
    themeBox.setSelectedItemIndex (settings.theme, juce::dontSendNotification);
    paletteBox.setSelectedItemIndex (settings.palette, juce::dontSendNotification);
    fontBox.setSelectedItemIndex (settings.font, juce::dontSendNotification);
    scaleBox.setSelectedItemIndex (settings.scaleIndex, juce::dontSendNotification);
    rateBox.setSelectedItemIndex (displayRate, juce::dontSendNotification);
    styledBtn.setToggleState (settings.styled, juce::dontSendNotification);
    motionBtn.setToggleState (settings.reducedMotion, juce::dontSendNotification);
    hintsBtn.setToggleState (settings.hints, juce::dontSendNotification);
}

void DisplayPanel::resized()
{
    auto c = card().reduced (26, 0);
    c.removeFromTop (72);
    for (auto* b : { &themeBox, &paletteBox, &fontBox, &scaleBox, &rateBox })
        b->setBounds (c.removeFromTop (46).withTrimmedLeft (170).withSizeKeepingCentre (c.getWidth() - 170, 34).withX (c.getX() + 170));
    c.removeFromTop (8);
    for (auto* b : { &styledBtn, &motionBtn, &hintsBtn })
        b->setBounds (c.removeFromTop (44).withTrimmedLeft (170).withSizeKeepingCentre (c.getWidth() - 170, 34).withX (c.getX() + 170));
    closeBtn.setBounds (card().getRight() - 26 - 130, card().getBottom() - 22 - 40, 130, 40);
}

void DisplayPanel::paint (juce::Graphics& g)
{
    Panel::paint (g);
    const auto& t = themeOf (*this);
    auto c = card().reduced (26, 0);
    c.removeFromTop (72);
    g.setFont (settings.body (15.0f, true));
    g.setColour (t.text);
    for (auto* label : { "Theme", "Colours", "Font", "Size", "Display rate" })
        g.drawText (label, c.removeFromTop (46).removeFromLeft (160), juce::Justification::centredLeft);
    c.removeFromTop (8);
    g.setColour (t.dim);
    for (auto* label : { "Headings", "Motion", "Hints" })
        g.drawText (label, c.removeFromTop (44).removeFromLeft (160), juce::Justification::centredLeft);
    g.setFont (settings.body (13.0f));
    g.drawFittedText ("Applies to every Shoals window. Remembered between sessions (display rate: this window).",
                      card().reduced (26, 22).removeFromBottom (40).withTrimmedRight (150), juce::Justification::centredLeft, 2);
}

namespace
{
    const char* helpQuick[] =
    {
        "1   Put Shoals on a track. Drop a wav or aif on the window (or LOAD SAMPLE). It sounds at once: Drone is on.",
        "2   Step through sounds with < and >, or open BANKS. Drag the pad dot to blend the four corner sounds.",
        "3   Turn Scan +/- (how fast the streams read their loops) and Distance +/- (left: close in, right: spread). Freeze holds the playhead.",
        "4   More channels: SPACE & OUT > Output, then set the track's channel count (Reaper: the Route button)."
    };
    const char* helpKeys[][2] =
    {
        { "Tab / Shift+Tab", "move between controls" },
        { "Arrows", "adjust (Shift for fine steps)" },
        { "Delete", "back to default" },
        { "M  or right-click", "MIDI learn" },
        { "[  /  ]", "previous / next sound" },
        { "F  /  Shift+F", "Freeze / Freeze all" },
        { "1 to 7  (with Ctrl)", "open a page" },
        { "L  /  B", "load a sample / Banks" },
        { "H  /  D  /  Esc", "this help / display / close" }
    };
}

HelpPanel::HelpPanel (Settings& s) : Panel ("QUICK START"), settings (s)
{
    cardW = 760; cardH = 600;
    juce::String all;
    for (auto* l : helpQuick) all << l << "\n";
    for (auto& k : helpKeys) all << k[0] << ": " << k[1] << "\n";
    setDescription (all);
    onStartBtn.setClickingTogglesState (true);
    onStartBtn.setToggleState (settings.showHelpOnStart, juce::dontSendNotification);
    onStartBtn.setTitle ("Show this on start");
    onStartBtn.onClick = [this] { settings.showHelpOnStart = onStartBtn.getToggleState(); settings.changed(); };
    addAndMakeVisible (onStartBtn);
    startBtn.setTitle ("Start");
    startBtn.onClick = [this] { settings.showHelpOnStart = onStartBtn.getToggleState(); settings.changed(); if (onClose) onClose(); };
    addAndMakeVisible (startBtn);
}

void HelpPanel::resized()
{
    const auto c = card();
    startBtn.setBounds (c.getRight() - 26 - 140, c.getBottom() - 22 - 42, 140, 42);
    onStartBtn.setBounds (c.getX() + 26, c.getBottom() - 22 - 40, 260, 36);
}

void HelpPanel::paint (juce::Graphics& g)
{
    Panel::paint (g);
    const auto& t = themeOf (*this);
    auto c = card().reduced (26, 0);
    c.removeFromTop (70);
    g.setFont (settings.body (15.0f));
    for (auto* l : helpQuick)
    {
        g.setColour (t.text);
        g.drawFittedText (l, c.removeFromTop (46), juce::Justification::centredLeft, 2, 1.0f);
        c.removeFromTop (4);
    }
    c.removeFromTop (6);
    g.setColour (t.value);
    g.setFont (settings.display (18.0f));
    g.drawText ("KEYBOARD", c.removeFromTop (26), juce::Justification::centredLeft);
    for (auto& k : helpKeys)
    {
        auto row = c.removeFromTop (22);
        g.setColour (t.text);
        g.setFont (settings.body (14.0f, true));
        g.drawText (k[0], row.removeFromLeft (200), juce::Justification::centredLeft);
        g.setColour (t.dim);
        g.setFont (settings.body (14.0f));
        g.drawText (k[1], row, juce::Justification::centredLeft);
    }
}

//==============================================================================
// Content
//==============================================================================
Content::Content (ShoalsProcessor& p, Settings& s)
    : proc (p), settings (s), pad (p), map (p), space (p),
      droneT (p, "drone", "Drone"), lockLocT (p, "lockLoc", "Lock loc", "Lock locations"), lockPitchT (p, "lockPitch", "Lock pitch"),
      xK (p, "padX", "X", "Pad X"), yK (p, "padY", "Y", "Pad Y"), glideK (p, "glide", "Glide"),
      fadeInK (p, "fadeIn", "Fade in"), fadeOutK (p, "fadeOut", "Fade out"),
      allShape (p, -1), bars (p), banks (p), displayPanel (s), helpPanel (s)
{
    setTitle ("Shoals");
    setWantsKeyboardFocus (true);
    addAndMakeVisible (main);
    main.setFocusContainerType (FocusContainerType::focusContainer);
    main.setTitle ("Shoals");

    // ---- top bar
    auto button = [this] (juce::TextButton& b, const juce::String& title, const juce::String& desc, std::function<void()> fn)
    {
        b.setTitle (title);
        b.setDescription (desc);
        b.setWantsKeyboardFocus (true);
        b.onClick = std::move (fn);
        b.addMouseListener (this, false);
        main.addAndMakeVisible (b);
    };
    button (prevBtn, "Previous sound", "Step to the previous factory sound.", [this] { proc.stepSound (-1); });
    button (nextBtn, "Next sound", "Step to the next factory sound.", [this] { proc.stepSound (1); });
    button (keepBtn, "Keep", "Notes the sound playing now in the Kept list of the Banks page.", [this]
    {
        auto& lib = proc.library;
        lib.remember ("Keep");
        lib.kept.push_back ({ lib.uniqueName ("Kept " + proc.currentName), proc.captureSound() });
        lib.save();
        banks.refresh();
        announce ("Kept: " + lib.kept.back().name);
    });
    button (undoSoundBtn, "Undo sound", "Goes back to the sound before the last step (again: forward).", [this] { proc.browserUndo(); });
    button (loadBtn, "Load sample", "Choose a wav, aif, flac, ogg or mp3 file. You can also drop one on the window.", [this] { loadDialog(); });
    button (banksBtn, "Banks", "Factory and User sounds, saving, pad corners, export and import.", [this] { showTab (6); });
    button (displayBtn, "Display", "Theme, colours, font, size and display rate.", [this] { openDisplay(); });
    button (helpBtn, "Help", "Quick start and keyboard shortcuts.", [this] { openHelp(); });
    soundLabel.setJustificationType (juce::Justification::centred);
    soundLabel.setTitle ("Sound");
    main.addAndMakeVisible (soundLabel);

    // ---- play column
    for (auto* c : std::initializer_list<juce::Component*> { &pad, &droneT, &lockLocT, &lockPitchT, &xK, &yK, &glideK, &fadeInK, &fadeOutK })
        main.addAndMakeVisible (c);
    button (backBtn, "Back", "Clears offsets: back to what the pad blend gives.", [this] { proc.padBack(); announce ("Back to the pad blend"); });

    main.addAndMakeVisible (map);
    main.addAndMakeVisible (space);

    // ---- page tabs
    juce::TextButton* tabs[] = { &tabStreams, &tabPer, &tabLoc, &tabMotion, &tabLfo, &tabSpace, &tabBanks };
    for (int i = 0; i < 7; ++i)
    {
        tabs[i]->setClickingTogglesState (false);
        tabs[i]->setRadioGroupId (101);
        button (*tabs[i], tabs[i]->getButtonText().toLowerCase() + " page", "Shows the " + tabs[i]->getButtonText().toLowerCase() + " page.", [this, i] { showTab (i); });
    }

    // ---- STREAMS: All and 1-9
    for (int i = 0; i < 10; ++i)
    {
        auto& b = streamTabs[(size_t) i];
        b.setButtonText (i == 0 ? "ALL" : juce::String (i));
        b.setRadioGroupId (102);
        button (b, i == 0 ? "All streams" : "Stream " + juce::String (i), i == 0 ? "Controls for all streams together." : "Controls for stream " + juce::String (i) + ".",
                [this, i] { showStream (i - 1); });
    }
    allS.add<Knob> (p, "streams", "Streams");
    allS.add<Knob> (p, "location", "Location");
    allS.add<Knob> (p, "speed", "Speed");
    allS.add<Knob> (p, "jitter", "Jitter");
    allS.add<Knob> (p, "jump", "Jump");
    allS.add<Knob> (p, "distPM", "Distance +/-");
    allS.add<Knob> (p, "density", "Density");
    allS.add<Knob> (p, "grainHz", "Grain Hz");
    allS.add<Knob> (p, "scan", "Scan +/-");
    allS.add<Knob> (p, "shape", "Shape");
    allS.add<Toggle> (p, "freeze", "Freeze");
    allS.add<Toggle> (p, "freezeAll", "Freeze all");
    auto& same = allS.add<Action> ("allSame", "Shapes", "ALL SAME", "All same shape", "Gives every stream the same grain window: the group's shape.");
    same.button.onClick = [this] { proc.allSameShape(); announce ("Every stream has the same shape"); };
    main.addAndMakeVisible (allS);
    allS.addAndMakeVisible (allShape);

    for (int k = 0; k < shoals::kStreams; ++k)
    {
        auto sec = std::make_unique<Section> (juce::String (k + 1), "STREAM " + juce::String (k + 1), 8, 92, 96);
        auto id = [k] (const char* f) { return sId (k, f); };
        const juce::String pre = "Stream " + juce::String (k + 1) + " ";
        sec->add<Knob> (p, id ("semi"), "Pitch", pre + "pitch");
        sec->add<Knob> (p, id ("oct"), "Octave", pre + "octave");
        sec->add<Knob> (p, id ("cents"), "Cents", pre + "cents");
        sec->add<Knob> (p, id ("rate"), "Own speed", pre + "own speed");
        sec->add<Knob> (p, id ("dens"), "Density", pre + "density");
        sec->add<Knob> (p, id ("jit"), "Jitter", pre + "jitter");
        sec->add<Knob> (p, id ("jump"), "Jump", pre + "jump");
        sec->add<Knob> (p, id ("width"), "Loop width", pre + "loop width");
        sec->add<Knob> (p, id ("offset"), "Offset", pre + "offset");
        sec->add<Knob> (p, id ("tone"), "Tone", pre + "tone");
        sec->add<Knob> (p, id ("vol"), "Volume", pre + "volume");
        sec->add<Knob> (p, id ("shape"), "Shape", pre + "shape");
        sec->add<Knob> (p, id ("scan"), "Scan", pre + "scan");
        sec->add<Knob> (p, id ("az"), "Direction", pre + "direction");
        sec->add<Knob> (p, id ("el"), "Height", pre + "height");
        streamShape[(size_t) k] = std::make_unique<ShapeView> (p, k);
        sec->addAndMakeVisible (*streamShape[(size_t) k]);
        main.addChildComponent (*sec);
        streamS[(size_t) k] = std::move (sec);
    }

    // ---- PER STREAM
    main.addAndMakeVisible (perS);
    perS.addAndMakeVisible (bars);
    static const char* wanderIDs[] = { "wTone", "wVol", "wDens", "wSpeed" };
    for (int r = 0; r < 4; ++r)
    {
        auto& b = rowBtns[(size_t) r];
        b.setButtonText (juce::String (rowNames[r]).toUpperCase());
        b.setRadioGroupId (103);
        b.setTitle (juce::String ("Row ") + rowNames[r]);
        b.setDescription (juce::String ("Draw each stream's ") + rowNames[r] + ".");
        b.setWantsKeyboardFocus (true);
        b.onClick = [this, r]
        {
            bars.setRow (r);
            for (int i = 0; i < 4; ++i) { rowBtns[(size_t) i].setToggleState (i == r, juce::dontSendNotification); wanderK[(size_t) i]->setVisible (i == r); }
            announce (juce::String ("Row ") + rowNames[r]);
        };
        perS.addAndMakeVisible (b);
        wanderK[(size_t) r] = std::make_unique<Knob> (p, wanderIDs[r], "Wander", juce::String ("Wander ") + rowNames[r]);
        perS.addChildComponent (*wanderK[(size_t) r]);
    }
    rowBtns[0].setToggleState (true, juce::dontSendNotification);

    // mute / solo under each bar
    for (int k = 0; k < shoals::kStreams; ++k)
    {
        auto setupMS = [&] (juce::TextButton& b, const char* field, const juce::String& text, const juce::String& title)
        {
            b.setButtonText (text);
            b.setClickingTogglesState (true);
            b.setTitle (title);
            b.setDescription (describe (sId (k, field)));
            b.setWantsKeyboardFocus (true);
            b.addMouseListener (this, false);
            perS.addAndMakeVisible (b);
            msAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, sId (k, field), b));
        };
        setupMS (muteB[(size_t) k], "mute", "M", "Stream " + juce::String (k + 1) + " mute");
        setupMS (soloB[(size_t) k], "solo", "S", "Stream " + juce::String (k + 1) + " solo");
        muteB[(size_t) k].getProperties().set ("warnWhenOn", true);
        soloB[(size_t) k].onClick = [this, k]
        {
            // Alt-click: this stream alone
            if (juce::ModifierKeys::currentModifiers.isAltDown() && soloB[(size_t) k].getToggleState())
                for (int i = 0; i < shoals::kStreams; ++i) if (i != k) proc.setParam (sId (i, "solo"), 0.0f);
        };
    }
    clearMsBtn.setTitle ("Clear mute and solo");
    clearMsBtn.setDescription ("Every stream plays again: clears all mutes and solos.");
    clearMsBtn.setWantsKeyboardFocus (true);
    clearMsBtn.onClick = [this]
    {
        for (int i = 0; i < shoals::kStreams; ++i) { proc.setParam (sId (i, "mute"), 0.0f); proc.setParam (sId (i, "solo"), 0.0f); }
        announce ("Mute and solo cleared");
    };
    perS.addAndMakeVisible (clearMsBtn);
    wanderK[0]->setVisible (true);

    // ---- LOCATIONS
    locS.add<Knob> (p, "distance", "Distance");
    locS.add<Knob> (p, "locWidth", "Width", "Loop width, all");
    locS.add<Knob> (p, "location", "Location");
    locS.add<Knob> (p, "locAmount", "Amount", "Locations amount");
    locS.add<Choice> (p, "distribution", "Distribution");
    locS.add<Knob> (p, "locSeed", "Seed", "Locations seed");
    auto& shuffle = locS.add<Action> ("shuffle", "Places", "SHUFFLE", "Shuffle", "New random places for the streams: they slide to them.");
    shuffle.button.onClick = [this] { proc.shuffle(); announce ("Shuffled"); };
    locS.add<Choice> (p, "scanShape", "Scan shape");
    locS.add<Choice> (p, "edges", "Edges");
    locS.add<Toggle> (p, "fitSample", "Fit to sample");
    auto& undoL = locS.add<Action> ("undoLoops", "Loops", "UNDO", "Undo loop change", "Takes back the last loop change made on the map (60 steps).");
    undoL.button.onClick = [this] { if (proc.undoLoops()) announce ("Loop change undone"); };
    auto& macros = locS.add<Action> ("toMacros", "Own loops", "TO MACROS", "Loops to macros", "Clears every stream's own offset and gives them one width, so the loops follow the All tab and this page again.");
    macros.button.onClick = [this] { proc.loopsToMacros(); announce ("Loops follow the macros"); };
    main.addAndMakeVisible (locS);

    // ---- MOTION
    motionS.add<Choice> (p, "mType", "Type", "Motion type");
    motionS.add<Knob> (p, "mAmount", "Amount", "Motion amount");
    motionS.add<Knob> (p, "mDrift", "Drift", "Motion drift");
    motionS.add<Knob> (p, "mRate", "Rate", "Motion rate");
    motionS.add<Knob> (p, "mRest", "Rest");
    motionS.add<Choice> (p, "mSize", "Size", "Motion size");
    motionS.add<Knob> (p, "couple", "Couple");
    cplVoicesK = &motionS.add<Knob> (p, "cplVoices", "Cpl voices", "Couple voices");
    motionS.add<Choice> (p, "coupleAs", "Couple as");
    waveWK = &motionS.add<Knob> (p, "waveW", "Wave w", "Wave width");
    waveDirK = &motionS.add<Knob> (p, "waveDir", "Wave dir", "Wave direction");
    floorK = &motionS.add<Knob> (p, "floor", "Floor", "Swell floor");
    motionS.addGap();
    motionS.add<Knob> (p, "mvVol", "Moves Vol", "Motion moves volume");
    motionS.add<Knob> (p, "mvScan", "Moves Scan", "Motion moves scan");
    motionS.add<Knob> (p, "mvDens", "Moves Dens", "Motion moves density");
    motionS.add<Knob> (p, "mvTone", "Moves Tone", "Motion moves tone");
    main.addAndMakeVisible (motionS);

    // ---- LFOs
    static const char* lfoTitles[] = { "Pitch", "Playhead", "Bottom drift", "Top drift" };
    for (int i = 0; i < shoals::kLfos; ++i)
    {
        auto& row = lfoRows[(size_t) i];
        const juce::String id = "l" + juce::String (i + 1) + "_";
        const juce::String n = lfoTitles[i];
        row.on = std::make_unique<Toggle> (p, id + "on", n, n + " LFO on");
        row.shape = std::make_unique<Choice> (p, id + "shape", "Wave", n + " LFO wave");
        row.rate = std::make_unique<Knob> (p, id + "rate", "Rate", n + " LFO rate", true);
        row.depth = std::make_unique<Knob> (p, id + "depth", "Depth", n + " LFO depth", true);
        row.centre = std::make_unique<Knob> (p, id + "centre", i >= 2 ? "Offset" : "Centre", n + " LFO centre", true);
        row.trace = std::make_unique<LfoTrace> (p, i);
        for (auto* c : std::initializer_list<juce::Component*> { row.on.get(), row.shape.get(), row.rate.get(), row.depth.get(), row.centre.get(), row.trace.get() })
            lfoS.addAndMakeVisible (c);
        if (i == 0) { row.cont = std::make_unique<Toggle> (p, "pitchCont", "Continuous", "Pitch continuous"); lfoS.addAndMakeVisible (*row.cont); }
        if (i == 1)
        {
            row.mode = std::make_unique<Choice> (p, "phMode", "Mode", "Playhead LFO mode");
            row.posDepth = std::make_unique<Knob> (p, "l2_posDepth", "Depth", "Playhead position depth", true);
            row.posCentre = std::make_unique<Knob> (p, "l2_posCentre", "Centre", "Playhead position centre", true);
            lfoS.addAndMakeVisible (*row.mode);
            lfoS.addChildComponent (*row.posDepth);
            lfoS.addChildComponent (*row.posCentre);
        }
    }
    smoothK = std::make_unique<Knob> (p, "lfoSmooth", "Smooth", "LFO smooth");
    lfoS.addAndMakeVisible (*smoothK);
    main.addAndMakeVisible (lfoS);

    // ---- SPACE & OUT
    toneS.setTitleText (juce::String::fromUTF8 ("SPACE \xc2\xb7 TONE / OUT"));
    toneS.add<Knob> (p, "spread", "Spread");
    toneS.add<Knob> (p, "gWidth", "Width", "Grain width");
    toneS.add<Knob> (p, "tone", "Tone");
    toneS.add<Knob> (p, "age", "Age");
    toneS.add<Knob> (p, "out", "Out", "Output level");
    multiS.add<Choice> (p, "output", "Output");
    multiS.add<Choice> (p, "placeBy", "Place by");
    multiS.add<Choice> (p, "height", "Height");
    multiS.add<Knob> (p, "spWidth", "Width", "Spatial width");
    multiS.add<Knob> (p, "scatter", "Scatter");
    multiS.add<Knob> (p, "rotate", "Rotation");
    multiS.add<Toggle> (p, "frontCentre", "Spk 1 front", "Speaker 1 in front");
    multiS.add<Toggle> (p, "useCentre", "Centre spk", "Use centre speaker");
    multiS.add<Toggle> (p, "lfe", "LFE", "Feed the LFE");
    for (int k = 0; k < shoals::kStreams; ++k)
        fadersS.add<Knob> (p, sId (k, "level"), juce::String (k + 1), "Stream " + juce::String (k + 1) + " fader");
    main.addAndMakeVisible (toneS);
    main.addAndMakeVisible (multiS);
    main.addAndMakeVisible (fadersS);

    main.addAndMakeVisible (banks);

    // ---- panels
    addChildComponent (displayPanel);
    addChildComponent (helpPanel);
    displayPanel.onClose = [this] { closePanels(); };
    helpPanel.onClose = [this] { closePanels(); };
    displayPanel.onDisplayRate = [this] (int r) { map.displayRate = r; map.repaint(); };

    juce::Component::SafePointer<Content> safe (this);
    proc.onSoundChanged = [safe]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->soundChanged(); });
    };

    settings.addListener (this);
    showTab (0);
    showStream (-1);
    soundChanged();
    startTimerHz (10);
    if (settings.showHelpOnStart) juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->openHelp(); });
}

Content::~Content()
{
    proc.onSoundChanged = nullptr;
    settings.removeListener (this);
}

void Content::displaySettingsChanged() { repaint(); }

void Content::showHint (const juce::String& title, const juce::String& text)
{
    if (title == hintTitle && text == hintText) return;
    hintTitle = title;
    hintText = text;
    repaint (0, getHeight() - 40, getWidth(), 40);
}

void Content::announce (const juce::String& text)
{
    juce::AccessibilityHandler::postAnnouncement (text, juce::AccessibilityHandler::AnnouncementPriority::medium);
    showHint ("", text);
}

void Content::openDisplay()
{
    helpPanel.setVisible (false);
    main.setEnabled (false);
    displayPanel.setVisible (true);
    displayPanel.toFront (false);
    displayPanel.focusFirst();
}

void Content::openHelp()
{
    displayPanel.setVisible (false);
    main.setEnabled (false);
    helpPanel.setVisible (true);
    helpPanel.toFront (false);
    helpPanel.focusFirst();
}

void Content::closePanels()
{
    const bool wasOpen = displayPanel.isVisible() || helpPanel.isVisible();
    displayPanel.setVisible (false);
    helpPanel.setVisible (false);
    main.setEnabled (true);
    if (wasOpen) pad.grabKeyboardFocus();
}

void Content::showTab (int t)
{
    tab = juce::jlimit (0, 6, t);
    juce::TextButton* tabs[] = { &tabStreams, &tabPer, &tabLoc, &tabMotion, &tabLfo, &tabSpace, &tabBanks };
    for (int i = 0; i < 7; ++i) tabs[i]->setToggleState (i == tab, juce::dontSendNotification);
    for (auto& b : streamTabs) b.setVisible (tab == 0);
    allS.setVisible (tab == 0 && streamTab < 0);
    for (int k = 0; k < shoals::kStreams; ++k) streamS[(size_t) k]->setVisible (tab == 0 && streamTab == k);
    perS.setVisible (tab == 1);
    locS.setVisible (tab == 2);
    motionS.setVisible (tab == 3);
    lfoS.setVisible (tab == 4);
    toneS.setVisible (tab == 5); multiS.setVisible (tab == 5); fadersS.setVisible (tab == 5);
    banks.setVisible (tab == 6);
    if (tab == 6) banks.refresh();
    resized();
}

void Content::showStream (int k)
{
    streamTab = juce::jlimit (-1, shoals::kStreams - 1, k);
    for (int i = 0; i < 10; ++i) streamTabs[(size_t) i].setToggleState (i == streamTab + 1, juce::dontSendNotification);
    showTab (0);
}

void Content::loadDialog()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    juce::Component::SafePointer<Content> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        if (safe->proc.loadSample (fc.getResult())) safe->announce ("Loaded " + fc.getResult().getFileName());
        else safe->announce ("Could not read " + fc.getResult().getFileName());
    });
}

void Content::soundChanged()
{
    int idx = -1;
    if (proc.currentFactory >= 0 && proc.currentFactory < proc.numFactorySounds() && proc.factoryCell (proc.currentFactory).name == proc.currentName)
        idx = proc.currentFactory;
    const auto text = (idx >= 0 ? "#" + juce::String (idx + 1) + juce::String::fromUTF8 (" \xc2\xb7 ") : juce::String())
                    + (proc.currentName.isEmpty() ? juce::String ("(no name)") : proc.currentName);
    soundLabel.setText (text, juce::dontSendNotification);
    soundLabel.setDescription ("Sound playing now: " + text + ". " + juce::String (proc.numFactorySounds()) + " factory sounds.");
    undoSoundBtn.setEnabled (proc.canBrowserUndo());
    if (banks.isVisible()) banks.refresh();
    repaint();
}

bool Content::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { closePanels(); return true; }
    if (k.getModifiers().isCommandDown())
    {
        const auto c = k.getKeyCode();
        if (c >= '1' && c <= '7') { showTab (c - '1'); return true; }
        return false;
    }
    const auto ch = k.getTextCharacter();
    auto toggle = [this] (const juce::String& id)
    {
        const bool on = proc.getParam (id) < 0.5f;
        proc.setParam (id, on ? 1.0f : 0.0f);
        announce (juce::String (id == "freeze" ? "Freeze " : "Freeze all ") + (on ? "on" : "off"));
    };
    switch (ch)
    {
        case 'h': case 'H': openHelp(); return true;
        case 'd': case 'D': openDisplay(); return true;
        case 'f': toggle ("freeze"); return true;
        case 'F': toggle ("freezeAll"); return true;
        case '[': proc.stepSound (-1); announce (proc.currentName); return true;
        case ']': proc.stepSound (1); announce (proc.currentName); return true;
        case 'l': case 'L': loadDialog(); return true;
        case 'b': case 'B': showTab (6); return true;
        default: break;
    }
    return false;
}

juce::String Content::statusText() const
{
    if (! proc.engine.hasSample.load()) return "No sample: drop a wav or aif on the window, or LOAD SAMPLE.";
    if (proc.engine.viewAsleep.load()) return "Resting: Drone is off and no note is held (almost no CPU).";
    juce::String s;
    const int note = proc.engine.viewNote.load();
    if (note >= 0) s << "Note " << juce::MidiMessage::getMidiNoteName (note, true, true, 3) << "   ";
    if (proc.engine.viewLimiting) s << "Safety limiter working   ";
    s << proc.engine.viewActiveGrains << " grains";
    return s;
}

void Content::timerCallback()
{
    // the back button lights while offsets exist
    backBtn.setColour (juce::TextButton::buttonColourId, proc.padHasOffsets() ? themeOf (*this).warn.withAlpha (0.6f) : themeOf (*this).panel2);
    backBtn.setEnabled (proc.padHasOffsets());
    undoSoundBtn.setEnabled (proc.canBrowserUndo());

    // grey what does nothing now
    const int type = (int) std::lround (proc.getParam ("mType"));
    waveWK->setVisible (type != shoals::MSwell); floorK->setVisible (type == shoals::MSwell);
    waveWK->setDimmed (type != shoals::MWave); waveDirK->setDimmed (type != shoals::MWave);
    cplVoicesK->setDimmed (std::abs (proc.getParam ("couple")) < 0.001f);
    const bool pos = (int) std::lround (proc.getParam ("phMode")) == 1;
    auto& ph = lfoRows[1];
    ph.depth->setVisible (! pos); ph.centre->setVisible (! pos);
    ph.posDepth->setVisible (pos); ph.posCentre->setVisible (pos);

    // multichannel note
    const int need = proc.engine.viewOutChannels.load(), have = proc.engine.viewTrackChannels.load();
    multiS.setNote (have < need ? "TRACK: " + juce::String (need) + " CH" : juce::String());

    const auto st = statusText();
    if (st != lastStatus) { lastStatus = st; repaint (0, getHeight() - 40, getWidth(), 40); }
    space.setVisible (true);
}

void Content::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    g.fillAll (t.bg);
    if (t.decor)
    {
        g.setColour (t.line.withAlpha (0.18f));
        for (int x = -getHeight(); x < getWidth(); x += 26)
            g.drawLine ((float) x, (float) getHeight(), (float) (x + getHeight()), 0.0f, 0.5f);
    }

    // header band
    auto header = juce::Rectangle<float> (12.0f, 10.0f, (float) getWidth() - 24.0f, 46.0f);
    const auto band = chamfer (header, 16.0f, false, true, false, true);
    g.setColour (t.panel2);
    g.fillPath (band);
    g.setColour (t.line);
    g.strokePath (band, juce::PathStrokeType (1.0f));
    g.setColour (t.text);
    g.setFont (displayFont (*this, 26.0f));
    g.drawText ("SHOALS", juce::Rectangle<float> (28.0f, 12.0f, 160.0f, 28.0f), juce::Justification::centredLeft);
    g.setColour (t.dim);
    g.setFont (bodyFont (*this, 10.5f));
    g.drawText ("LIFE PASS FILTER", juce::Rectangle<float> (28.0f, 38.0f, 160.0f, 14.0f), juce::Justification::centredLeft);
    g.setColour (t.value);
    g.fillRect (190.0f, 18.0f, 3.0f, 30.0f);

    // play column frame
    auto playR = juce::Rectangle<float> (12.0f, 64.0f, 288.0f, 376.0f);
    g.setColour (t.panel);
    g.fillPath (chamfer (playR, 14.0f));
    g.setColour (t.line);
    g.strokePath (chamfer (playR.reduced (0.5f), 14.0f), juce::PathStrokeType (1.0f));
    g.setColour (t.text);
    g.setFont (displayFont (*this, 16.0f));
    g.drawText ("PLAY", juce::Rectangle<float> (24.0f, 70.0f, 120.0f, 20.0f), juce::Justification::centredLeft);
    g.setColour (t.dim);
    g.setFont (bodyFont (*this, 11.5f));
    g.drawText (proc.padReadout(), juce::Rectangle<float> (70.0f, 70.0f, 220.0f, 20.0f), juce::Justification::centredRight);

    // page frame behind the tab row
    if (tab == 0)
    {
        g.setColour (t.dim);
        g.setFont (bodyFont (*this, 11.5f));
    }

    // hints bar / status
    auto bar = juce::Rectangle<float> (12.0f, (float) getHeight() - 34.0f, (float) getWidth() - 24.0f, 26.0f);
    g.setColour (t.panel2);
    g.fillRect (bar);
    g.setColour (t.line);
    g.drawRect (bar, 1.0f);
    auto br = bar.reduced (10.0f, 0.0f);
    if (settings.hints && (hintTitle.isNotEmpty() || hintText.isNotEmpty()))
    {
        g.setColour (t.value);
        g.setFont (bodyFont (*this, 13.0f, true));
        const float tw = hintTitle.isEmpty() ? 0.0f : juce::jmin (200.0f, (float) juce::GlyphArrangement::getStringWidthInt (bodyFont (*this, 13.0f, true), hintTitle) + 14.0f);
        g.drawText (hintTitle, br.removeFromLeft (tw), juce::Justification::centredLeft);
        g.setColour (t.text);
        g.setFont (bodyFont (*this, 13.0f));
        g.drawFittedText (hintText, br.toNearestInt().withTrimmedRight (330), juce::Justification::centredLeft, 1, 0.8f);
    }
    g.setColour (t.dim);
    g.setFont (bodyFont (*this, 12.0f));
    g.drawText (lastStatus, bar.reduced (10.0f, 0.0f), juce::Justification::centredRight);
}

void Content::resized()
{
    for (auto* p : { (juce::Component*) &displayPanel, (juce::Component*) &helpPanel }) p->setBounds (getLocalBounds());
    main.setBounds (getLocalBounds());

    // top bar
    int x = 210;
    auto place = [&x] (juce::Component& c, int w) { c.setBounds (x, 17, w, 32); x += w + 6; };
    place (prevBtn, 34); place (soundLabel, 300); place (nextBtn, 34); place (keepBtn, 72); place (undoSoundBtn, 72);
    x += 14;
    place (loadBtn, 130); place (banksBtn, 86);
    x = getWidth() - 24 - 186;
    place (displayBtn, 96); place (helpBtn, 84);

    // play column: pad, toggles, knobs
    pad.setBounds (22, 94, 196, 196);
    droneT.setBounds (224, 92, 72, 56);
    lockLocT.setBounds (224, 150, 72, 56);
    lockPitchT.setBounds (224, 208, 72, 56);
    backBtn.setBounds (228, 268, 64, 26);
    xK.setBounds (18, 298, 92, 70);  yK.setBounds (110, 298, 92, 70);  glideK.setBounds (202, 298, 92, 70);
    fadeInK.setBounds (18, 366, 92, 70); fadeOutK.setBounds (110, 366, 92, 70);

    map.setBounds (308, 64, 692, 376);
    space.setBounds (1008, 64, 260, 376);

    // page tabs
    juce::TextButton* tabs[] = { &tabStreams, &tabPer, &tabLoc, &tabMotion, &tabLfo, &tabSpace, &tabBanks };
    int tx = 12;
    for (auto* b : tabs) { b->setBounds (tx, 448, 128, 30); tx += 132; }

    const juce::Rectangle<int> page (12, 486, getWidth() - 24, 310);
    if (tab == 0)
    {
        int sx = page.getRight() - 10 * 46 - 16;
        for (auto& b : streamTabs) { b.setBounds (sx, page.getY() + 6, 42, 26); sx += 46; b.toFront (false); }
        allS.setBounds (page);
        allShape.setBounds (allS.preferredWidth() + 10, 44, page.getWidth() - allS.preferredWidth() - 24, page.getHeight() - 60);
        for (int k = 0; k < shoals::kStreams; ++k)
        {
            streamS[(size_t) k]->setBounds (page);
            streamShape[(size_t) k]->setBounds (streamS[(size_t) k]->preferredWidth() + 10, 44,
                                                page.getWidth() - streamS[(size_t) k]->preferredWidth() - 24, page.getHeight() - 60);
        }
    }
    perS.setBounds (page);
    {
        int rx = 160;
        for (auto& b : rowBtns) { b.setBounds (rx, 8, 104, 26); rx += 110; }
        bars.setBounds (14, 44, page.getWidth() - 160, page.getHeight() - 90);
        const float bw = (float) (bars.getWidth() - 16) / (float) shoals::kStreams;
        for (int k = 0; k < shoals::kStreams; ++k)
        {
            const int cx = bars.getX() + 8 + (int) (bw * ((float) k + 0.5f));
            muteB[(size_t) k].setBounds (cx - 42, bars.getBottom() + 4, 40, 26);
            soloB[(size_t) k].setBounds (cx + 2, bars.getBottom() + 4, 40, 26);
        }
        clearMsBtn.setBounds (page.getWidth() - 136, page.getHeight() - 42, 112, 30);
        for (auto& w : wanderK) w->setBounds (page.getWidth() - 136, 60, 112, 100);
    }
    locS.setBounds (page);
    motionS.setBounds (page);
    lfoS.setBounds (page);
    {
        int y = 40;
        for (int i = 0; i < shoals::kLfos; ++i)
        {
            auto& row = lfoRows[(size_t) i];
            row.on->setBounds (14, y, 130, 64);
            row.shape->setBounds (150, y, 120, 64);
            row.rate->setBounds (276, y, 140, 64);
            row.depth->setBounds (420, y, 140, 64);
            row.centre->setBounds (564, y, 140, 64);
            if (row.posDepth)  row.posDepth->setBounds (420, y, 140, 64);
            if (row.posCentre) row.posCentre->setBounds (564, y, 140, 64);
            if (row.cont) row.cont->setBounds (710, y, 120, 64);
            if (row.mode) row.mode->setBounds (710, y, 120, 64);
            row.trace->setBounds (840, y + 18, 220, 42);
            y += 66;
        }
        smoothK->setBounds (1090, 60, 120, 100);
    }
    toneS.setBounds (page.getX(), page.getY(), toneS.preferredWidth(), 150);
    fadersS.setBounds (page.getX(), page.getY() + 156, fadersS.preferredWidth(), 154);
    multiS.setBounds (page.getX() + juce::jmax (toneS.preferredWidth(), fadersS.preferredWidth()) + 8, page.getY(),
                      multiS.preferredWidth(), page.getHeight());
    banks.setBounds (page);
}

//==============================================================================
// Editor: scales the whole UI with the Size setting
//==============================================================================
ShoalsEditor::ShoalsEditor (ShoalsProcessor& p)
    : AudioProcessorEditor (p), proc (p), lnf (*settings), content (p, *settings)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    sendLookAndFeelChange();
    settings->addListener (this);
    applyScale();
}

ShoalsEditor::~ShoalsEditor()
{
    settings->removeListener (this);
    setLookAndFeel (nullptr);
}

void ShoalsEditor::applyScale()
{
    const float s = settings->scale();
    content.setBounds (0, 0, shoalsui::Content::baseW, shoalsui::Content::baseH);
    content.setTransform (juce::AffineTransform::scale (s));
    setSize ((int) std::ceil (shoalsui::Content::baseW * s), (int) std::ceil (shoalsui::Content::baseH * s));
}

void ShoalsEditor::resized() {}

void ShoalsEditor::displaySettingsChanged()
{
    lnf.refresh();
    sendLookAndFeelChange();
    applyScale();
    repaint();
}

void ShoalsEditor::paintOverChildren (juce::Graphics& g)
{
    if (! dragging) return;
    const auto& t = lnf.theme();
    g.setColour (t.bg.withAlpha (0.7f));
    g.fillAll();
    g.setColour (t.value);
    g.drawRect (getLocalBounds().reduced (6), 3);
    g.setFont (settings->display (40.0f * settings->scale()));
    g.drawText ("DROP TO LOAD THE SAMPLE", getLocalBounds(), juce::Justification::centred);
}

bool ShoalsEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        for (auto* ext : { ".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg" })
            if (f.endsWithIgnoreCase (ext)) return true;
    return false;
}

void ShoalsEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragging = false;
    for (auto& f : files)
        if (proc.loadSample (juce::File (f)))
        {
            content.announce ("Loaded " + juce::File (f).getFileName());
            break;
        }
    repaint();
}
