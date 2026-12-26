#include "FrontPanel.h"

namespace
{
const juce::Colour cream { 0xffcfc8b8 }, writeRed { 0xffc4512b };
const auto minus = juce::String::fromUTF8 ("\xe2\x88\x92");

struct Section { const char* name; int x, width; };
constexpr Section sections[] { { "Input", 78, 205 }, { "Headroom", 283, 109 }, { "Programmer", 392, 336 }, { "Regeneration", 728, 350 },
                               { "Modulation", 1078, 300 }, { "Effect", 1378, 116 }, { "Output", 1494, 148 } };
const juce::Rectangle<int> optionStrip { 78, 456, 1564, 122 };
}

FrontPanel::FrontPanel (RackDelayProcessor& p)
    : processor (p), presets (p.getPresets()), presetBar (presets),
      inputAttenuator (p.getParameterById ("inputAttenuator"), "Attenuator", { "+4", minus + "10", minus + "30" }, "Input range in dBm: +4 for studio level, -30 for instruments. Lower ranges drive the preamp harder."),
      lowFilter (p.getParameterById ("lowFilter"), "Low, Hz", { "Flat", "125", "250", "500" }, "Removes bass from the delayed sound, more with every repeat."),
      highFilter (p.getParameterById ("highFilter"), "High, Hz", { "Flat", "8k", "4k", "2k" }, "Removes treble from the delayed sound, more with every repeat."),
      waveform (p.getParameterById ("waveform"), "Wave", { "/\\", "[]", "Rnd", "Env" }, "What moves the delay time: triangle, square, random, or the level of your playing."),
      outputAttenuator (p.getParameterById ("outputAttenuator"), "Attenuator", { "+4", minus + "10", minus + "20" }, "Output range in dBm."),
      inputLevel (p.getParameterById ("inputLevel"), "Level", 38.0f, "Preamp gain. 5 is unity on the +4 range."),
      feedback (p.getParameterById ("feedback"), "Feedback", 38.0f, "Number of repeats. From about 7 the delay oscillates by itself."),
      intensity (p.getParameterById ("intensity"), "Intensity", 32.0f, "Depth of the modulation."),
      frequency (p.getParameterById ("frequency"), "Frequency", 32.0f, "Speed of the modulation, from ten seconds a cycle to 16 a second. Not used by Env."),
      balance (p.getParameterById ("balance"), "Balance", 34.0f, "0 is direct sound only, 10 is effect only."),
      display (p.getParameterById ("delayTime"), "Drag or scroll to set the delay time, double-click to type it. A dot after the program number means it has been changed."),
      write ("Write", writeRed, "Save the current settings as a preset."),
      program ("Program", cream, "When lit, Down and Up choose programs. Otherwise they set the delay time, or the note length when synced."),
      down ("Down", cream, "Shorter delay time, or previous program. Hold to repeat."),
      up ("Up", cream, "Longer delay time, or next program. Hold to repeat."),
      feedbackInvert ("Inv", cream, "Inverts the repeats. Gives short delays a hollow character."),
      hold ("Hold", cream, "Loops the last 1.023 seconds without any loss. You can play over it."),
      outputInvert ("Inv", cream, "Inverts the effect in the +Mix output."),
      bypass ("Bypass", cream, "Direct sound only, still through the preamp."),
      preamp ("Preamp", { { "Off", "Clean input at fixed gain.", 48 }, { "Original", "The original circuit: clean, then hard clipping.", 82 }, { "Warm Drive", "Extra: smooth, gradual saturation.", 100 } }),
      converter ("Converter", { { "Original", "The original 12-bit converter with its range switch.", 82 }, { "Clean", "Extra: no conversion noise.", 64 } }),
      outputMode ("Output mode", { { "Stereo", "A separate delay for each channel.", 70 }, { "Mono", "The same mix on both sides.", 62 }, { "Direct / +Mix", "Direct left, mix right. Safe in mono.", 110 }, { "+Mix / " + minus + "Mix", "The widest sound. The effect disappears in mono.", 110 } }),
      timeMode ("Time", { { "ms", "Delay time in milliseconds, as on the hardware.", 46 }, { "Host", "Follows the song's tempo.", 56 }, { "Tap", "Follows the tapped tempo.", 50 } }),
      note ("Note", { { "", "Note length for Host and Tap. It is halved when it would be longer than 1023 ms.", 112, KeyRow::Look::menu } }),
      tap ("", { { "Tap", "Tap the beat here, at least twice.", 56, KeyRow::Look::momentary } }),
      tempo (p.getParameterById (params::tapTempoId), "BPM", "Tempo for Tap. Drag, or double-click to type."),
      trim (p.getParameterById ("outputTrim"), "Trim", "Output level after everything else. Double-click to type.")
{
    addAndMakeVisible (backdrop);
    for (auto* c : std::initializer_list<juce::Component*> { &presetBar, &inputAttenuator, &inputLevel, &headroom, &display, &write, &program, &down, &up, &feedback, &lowFilter, &highFilter,
                                                             &feedbackInvert, &hold, &waveform, &intensity, &frequency, &rateLed, &balance, &outputAttenuator, &outputInvert, &bypass,
                                                             &preamp, &converter, &outputMode, &timeMode, &note, &tap, &tempo, &trim })
        addAndMakeVisible (c);

    feedbackInvert.attach (p.getParameterById ("feedbackInvert"));
    hold.attach (p.getParameterById ("hold"));
    outputInvert.attach (p.getParameterById ("outputInvert"));
    bypass.attach (p.getParameterById ("effectBypass"));

    write.onClick = [this] { presetBar.save(); };
    program.setLed (false);
    program.onClick = [this] { programSelected = ! programSelected; program.setLed (programSelected); };
    down.setRepeating();
    up.setRepeating();
    down.onClick = [this] { upOrDown (-1); };
    up.onClick = [this] { upOrDown (1); };

    preamp.onChoose = [this] (int i) { choose ("preampOn", i > 0 ? 1 : 0); if (i > 0) choose ("preampMode", i - 1); };
    converter.onChoose = [this] (int i) { choose ("converter", i); };
    outputMode.onChoose = [this] (int i) { choose ("outputMode", i); };
    timeMode.onChoose = [this] (int i) { choose ("timeMode", i); };
    note.onChoose = [this] (int)
    {
        juce::PopupMenu menu;
        const juce::Component::SafePointer<FrontPanel> safe (this);
        for (int i = 0; i < static_cast<int> (rackdelay::noteLengths.size()); ++i)
            menu.addItem (rackdelay::noteLengths[static_cast<size_t> (i)].name, true, i == index ("syncNote"), [safe, i] { if (safe != nullptr) { safe->choose ("syncNote", i); } });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (note));
    };
    tap.onChoose = [this] (int)
    {
        choose (params::tapId, 1 - index (params::tapId));
        if (index ("timeMode") != static_cast<int> (params::TimeMode::tapTempo))
            choose ("timeMode", static_cast<int> (params::TimeMode::tapTempo));
    };

    setSize (width, height);
    refreshOptions();
    processor.takeHeadroomDb(); // peaks from before the window opened
    startTimerHz (60);
}

