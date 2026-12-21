#include "PluginEditor.h"

using namespace juce;

// ------------------------------------------------------------------ look and feel
MG1LookAndFeel::MG1LookAndFeel()
{
    setColour (Slider::textBoxTextColourId, ui::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::trackColourId, ui::beige);
    setColour (Slider::backgroundColourId, Colour (0xff2c2c2c));
    setColour (Label::textColourId, ui::text);
    setColour (ComboBox::backgroundColourId, Colour (0xff262626));
    setColour (ComboBox::textColourId, ui::text);
    setColour (ComboBox::outlineColourId, Colour (0xff5a5a5a));
    setColour (PopupMenu::backgroundColourId, Colour (0xff202020));
    setColour (PopupMenu::textColourId, ui::text);
    setColour (TextButton::buttonColourId, Colour (0xff2a2a2a));
    setColour (TextButton::buttonOnColourId, ui::red);
    setColour (TextButton::textColourOffId, ui::text);
    setColour (TextButton::textColourOnId, Colours::black);
}

void MG1LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                       Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s); return; }
    const float cx = (float) x + (float) w * 0.5f;
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (cx - 3.0f, (float) y, 6.0f, (float) h, 3.0f);
    g.setColour (ui::dim); g.drawLine (cx, (float) y + 2, cx, (float) (y + h) - 2, 1.0f);
    const Rectangle<float> capR (cx - 12.0f, pos - 8.0f, 24.0f, 16.0f);
    g.setColour (Colour (0xff111111)); g.fillRoundedRectangle (capR.translated (1.5f, 1.5f), 3.0f);
    g.setColour (ui::cap);            g.fillRoundedRectangle (capR, 3.0f);
    g.setColour (Colour (0xff222222)); g.drawLine (capR.getX() + 3, pos, capR.getRight() - 3, pos, 1.5f);
}

void MG1LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider&)
{
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    g.setColour (Colour (0xff060606)); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (ui::dim); g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.5f);
    const float a = start + pos * (end - start);
    g.setColour (ui::cap);
    g.drawLine (c.x, c.y, c.x + std::sin (a) * (r - 3), c.y - std::cos (a) * (r - 3), 3.0f);
}

// ------------------------------------------------------------------ switch
SwitchControl::SwitchControl (AudioProcessorValueTreeState& apvts, const String& id, int num, bool vert, bool rev)
    : param (apvts.getParameter (id)),
      attachment (*apvts.getParameter (id), [this] (float v) { index = (int) std::lround (v); repaint(); }),
      n (num), vertical (vert), reversed (rev)
{
    attachment.sendInitialUpdate();
}

int SwitchControl::positionOf (Point<float> p) const
{
    const float t = vertical ? p.y / (float) getHeight() : p.x / (float) getWidth();
    int slot = jlimit (0, n - 1, (int) (t * (float) n));
    return (vertical && reversed) ? (n - 1 - slot) : slot;
}

void SwitchControl::pick (int idx, bool begin)
{
    if (begin) attachment.beginGesture();
    attachment.setValueAsPartOfGesture ((float) idx);
}

void SwitchControl::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (b, 5.0f);
    g.setColour (ui::dim); g.drawRoundedRectangle (b, 5.0f, 1.0f);
    const int slot = (vertical && reversed) ? (n - 1 - index) : index;
    const float cell = (vertical ? b.getHeight() : b.getWidth()) / (float) n;
    Rectangle<float> c = vertical ? Rectangle<float> (b.getX() + 2, b.getY() + cell * (float) slot + 2, b.getWidth() - 4, cell - 4)
                                  : Rectangle<float> (b.getX() + cell * (float) slot + 2, b.getY() + 2, cell - 4, b.getHeight() - 4);
    g.setColour (ui::cap); g.fillRoundedRectangle (c, 4.0f);
    g.setColour (Colour (0xff222222)); g.drawRoundedRectangle (c, 4.0f, 1.0f);
}

