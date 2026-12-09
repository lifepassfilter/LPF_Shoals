// Shoals (Life Pass Filter) — editor. Accessibility first: themes, colour-blind palettes,
// readable fonts, UI size, full keyboard control, screen-reader titles / descriptions /
// announcements, plain-language hints for every control.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <optional>
#include <set>
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/Descriptions.h"

namespace shoalsui
{
class Content;

//==============================================================================
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit LookAndFeel (Settings& s) : settings (s) { refresh(); }
    void refresh();
    const Theme& theme() const { return t; }
    Settings& settings;

    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override        { return settings.body (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override              { return l.getFont().getHeight() > 0 ? settings.body (l.getFont().getHeight()) : settings.body (13.0f); }
    juce::Font getPopupMenuFont() override                         { return settings.body (15.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return settings.display (15.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    void drawListBoxBackground (juce::Graphics& g, int w, int h);

private:
    Theme t;
};

//==============================================================================
template <class Base>
class Focusable : public Base
{
public:
    using Base::Base;
    std::function<void (bool)> onFocusChange;
    void focusGained (juce::Component::FocusChangeType c) override { Base::focusGained (c); if (onFocusChange) onFocusChange (true); }
    void focusLost   (juce::Component::FocusChangeType c) override { Base::focusLost (c);   if (onFocusChange) onFocusChange (false); }
};

class Control : public juce::Component
{
public:
    Control (const juce::String& paramID, const juce::String& label, const juce::String& a11y = {});
    void mouseEnter (const juce::MouseEvent&) override;
    void paintOverChildren (juce::Graphics&) override;
protected:
    void focusChanged (bool);
    void showHint();
    juce::String id, labelText, hint, a11yTitle;
    bool focused = false;
};

class Knob : public Control, private juce::Timer
{
public:
    Knob (ShoalsProcessor&, const juce::String& paramID, const juce::String& label, const juce::String& a11y = {}, bool compact = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setDimmed (bool d) { if (d != dimmed) { dimmed = d; slider.setAlpha (d ? 0.4f : 1.0f); repaint(); } }
private:
    class S : public Focusable<juce::Slider>
    {
    public:
        std::function<void()> onMenu, onLearn;
        bool keyPressed (const juce::KeyPress&) override;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onMenu) onMenu();
            else juce::Slider::mouseDown (e);
        }
    };
    void timerCallback() override;
    void showMenu();
    ShoalsProcessor& proc;
    S slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    bool learning = false, compact = false, dimmed = false;
    juce::String lastMapping;
};

class Action : public Control
{
public:
    Action (const juce::String& id, const juce::String& label, const juce::String& buttonText,
            const juce::String& a11y, const juce::String& description);
    void resized() override;
    void paint (juce::Graphics&) override;
    Focusable<juce::TextButton> button;
};

class Choice : public Control
{
public:
    Choice (ShoalsProcessor&, const juce::String& paramID, const juce::String& label, const juce::String& a11y = {});
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Focusable<juce::ComboBox> box;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class Toggle : public Control
{
public:
    Toggle (ShoalsProcessor&, const juce::String& paramID, const juce::String& label, const juce::String& a11y = {});
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Focusable<juce::ToggleButton> btn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class Section : public juce::Component
{
public:
    Section (juce::String num, juce::String t, int columns, int cellW, int cellH)
        : number (std::move (num)), title (std::move (t)), cols (columns), cw (cellW), ch (cellH)
    {
        setTitle (title);
        setFocusContainerType (FocusContainerType::focusContainer);
        setAccessible (true);
    }
    template <typename C, typename... A> C& add (A&&... args)
    {
        auto* c = new C (std::forward<A> (args)...);
        cells.emplace_back (c);
        addAndMakeVisible (c);
        return *c;
    }
    void addGap() { cells.emplace_back (nullptr); }
    void setNote (const juce::String& n) { if (n != note) { note = n; repaint(); } }
    void setTitleText (const juce::String& t) { title = t; setTitle (t); repaint(); }
    int preferredWidth() const  { return cols * cw + 20; }
    int preferredHeight() const { return ((int) cells.size() + cols - 1) / cols * ch + 38; }
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Rectangle<int> freeArea;      // right of the grid, for a view
private:
    juce::String number, title, note;
    int cols, cw, ch;
    std::vector<std::unique_ptr<juce::Component>> cells;
};

//==============================================================================
// XY pad: four corners hold four sounds; the dot blends between them.
class XYPad : public juce::Component, private juce::Timer
{
public:
    explicit XYPad (ShoalsProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override { repaint(); }
    juce::String valueText() const;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> padArea() const;
    void set (const juce::MouseEvent&);
    void nudge (float dx, float dy);
    ShoalsProcessor& proc;
    juce::RangedAudioParameter& px;
    juce::RangedAudioParameter& py;
    juce::Point<float> shown { 1.0f, 1.0f };
};

//==============================================================================
// The map: the whole sample on top, then one lane per stream with its loop,
// reading point and grains. Drag a loop to move it, an edge to resize it.
class MapView : public juce::Component, private juce::Timer
{
public:
    explicit MapView (ShoalsProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    int displayRate = 0;   // 0 full, 1 eco, 2 off
private:
    void timerCallback() override;
    juce::Rectangle<float> laneArea (int k) const;
    float xFor (double frac) const;
    double fracFor (float x) const;
    int hit (juce::Point<float>, int& part) const;     // part: 0 body, -1 left edge, 1 right edge
    ShoalsProcessor& proc;
    double viewStart = 0.0, viewLen = 1.0;              // fractions of the sample
    int dragStream = -1, dragPart = 0;
    float dragStartX = 0.0f, startOffset = 0.0f, startWidth = 1.0f;
    juce::Rectangle<float> lanes;
};

//==============================================================================
// Space: lanes (stereo: pan, level, motion, band after Couple) or the room seen from above
class SpaceView : public juce::Component, private juce::Timer
{
public:
    explicit SpaceView (ShoalsProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    bool roomMode() const;
    juce::Rectangle<float> circleArea() const;
    juce::Point<float> pointFor (float az, float el) const;
    int streamAt (juce::Point<float>) const;
    void setStreamAz (int k, juce::Point<float>);
    void paintLanes (juce::Graphics&, juce::Rectangle<float>);
    void paintRoom (juce::Graphics&, juce::Rectangle<float>);
    ShoalsProcessor& proc;
    int dragStream = -1;
};

// The grain window of every active stream, or of one stream
class ShapeView : public juce::Component, private juce::Timer
{
public:
    ShapeView (ShoalsProcessor& p, int streamIndex) : proc (p), stream (streamIndex) { setAccessible (false); startTimerHz (10); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    ShoalsProcessor& proc;
    int stream;     // -1 = all
};

//==============================================================================
// Per stream: one row of nine bars; draw to set the streams differently.
class BarEditor : public juce::Component, private juce::Timer
{
public:
    explicit BarEditor (ShoalsProcessor&);
    void setRow (int r) { row = r; repaint(); }
    int  getRow() const { return row; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    juce::String readout() const;
    juce::String paramFor (int k) const;
    int selected = 0, hover = -1;
private:
    void timerCallback() override { repaint(); }
    void drawAt (juce::Point<float>);
    juce::Rectangle<float> barsArea() const { return getLocalBounds().toFloat().reduced (8.0f, 6.0f); }
    ShoalsProcessor& proc;
    int row = 0;
    std::set<int> touched;
};

class LfoTrace : public juce::Component, private juce::Timer
{
public:
    LfoTrace (ShoalsProcessor& p, int index) : proc (p), k (index) { setAccessible (false); startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    ShoalsProcessor& proc;
    int k;
    std::array<float, 120> hist {};
    int head = 0;
};

//==============================================================================
// Banks: Factory and User sounds, saving, pad corners, export / import
class BanksPage : public juce::Component, private juce::Timer
{
public:
    explicit BanksPage (ShoalsProcessor&);
    ~BanksPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    bool showingUser = false;
private:
    struct BankModel : public juce::ListBoxModel
    {
        BanksPage& o;
        explicit BankModel (BanksPage& p) : o (p) {}
        int getNumRows() override;
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        void selectedRowsChanged (int) override;
        juce::String getNameForRow (int) override;
    };
    struct CellModel : public juce::ListBoxModel
    {
        BanksPage& o;
        explicit CellModel (BanksPage& p) : o (p) {}
        int getNumRows() override;
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override;
        void returnKeyPressed (int) override;
        juce::String getNameForRow (int) override;
    };
    void timerCallback() override;
    const shoals::Cell* chosenCell() const;
    int  bankCount() const;
    const std::vector<shoals::Cell>* cellsOf (int bank) const;
    void apply();
    void say (const juce::String&);
    bool confirm (juce::TextButton&, const juce::String& what);
    juce::String cornerLetterFor (const shoals::Cell&) const;

    ShoalsProcessor& proc;
    BankModel bankModel { *this };
    CellModel cellModel { *this };
    juce::ListBox bankList { "Banks", &bankModel }, cellList { "Sounds", &cellModel };
    juce::TextButton userBtn { "USER" }, factoryBtn { "FACTORY" },
                     applyBtn { "APPLY" }, saveBtn { "SAVE" }, saveNewBtn { "SAVE NEW" }, nameBtn { "NAME" },
                     resetBtn { "RESET" }, copyBtn { "COPY" }, pasteBtn { "PASTE" }, deleteBtn { "DELETE" },
                     undoBtn { "UNDO" }, cellNowBtn { "TAKE: CELL" }, exportBtn { "EXPORT" }, importBtn { "IMPORT" };
    std::array<juce::TextButton, 4> cornerBtns;
    int bank = 0, lastUserBank = 0;
    bool takeNow = false;
    std::optional<shoals::Cell> clipboard;
    juce::TextButton* armed = nullptr;
    juce::uint32 armedAt = 0;
    juce::String status;
    juce::uint32 statusAt = 0;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
class Panel : public juce::Component
{
public:
    Panel (juce::String t) : title (std::move (t)) { setTitle (title); setFocusContainerType (FocusContainerType::keyboardFocusContainer); setWantsKeyboardFocus (true); }
    std::function<void()> onClose;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey && onClose) { onClose(); return true; }
        return false;
    }
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (cardW, cardH); }
protected:
    juce::String title;
    int cardW = 560, cardH = 440;
};

class DisplayPanel : public Panel, private Settings::Listener
{
public:
    explicit DisplayPanel (Settings&);
    ~DisplayPanel() override { settings.removeListener (this); }
    void resized() override;
    void paint (juce::Graphics&) override;
    void focusFirst() { themeBox.grabKeyboardFocus(); }
    std::function<void (int)> onDisplayRate;
    int displayRate = 0;
private:
    void displaySettingsChanged() override { sync(); repaint(); }
    void sync();
    Settings& settings;
    juce::ComboBox themeBox, paletteBox, fontBox, scaleBox, rateBox;
    juce::ToggleButton styledBtn { "Styled headings" }, motionBtn { "Reduce motion" }, hintsBtn { "Show hints bar" };
    juce::TextButton closeBtn { "DONE" };
};

class HelpPanel : public Panel
{
public:
    explicit HelpPanel (Settings&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void focusFirst() { startBtn.grabKeyboardFocus(); }
private:
    Settings& settings;
    juce::ToggleButton onStartBtn { "Show this on start" };
    juce::TextButton startBtn { "START" };
};

//==============================================================================
class Content : public juce::Component, private juce::Timer, private Settings::Listener
{
public:
    Content (ShoalsProcessor&, Settings&);
    ~Content() override;
    static constexpr int baseW = 1280, baseH = 836;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void showHint (const juce::String& title, const juce::String& text);
    void announce (const juce::String& text);
    void openDisplay();
    void openHelp();
    void closePanels();
    void showTab (int);
    void showStream (int);   // -1 = All
    void loadDialog();
    void soundChanged();

private:
    void timerCallback() override;
    void displaySettingsChanged() override;
    juce::String statusText() const;

    ShoalsProcessor& proc;
    Settings& settings;

    juce::Component main;
    XYPad pad;
    MapView map;
    SpaceView space;

    // top bar
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, keepBtn { "KEEP" }, undoSoundBtn { "UNDO" },
                     loadBtn { "LOAD SAMPLE" }, banksBtn { "BANKS" }, displayBtn { "DISPLAY" }, helpBtn { "HELP" };
    juce::Label soundLabel;

    // play column
    Toggle droneT, lockLocT, lockPitchT;
    Knob xK, yK, glideK, fadeInK, fadeOutK;
    juce::TextButton backBtn { "BACK" };

    // pages
    juce::TextButton tabStreams { "STREAMS" }, tabPer { "PER STREAM" }, tabLoc { "LOCATIONS" }, tabMotion { "MOTION" },
                     tabLfo { "LFOS" }, tabSpace { "SPACE & OUT" }, tabBanks { "BANKS" };
    std::array<juce::TextButton, 10> streamTabs;      // ALL, 1..9
    Section allS { "01", "ALL STREAMS", 8, 92, 96 };
    std::array<std::unique_ptr<Section>, shoals::kStreams> streamS;
    ShapeView allShape;
    std::array<std::unique_ptr<ShapeView>, shoals::kStreams> streamShape;
    Section perS { "02", "PER STREAM", 1, 120, 96 };
    BarEditor bars;
    std::array<juce::TextButton, 4> rowBtns;
    std::array<std::unique_ptr<Knob>, 4> wanderK;
    std::array<juce::TextButton, shoals::kStreams> muteB, soloB;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> msAtt;
    juce::TextButton clearMsBtn { "CLEAR M / S" };
    Section locS { "03", "LOCATIONS", 6, 104, 96 };
    Section motionS { "04", "MOTION", 9, 96, 96 };
    Section lfoS { "05", "LFOS", 1, 100, 96 };
    struct LfoRow
    {
        std::unique_ptr<Toggle> on;
        std::unique_ptr<Choice> shape, mode;
        std::unique_ptr<Knob> rate, depth, centre, posDepth, posCentre;
        std::unique_ptr<Toggle> cont;
        std::unique_ptr<LfoTrace> trace;
    };
    std::array<LfoRow, shoals::kLfos> lfoRows;
    std::unique_ptr<Knob> smoothK;
    Section toneS { "06", "SPACE / TONE / OUT", 5, 92, 96 };
    Section multiS { "07", "MULTICHANNEL", 5, 112, 84 };
    Section fadersS { "08", "STREAM FADERS", 9, 64, 96 };
    BanksPage banks;

    Knob* waveWK = nullptr; Knob* waveDirK = nullptr; Knob* floorK = nullptr; Knob* cplVoicesK = nullptr;

    DisplayPanel displayPanel;
    HelpPanel helpPanel;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::String hintTitle, hintText, lastStatus;
    int tab = 0, streamTab = -1;
};
} // namespace shoalsui

//==============================================================================
class ShoalsEditor : public juce::AudioProcessorEditor,
                       public juce::FileDragAndDropTarget,
                       private shoalsui::Settings::Listener
{
public:
    explicit ShoalsEditor (ShoalsProcessor&);
    ~ShoalsEditor() override;

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override             { dragging = false; repaint(); }

private:
    void displaySettingsChanged() override;
    void applyScale();

    ShoalsProcessor& proc;
    juce::SharedResourcePointer<shoalsui::Settings> settings;
    shoalsui::LookAndFeel lnf;
    shoalsui::Content content;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShoalsEditor)
};