void FrontPanel::resized()
{
    backdrop.setBounds (getLocalBounds());
    presetBar.setBounds (1010, 27, 632, 40);

    inputAttenuator.setTopLeftPosition (92, 136);
    inputLevel.centreAt (222, 230);
    headroom.setBounds (294, 124, 92, 280);
    display.setBounds (400, 104, 322, 160);
    int x = 404;
    for (auto* b : { &write, &program, &down, &up })
    {
        b->setBounds (x, 290, 78, 86);
        x += 79;
    }
    feedback.centreAt (790, 230);
    lowFilter.setTopLeftPosition (856, 136);
    highFilter.setTopLeftPosition (936, 136);
    feedbackInvert.setBounds (1010, 144, 60, 86);
    hold.setBounds (1010, 290, 60, 86);
    waveform.setTopLeftPosition (1090, 136);
    intensity.centreAt (1222, 230);
    frequency.centreAt (1322, 230);
    rateLed.setBounds (1305, 128, 34, 34);
    balance.centreAt (1436, 230);
    outputAttenuator.setTopLeftPosition (1498, 136);
    outputInvert.setBounds (1582, 144, 60, 86);
    bypass.setBounds (1580, 290, 64, 86);

    const int y = optionStrip.getY() + 25;
    x = 280;
    const auto place = [&] (juce::Component& c, int w, int gap) { c.setBounds (x, y, w, KeyRow::labelHeight + 44); x += w + gap; };
    place (preamp, preamp.getPreferredWidth(), 20);
    place (converter, converter.getPreferredWidth(), 20);
    place (outputMode, outputMode.getPreferredWidth(), 20);
    place (timeMode, timeMode.getPreferredWidth(), 6);
    place (note, note.getPreferredWidth(), 6);
    place (tap, tap.getPreferredWidth(), 0);
    place (tempo, 74, 20);
    place (trim, 82, 0);
}