// ------------------------------------------------------------------ editor
static void drawWave (Graphics& g, Rectangle<float> r, int type)
{
    Path p; const float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), xm = r.getCentreX();
    switch (type)
    {
        case 0: p.startNewSubPath (x0, y1); p.lineTo (xm, y0); p.lineTo (x1, y1); break;                        // triangle
        case 1: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (xm, y0); p.lineTo (xm, y1); p.lineTo (x1, y1); p.lineTo (x1, y0); break; // square
        case 2: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (x0 + 3, y0); p.lineTo (x0 + 3, y1); p.lineTo (x1, y1); break; // pulse
        case 3: p.startNewSubPath (x0, y1); p.lineTo (x1, y0); p.lineTo (x1, y1); break;                        // saw (falling in the original: drawn as ramp)
        case 4: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (xm - 2, y0); p.lineTo (xm - 2, y1); p.lineTo (xm + 2, y1); p.lineTo (xm + 2, y0); p.lineTo (x1, y0); p.lineTo (x1, y1); break; // random
        case 5: p.startNewSubPath (x0, y1); p.lineTo (xm, y0); p.lineTo (x1, y0); break;                       // contour: rise and fall
        case 6: p.startNewSubPath (x0, y1); p.lineTo (x0 + 5, y0); p.lineTo (x1 - 5, y0); p.lineTo (x1, y1); break; // sustain
        default: break;
    }
    g.strokePath (p, PathStrokeType (1.4f));
}

void MegaGammaEditor::addCaption (const String& s, Rectangle<int> r, Colour c, float size, bool tab, Colour tabCol)
{
    captions.push_back ({ s, r, c, size, tab, tabCol });
}

Slider& MegaGammaEditor::addSlider (const String& id, Rectangle<int> r, Slider::SliderStyle st)
{
    auto* s = sliders.add (new Slider (st, Slider::NoTextBox));
    s->setBounds (r);
    s->setLookAndFeel (&lnf);
    s->setPopupDisplayEnabled (true, true, this);
    s->setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (s);
    sliderAtt.add (new AudioProcessorValueTreeState::SliderAttachment (proc.apvts, id, *s));
    return *s;
}

SwitchControl& MegaGammaEditor::addSwitch (const String& id, Rectangle<int> r, int n, bool vertical, bool reversed)
{
    auto* s = switches.add (new SwitchControl (proc.apvts, id, n, vertical, reversed));
    s->setBounds (r); addAndMakeVisible (s); return *s;
}

MegaGammaEditor::MegaGammaEditor (MegaGammaProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    setSize (kWidth, kBaseHeight);

    const int top = 52;   // faceplate starts under the preset bar
    // ---- boxes (x, y, w, h) ----
    const Rectangle<int> rWave { 172, top + 4, 178, 176 }, rMod { 16, top + 192, 334, 216 },
        rTs1 { 360, top + 4, 236, 176 }, rTs2 { 360, top + 192, 236, 216 }, rCon { 606, top + 4, 300, 176 },
        rFil { 606, top + 192, 300, 216 }, rMix { 916, top + 192, 268, 216 };
    boxes = { { rWave, ui::beige, "" }, { rMod, ui::beige, "MODULATION" }, { rTs1, ui::red, "TONE SOURCE ONE" }, { rTs2, ui::red, "TONE SOURCE TWO" },
              { rCon, ui::beige, "CONTOUR" }, { rFil, ui::blue, "FILTER" }, { rMix, ui::beige, "MIXER" } };

    // ---- tuning knobs + master volume ----
    auto knob = [&] (const String& id, Rectangle<int> r) { auto& s = addSlider (id, r, Slider::RotaryVerticalDrag);
        s.setRotaryParameters (-2.4f, 2.4f, true); s.setDoubleClickReturnValue (true, 0.0); return &s; };
    knob ("tsTune", { 24, top + 40, 64, 64 });
    knob ("polyTune", { 98, top + 40, 64, 64 });
    auto* vol = knob ("volume", { 1000, top + 52, 96, 96 }); vol->setDoubleClickReturnValue (true, 7.5);
    addCaption ("TUNING", { 24, top + 8, 138, 14 }, ui::dim, 11);
    addCaption ("TONE\nSOURCES", { 20, top + 108, 72, 28 }, ui::text);
    addCaption ("POLY-\nPHONY", { 94, top + 108, 72, 28 }, ui::text);
    addCaption ("MASTER VOLUME", { 960, top + 22, 176, 16 }, ui::text, 11);
    addCaption ("MIN", { 966, top + 142, 40, 14 }, ui::dim); addCaption ("MAX", { 1086, top + 142, 40, 14 }, ui::dim);
    addCaption ("MegaGamma-1", { 24, top + 146, 140, 26 }, ui::text, 20);
    addCaption ("PLEXIS Labs", { 24, top + 172, 140, 12 }, ui::dim, 10);

    // ---- LFO wave + auto trigger ----
    addSwitch ("lfoWave", { 192, top + 40, 138, 24 }, 3, false);
    icons.push_back ({ { 200, top + 68, 26, 12 }, 0 }); icons.push_back ({ { 246, top + 68, 26, 12 }, 1 }); icons.push_back ({ { 296, top + 68, 26, 12 }, 4 });
    addCaption ("TRIANGLE", { 188, top + 82, 54, 12 }, ui::dim, 8); addCaption ("SQUARE", { 242, top + 82, 42, 12 }, ui::dim, 8); addCaption ("RANDOM", { 290, top + 82, 48, 12 }, ui::dim, 8);
    addCaption ("WAVE SHAPE", { 192, top + 98, 138, 14 }, ui::text);
    addSwitch ("autoTrigger", { 222, top + 126, 78, 22 }, 2, false);
    addCaption ("OUT", { 182, top + 128, 36, 14 }, ui::text); addCaption ("IN", { 304, top + 128, 36, 14 }, ui::text);
    addCaption ("AUTO CONTOUR TRIGGER", { 178, top + 156, 166, 16 }, Colours::black, 9, true, ui::beige);

    // ---- modulation sliders ----
    const int sy = top + 224, sh = 120;
    struct S { const char* id; int x; const char* cap; Colour tab; };
    const S ms[] = { { "tsMod", 52, "TONE\nSOURCES", ui::red }, { "filterMod", 132, "FILTER", ui::blue }, { "glide", 212, "KEYBOARD\nGLIDE", {} }, { "lfoRate", 292, "RATE", {} } };
    for (auto& m : ms)
    {
        addSlider (m.id, { m.x - 14, sy, 28, sh });
        const bool tab = m.tab != Colour();
        addCaption (m.cap, { m.x - 34, sy + sh + 8, 68, 28 }, tab ? Colours::white : ui::text, 9, tab, m.tab);
    }
    scales.push_back ({ { 26, sy, 16, sh }, 0 }); scales.push_back ({ { 108, sy, 0, 0 }, 9 });
    addCaption ("SLOW", { 232, sy - 2, 36, 12 }, ui::dim, 8); addCaption ("FAST", { 232, sy + sh - 10, 36, 12 }, ui::dim, 8);
    addCaption ("5", { 272, sy - 6, 12, 12 }, ui::dim, 8); addCaption ("1", { 272, sy + sh - 6, 12, 12 }, ui::dim, 8);
    addCaption ("FAST", { 306, sy - 2, 34, 12 }, ui::dim, 8); addCaption ("SLOW", { 306, sy + sh - 10, 34, 12 }, ui::dim, 8);
    ledRect = { 318, sy + 50, 16, 16 };

    // ---- tone source one ----
    addSwitch ("sync", { 380, top + 40, 56, 22 }, 2, false);
    addCaption ("OUT", { 368, top + 64, 32, 12 }, ui::text, 9); addCaption ("IN", { 418, top + 64, 28, 12 }, ui::text, 9);
    addCaption ("SYNC 2>1", { 372, top + 80, 80, 14 }, ui::text);
    addSwitch ("ts1Oct", { 490, top + 30, 26, 76 }, 3, true, true);
    addCaption ("-2", { 466, top + 38, 20, 12 }, ui::text, 9); addCaption ("-1", { 466, top + 62, 20, 12 }, ui::text, 9); addCaption ("0", { 466, top + 86, 20, 12 }, ui::text, 9);
    addCaption ("OCTAVE", { 462, top + 112, 78, 14 }, ui::text);
    addSwitch ("ts1Wave", { 546, top + 40, 44, 22 }, 2, false);
    icons.push_back ({ { 548, top + 68, 16, 12 }, 3 }); icons.push_back ({ { 570, top + 68, 16, 12 }, 1 });
    addCaption ("WAVE SHAPE", { 530, top + 86, 64, 26 }, ui::text, 9);

    // ---- tone source two ----
    addSlider ("detune", { 378, top + 224, 28, 120 });
    scales.push_back ({ { 408, top + 224, 0, 0 }, 8 });
    addCaption ("+2", { 408, top + 218, 22, 12 }, ui::dim, 9); addCaption ("0", { 408, top + 278, 22, 12 }, ui::dim, 9); addCaption ("-2", { 408, top + 338, 22, 12 }, ui::dim, 9);
    addCaption ("DETUNE", { 366, top + 352, 70, 14 }, ui::text);
    addSwitch ("ts2Oct", { 490, top + 230, 26, 76 }, 3, true, true);
    addCaption ("-1", { 466, top + 238, 20, 12 }, ui::text, 9); addCaption ("0", { 466, top + 262, 20, 12 }, ui::text, 9); addCaption ("+1", { 464, top + 286, 22, 12 }, ui::text, 9);
    addCaption ("OCTAVE", { 462, top + 312, 78, 14 }, ui::text);
    addSwitch ("ts2Wave", { 546, top + 240, 44, 22 }, 2, false);
    icons.push_back ({ { 548, top + 268, 16, 12 }, 3 }); icons.push_back ({ { 570, top + 268, 16, 12 }, 2 });
    addCaption ("WAVE SHAPE", { 530, top + 286, 64, 26 }, ui::text, 9);

    // ---- contour ----
    addSwitch ("sustain", { 624, top + 24, 64, 22 }, 2, false);
    icons.push_back ({ { 628, top + 11, 26, 12 }, 5 }); icons.push_back ({ { 662, top + 11, 26, 12 }, 6 });
    addCaption ("OUT", { 620, top + 48, 36, 12 }, ui::text, 9); addCaption ("IN", { 660, top + 48, 28, 12 }, ui::text, 9);
    addCaption ("SUSTAIN", { 618, top + 62, 80, 14 }, ui::text);
    addCaption ("CONTOURED", { 612, top + 84, 66, 12 }, ui::text, 8); addCaption ("CONTINUOUS", { 690, top + 84, 70, 12 }, ui::text, 8);
    addSwitch ("vcaMode", { 632, top + 98, 104, 22 }, 3, false);
    addCaption ("KEYED", { 662, top + 122, 44, 12 }, ui::text, 8);
    addCaption ("TONE SOURCES", { 628, top + 138, 100, 16 }, Colours::white, 9, true, ui::red);
    addSlider ("rise", { 790, top + 22, 28, 92 }); addSlider ("fall", { 850, top + 22, 28, 92 });
    addCaption ("RISE TIME", { 774, top + 120, 60, 14 }, ui::text, 9); addCaption ("FALL TIME", { 834, top + 120, 60, 14 }, ui::text, 9);
    addCaption ("SLOW", { 752, top + 16, 34, 12 }, ui::dim, 8); addCaption ("FAST", { 752, top + 104, 34, 12 }, ui::dim, 8);

    // ---- filter ----
    addSwitch ("tracking", { 630, top + 250, 96, 22 }, 3, false);
    addCaption ("OUT", { 622, top + 276, 34, 12 }, ui::text, 8); addCaption ("1/2", { 656, top + 276, 34, 12 }, ui::text, 8); addCaption ("FULL", { 694, top + 276, 36, 12 }, ui::text, 8);
    addCaption ("KEYBOARD\nTRACKING", { 624, top + 296, 108, 28 }, ui::text, 9);
    const S fs[] = { { "cutoff", 770, "CUTOFF\nFREQ", {} }, { "peakEmph", 826, "PEAK\nEMPH", {} }, { "contouredCutoff", 882, "CONTOURED\nCUTOFF", ui::blue } };
    for (auto& f : fs)
    {
        addSlider (f.id, { f.x - 14, sy, 28, sh });
        const bool tab = f.tab != Colour();
        addCaption (f.cap, { f.x - 27, sy + sh + 8, 54, 28 }, tab ? Colours::white : ui::text, 8, tab, f.tab);
    }
    scales.push_back ({ { 896, sy, 0, 0 }, 6 });
    addCaption ("MAX", { 745, sy - 18, 30, 12 }, ui::dim, 8); addCaption ("MIN", { 745, sy + sh + 2, 30, 12 }, ui::dim, 8);

    // ---- mixer ----
    const S mx[] = { { "mixTone1", 950, "TONE\nONE", ui::red }, { "mixTone2", 1003, "TONE\nTWO", ui::red }, { "mixNoise", 1056, "NOISE", {} },
                     { "mixBell", 1109, "BELL\nTONE", {} }, { "mixPoly", 1162, "POLY-\nPHONY", {} } };
    for (auto& m : mx)
    {
        addSlider (m.id, { m.x - 13, sy, 26, sh });
        const bool tab = m.tab != Colour();
        addCaption (m.cap, { m.x - 25, sy + sh + 8, 50, 28 }, tab ? Colours::white : ui::text, 8, tab, m.tab);
    }
    addCaption ("MAX", { 922, sy - 18, 30, 12 }, ui::dim, 8); addCaption ("MIN", { 922, sy + sh + 2, 30, 12 }, ui::dim, 8);

    // ---- preset bar ----
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &initBtn, &optionsBtn, &serviceBtn }) { addAndMakeVisible (b); b->setLookAndFeel (&lnf); }
    addAndMakeVisible (presetBox); presetBox.setLookAndFeel (&lnf); presetBox.setTextWhenNothingSelected ("Presets");
    prevBtn.setBounds (330, 8, 28, 26); presetBox.setBounds (362, 8, 300, 26); nextBtn.setBounds (666, 8, 28, 26);
    saveBtn.setBounds (704, 8, 60, 26); initBtn.setBounds (770, 8, 50, 26);
    optionsBtn.setBounds (1010, 8, 84, 26); serviceBtn.setBounds (1100, 8, 84, 26);
    optionsBtn.setClickingTogglesState (true); serviceBtn.setClickingTogglesState (true);
    prevBtn.onClick = [this] { stepPreset (-1); }; nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this] { promptSave(); };
    initBtn.onClick = [this] { proc.resetAllToDefault (false); proc.setCurrentPresetName ("Init"); refreshPresetMenu(); };
    presetBox.onChange = [this] { applyPreset (presetBox.getSelectedId()); };
    optionsBtn.onClick = [this] { setDrawer (optionsBtn.getToggleState(), showService); };
    serviceBtn.onClick = [this] { setDrawer (showOptions, serviceBtn.getToggleState()); };
    refreshPresetMenu();

    // ---- keyboard: F2..C5 (32 keys) ----
    keyboard.setLookAndFeel (&lnf);
    keyboard.setAvailableRange (mg::kLowNote, mg::kHighNote);
    keyboard.setOctaveForMiddleC (4);   // MIDI 41..72 = F2..C5
    keyboard.setKeyWidth (60.0f);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setLowestVisibleKey (mg::kLowNote);
    keyboard.setBounds (30, top + 424, 1140, 116);
    addAndMakeVisible (keyboard);

    layoutDrawer();
    startTimerHz (20);
}