int FrontPanel::index (const char* id) const
{
    const auto& p = processor.getParameterById (id);
    return juce::roundToInt (p.convertFrom0to1 (p.getValue()));
}

void FrontPanel::choose (const char* id, int value)
{
    auto& p = processor.getParameterById (id);
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 (static_cast<float> (value)));
    p.endChangeGesture();
    refreshOptions();
}

void FrontPanel::upOrDown (int direction)
{
    if (programSelected)
        presets.step (direction);
    else if (index ("timeMode") != 0) // longer notes come first in the list
        choose ("syncNote", juce::jlimit (0, static_cast<int> (rackdelay::noteLengths.size()) - 1, index ("syncNote") - direction));
    else
        choose ("delayTime", juce::jlimit (0, rackdelay::hw::maxDelayMs, index ("delayTime") + direction));
}

void FrontPanel::refreshOptions()
{
    preamp.show (index ("preampOn") == 0 ? 0 : 1 + index ("preampMode"));
    converter.show (index ("converter"));
    outputMode.show (index ("outputMode"));
    const int mode = index ("timeMode");
    timeMode.show (mode);

    note.setItemText (rackdelay::noteLengths[static_cast<size_t> (index ("syncNote"))].name);
    note.setAlpha (mode == 0 ? 0.65f : 1.0f);
    const bool shortened = mode != 0 && processor.isSyncNoteShortened();
    note.setLabel (shortened ? "Note (halved)" : "Note", shortened);
    tap.clear();
    tempo.setAlpha (mode == 0 ? 0.65f : 1.0f);
    const double host = processor.getHostBpm();
    tempo.setOverride (mode == static_cast<int> (params::TimeMode::hostSync) ? (host > 0.0 ? juce::String (host, 1) : juce::String()) : juce::String());

    const int current = presets.getCurrentIndex();
    display.setEditable (mode == 0);
    display.show (current >= 0 && current < 99 ? current + 1 : 0, presets.isModified(), delayToShow());
}

int FrontPanel::delayToShow() const
{
    if (index ("timeMode") == 0)
        return index ("delayTime");
    const float synced = processor.getDelayMs(); // 0 until audio runs
    return synced > 0.0f ? juce::roundToInt (synced) : -1;
}

void FrontPanel::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    headroom.update (processor.takeHeadroomDb(), juce::jlimit (0.0f, 0.5f, static_cast<float> (now - lastTime)));
    lastTime = now;
    rateLed.set (processor.isModulationLedOn() && index ("waveform") != static_cast<int> (rackdelay::Waveform::envelope));

    if (++slowTick % 5 == 0)
        refreshOptions();
    else
        display.showTime (delayToShow());
}