MegaGammaEditor::~MegaGammaEditor()
{
    setLookAndFeel (nullptr);
    for (auto* s : sliders) s->setLookAndFeel (nullptr);
    for (auto* c : { (Component*) &prevBtn, (Component*) &nextBtn, (Component*) &saveBtn, (Component*) &initBtn, (Component*) &optionsBtn, (Component*) &serviceBtn, (Component*) &presetBox, (Component*) &keyboard, (Component*) &resetBtn })
        c->setLookAndFeel (nullptr);
    for (auto* c : drawerControls) c->setLookAndFeel (nullptr);
    for (auto* c : drawerCombos) c->setLookAndFeel (nullptr);
}

void MegaGammaEditor::timerCallback()
{
    const bool l = proc.lfoLed.load();
    if (l != ledOn) { ledOn = l; repaint (ledRect.expanded (4)); }
    if (proc.currentPresetName() != presetBox.getText() && presetBox.getSelectedId() == 0) presetBox.setText (proc.currentPresetName(), dontSendNotification);
}

// ------------------------------------------------------------------ presets
void MegaGammaEditor::refreshPresetMenu()
{
    presetBox.clear (dontSendNotification);
    presetBox.addSectionHeading ("Factory");
    for (int i = 0; i < proc.numFactoryPresets(); ++i) presetBox.addItem (proc.factoryName (i), i + 1);
    const auto users = proc.userPresetNames();
    if (users.size() > 0) { presetBox.addSectionHeading ("User"); for (int i = 0; i < users.size(); ++i) presetBox.addItem (users[i], 1000 + i); }
    const auto cur = proc.currentPresetName();
    int id = 0;
    for (int i = 0; i < proc.numFactoryPresets(); ++i) if (proc.factoryName (i) == cur) id = i + 1;
    for (int i = 0; i < users.size(); ++i) if (users[i] == cur) id = 1000 + i;
    if (id != 0) presetBox.setSelectedId (id, dontSendNotification); else presetBox.setText (cur, dontSendNotification);
    lastPresetId = id;
}

void MegaGammaEditor::applyPreset (int id)
{
    if (id <= 0) return;
    if (id < 1000) proc.loadFactoryPreset (id - 1);
    else { const auto users = proc.userPresetNames(); if (id - 1000 < users.size()) proc.loadUserPreset (users[id - 1000]); }
    lastPresetId = id;
}

void MegaGammaEditor::stepPreset (int delta)
{
    const int n = proc.numFactoryPresets();
    int cur = (lastPresetId >= 1 && lastPresetId <= n) ? lastPresetId - 1 : -1;
    cur = (cur + delta + n) % n;
    presetBox.setSelectedId (cur + 1, sendNotification);
}

void MegaGammaEditor::promptSave()
{
    auto* aw = new AlertWindow ("Save preset", "Preset name:", MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", proc.currentPresetName() == "Init" ? String() : proc.currentPresetName());
    aw->addButton ("Save", 1, KeyPress (KeyPress::returnKey)); aw->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    aw->enterModalState (true, ModalCallbackFunction::create ([this, aw] (int r)
    {
        if (r == 1) { proc.saveUserPreset (aw->getTextEditorContents ("name")); refreshPresetMenu(); }
        delete aw;
    }), false);
}

// ------------------------------------------------------------------ drawer (options + service)
void MegaGammaEditor::setDrawer (bool options, bool service)
{
    showOptions = options; showService = service;
    optionsBtn.setToggleState (options, dontSendNotification); serviceBtn.setToggleState (service, dontSendNotification);
    setSize (kWidth, kBaseHeight + ((options || service) ? kDrawerHeight : 0));
    for (auto* c : drawerControls) c->setVisible (false);
    for (auto* l : drawerLabels) l->setVisible (false);
    for (auto* c : drawerCombos) c->setVisible (false);
    resetBtn.setVisible (service);
    // visibility by owner area
    for (auto* c : drawerControls) c->setVisible ((c->getProperties()["area"] == "options" && options) || (c->getProperties()["area"] == "service" && service));
    for (auto* l : drawerLabels)   l->setVisible ((l->getProperties()["area"] == "options" && options) || (l->getProperties()["area"] == "service" && service));
    for (auto* c : drawerCombos)   c->setVisible (options);
    repaint();
}

void MegaGammaEditor::layoutDrawer()
{
    const int y0 = kBaseHeight + 34;
    optionsArea = { 16, kBaseHeight + 4, 396, kDrawerHeight - 8 };
    serviceArea = { 424, kBaseHeight + 4, 760, kDrawerHeight - 8 };
    auto add = [&] (const char* id, int col, int row, int colW, int x0, const char* area)
    {
        const pid::Spec* spec = nullptr; for (auto& s : pid::all()) if (std::strcmp (s.id, id) == 0) spec = &s;
        auto* lab = drawerLabels.add (new Label ({}, spec->name));
        lab->setFont (FontOptions (11.0f)); lab->setColour (Label::textColourId, ui::text); lab->getProperties().set ("area", area);
        lab->setBounds (x0 + col * colW, y0 + row * 24, 162, 22); addAndMakeVisible (lab);
        if (spec->kind == pid::Kind::Choice)
        {
            auto* cb = drawerCombos.add (new ComboBox()); cb->setLookAndFeel (&lnf);
            int i = 1; for (auto& c : StringArray::fromTokens (spec->choices, "|", "")) cb->addItem (c, i++);
            cb->setBounds (x0 + col * colW + 166, y0 + row * 24, 150, 22); addAndMakeVisible (cb);
            comboAtt.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, id, *cb));
            return;
        }
        auto* s = new Slider (Slider::LinearHorizontal, Slider::TextBoxRight);
        s->setLookAndFeel (&lnf); s->setTextBoxStyle (Slider::TextBoxRight, false, 64, 20);
        s->getProperties().set ("area", area);
        s->setBounds (x0 + col * colW + 166, y0 + row * 24, colW - 170, 22); addAndMakeVisible (s);
        drawerControls.add (s);
        sliderAtt.add (new AudioProcessorValueTreeState::SliderAttachment (proc.apvts, id, *s));
        s->setDoubleClickReturnValue (true, spec->def);
        s->setNumDecimalPlacesToDisplay (spec->step < 0.01f ? 4 : (spec->step < 1.0f ? 2 : 0));
    };
    int r = 0;
    for (const char* id : { "ageYear", "masterTune", "velocity", "wheelPitch", "wheelFilter", "bendRange", "outOfRange" }) add (id, 0, r++, 396, 16, "options");
    const char* sv[] = { "svPolyA", "svHiEnd", "svLowEnd", "svTs1Ref", "svTs2Ref", "svTs1Scale", "svTs2Scale", "svTs1Hi", "svTs2Hi", "svDuty", "svCentre", "svFScale", "svKmax", "svVcaBal" };
    r = 0; for (int i = 0; i < 14; ++i) { add (sv[i], i / 7, i % 7, 380, 424, "service"); }
    addAndMakeVisible (resetBtn); resetBtn.setLookAndFeel (&lnf);
    resetBtn.setBounds (serviceArea.getRight() - 150, kBaseHeight + 8, 146, 22);
    resetBtn.onClick = [this]
    {
        for (const auto& s : pid::all()) if (pid::isService (s.id))
            if (auto* p = proc.apvts.getParameter (s.id)) p->setValueNotifyingHost (p->convertTo0to1 (s.def));
    };
    setDrawer (false, false);
}