void FrontPanel::Backdrop::paint (juce::Graphics& g)
{
    const auto whole = getLocalBounds().toFloat();
    g.fillAll (juce::Colour (0xff0b0b0c));
    const auto plate = whole.reduced (10.0f);
    juce::ColourGradient metal (juce::Colour (0xff37383c), plate.getTopLeft(), juce::Colour (0xff1f2022), plate.getBottomLeft(), false);
    metal.addColour (0.06, juce::Colour (0xff292a2d));
    g.setGradientFill (metal);
    g.fillRoundedRectangle (plate, 5.0f);

    juce::Random random (64); // brushed finish, the same every time
    for (float x = plate.getX() + 4.0f; x < plate.getRight() - 4.0f; x += 1.0f)
    {
        const float a = random.nextFloat();
        g.setColour ((a > 0.5f ? juce::Colours::white : juce::Colours::black).withAlpha (std::abs (a - 0.5f) * 0.07f));
        g.fillRect (x, plate.getY() + 1.0f, 1.0f, plate.getHeight() - 2.0f);
    }
    g.setColour (juce::Colour (0xff6b6c70));
    g.fillRect (plate.getX() + 4.0f, plate.getY(), plate.getWidth() - 8.0f, 1.2f);

    for (float x : { 38.0f, whole.getWidth() - 38.0f })
        for (float y : { 66.0f, whole.getHeight() - 66.0f })
        {
            const juce::Point<float> c (x, y);
            g.setColour (juce::Colour (0xff050505));
            g.fillRoundedRectangle (juce::Rectangle<float> (32.0f, 21.0f).withCentre (c), 10.5f);
            const auto head = juce::Rectangle<float> (23.0f, 23.0f).withCentre (c);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff747477), head.getTopLeft(), juce::Colour (0xff2c2c2e), head.getBottomLeft(), false));
            g.fillEllipse (head);
            g.setColour (juce::Colour (0xff111111));
            g.drawLine (x - 6.0f, y - 3.0f, x + 6.0f, y + 3.0f, 2.6f);
            g.drawLine (x + 3.0f, y - 6.0f, x - 3.0f, y + 6.0f, 2.6f);
        }

    g.setColour (theme::ink);
    g.setFont (theme::bold (32.0f));
    g.drawText ("RackDelay 64", 78, 26, 220, 42, juce::Justification::centredLeft);
    g.setColour (theme::dim);
    g.setFont (theme::medium (18.0f));
    g.drawText ("Programmable digital delay", 276, 30, 260, 42, juce::Justification::centredLeft);
    g.setColour (theme::accent);
    g.fillRect (78, 82, getWidth() - 156, 4);

    for (const auto& s : sections)
    {
        if (s.x > 78)
        {
            g.setColour (juce::Colour (0xff0b0b0c));
            g.fillRect (static_cast<float> (s.x) - 1.0f, 100.0f, 2.0f, 336.0f);
            g.setColour (juce::Colour (0xff4a4b4f));
            g.fillRect (static_cast<float> (s.x) + 1.0f, 100.0f, 1.0f, 336.0f);
        }
        g.setColour (theme::ink);
        g.setFont (theme::bold (20.0f));
        g.drawText (s.name, s.x - 10, 402, s.width + 20, 32, juce::Justification::centred);
    }

    g.setColour (theme::dim);
    g.setFont (theme::medium (15.0f));
    g.drawText ("Direct", 1382, 330, 52, 20, juce::Justification::centred);
    g.drawText ("Effect", 1438, 330, 52, 20, juce::Justification::centred);

    const auto options = optionStrip.toFloat();
    g.setColour (theme::strip);
    g.fillRoundedRectangle (options, 5.0f);
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.16f), options.getTopLeft(), juce::Colours::black.withAlpha (0.10f), options.getBottomRight(), false);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (options, 5.0f);
    g.setColour (theme::panel);
    g.setFont (theme::bold (21.0f));
    g.drawText ("Plugin options", 98, optionStrip.getY() + 33, 170, 26, juce::Justification::left);
    g.setColour (theme::stripDim);
    g.setFont (theme::medium (16.0f));
    g.drawText ("Beyond the front panel", 98, optionStrip.getY() + 61, 170, 22, juce::Justification::left);
}