// ------------------------------------------------------------------ painting
void MegaGammaEditor::paint (Graphics& g)
{
    g.fillAll (ui::panel);
    g.setColour (Colour (0xff0d0d0d)); g.fillRect (0, 0, getWidth(), 42);
    g.setColour (ui::text); g.setFont (FontOptions (18.0f, Font::bold));
    g.drawText ("MegaGamma-1", 16, 8, 170, 26, Justification::centredLeft);
    g.setColour (ui::dim); g.setFont (FontOptions (10.0f));
    g.drawText ("PLEXIS Labs", 16, 28, 120, 12, Justification::centredLeft);
    g.drawText ("PRESET", 292, 8, 36, 26, Justification::centredRight);

    // frame around the faceplate
    g.setColour (Colour (0xff3a3a3a)); g.drawRect (Rectangle<int> (8, 46, kWidth - 16, 584), 1);

    for (auto& b : boxes)
    {
        g.setColour (b.c); g.drawRoundedRectangle (b.r.toFloat(), 8.0f, 2.0f);
        if (b.title.isNotEmpty())
        {
            const auto bar = Rectangle<int> (b.r.getX() + 2, b.r.getBottom() - 20, b.r.getWidth() - 4, 18);
            g.setColour (b.c); g.fillRoundedRectangle (bar.toFloat(), 4.0f);
            g.setColour (Colours::black); g.setFont (FontOptions (11.5f, Font::bold));
            g.drawText (b.title, bar, Justification::centred);
        }
    }
    // scales
    const int top = 52, sy = top + 224, sh = 120;
    g.setFont (FontOptions (9.0f));
    auto scale10 = [&] (int xRight, int y, int h, Colour c)
    {
        g.setColour (c);
        for (int i = 0; i <= 5; ++i)
        {
            const int yy = y + h - (int) ((float) h * (float) i / 5.0f);
            g.drawText (String (i * 2), xRight - 14, yy - 6, 14, 12, Justification::centredRight);
            g.drawLine ((float) xRight + 2, (float) yy, (float) xRight + 7, (float) yy, 1.0f);
        }
    };
    scale10 (44, sy, sh, ui::dim);          // modulation: tone sources
    scale10 (126, sy, sh, ui::dim);         // modulation: filter
    scale10 (896, sy, sh, ui::dim);         // filter: contoured cutoff
    scale10 (888, top + 22, 92, ui::dim);  // contour: fall
    scale10 (1138, sy, sh, ui::dim);        // mixer
    // detune scale ticks
    g.setColour (ui::dim);
    for (int i = 0; i <= 4; ++i) g.drawLine (410.0f, (float) (sy + i * sh / 4), 416.0f, (float) (sy + i * sh / 4), 1.0f);
    // icons
    g.setColour (ui::text);
    for (auto& ic : icons) drawWave (g, ic.r.toFloat(), ic.type);
    // captions
    for (auto& c : captions)
    {
        if (c.tab) { g.setColour (c.tabCol); g.fillRoundedRectangle (c.r.toFloat(), 3.0f); }
        g.setColour (c.c);
        g.setFont (FontOptions (c.size, c.size >= 18.0f ? Font::bold : Font::plain));
        g.drawFittedText (c.s, c.r, Justification::centred, 2, 1.0f);
    }
    // LFO led
    g.setColour (ledOn ? Colour (0xffff4040) : Colour (0xff3a1a1a)); g.fillEllipse (ledRect.toFloat());
    g.setColour (ui::dim); g.drawEllipse (ledRect.toFloat(), 1.0f);

    // drawer
    if (showOptions || showService)
    {
        g.setColour (Colour (0xff101010)); g.fillRect (0, kBaseHeight - 4, getWidth(), kDrawerHeight + 4);
        g.setFont (FontOptions (12.0f, Font::bold));
        if (showOptions)
        {
            g.setColour (ui::beige); g.drawRoundedRectangle (optionsArea.toFloat(), 6.0f, 1.5f);
            g.drawText ("OFF-FACEPLATE OPTIONS (not on the original)", optionsArea.getX() + 8, optionsArea.getY() + 6, 380, 18, Justification::centredLeft);
        }
        if (showService)
        {
            g.setColour (ui::blue); g.drawRoundedRectangle (serviceArea.toFloat(), 6.0f, 1.5f);
            g.drawText ("SERVICE - trimmers (defaults = nominal values of the service manual)", serviceArea.getX() + 8, serviceArea.getY() + 6, 540, 18, Justification::centredLeft);
        }
    }
}
