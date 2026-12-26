#include "PresetBar.h"
#include <utility>

PresetBar::PresetBar (PresetManager& manager) : presets (manager)
{
    previous.setTitle ("Previous preset");
    next.setTitle ("Next preset");
    name.setTitle ("Browse presets");
    for (auto* b : { &previous, &name, &next, &saveButton })
    {
        addAndMakeVisible (b);
        b->setMouseClickGrabsKeyboardFocus (false);
    }

    previous.onClick = [this] { presets.step (-1); showCurrent(); };
    next.onClick = [this] { presets.step (1); showCurrent(); };
    name.onClick = [this] { showMenu(); };
    saveButton.onClick = [this] { save(); };

    presets.refresh();
    showCurrent();
    startTimerHz (8);
}

void PresetBar::resized()
{
    auto area = getLocalBounds();
    previous.setBounds (area.removeFromLeft (42));
    area.removeFromLeft (4);
    saveButton.setBounds (area.removeFromRight (78));
    area.removeFromRight (6);
    next.setBounds (area.removeFromRight (42));
    area.removeFromRight (4);
    name.setBounds (area);
}

void PresetBar::showCurrent()
{
    name.setButtonText (presets.getCurrentName() + (presets.isModified() ? " *" : ""));
    const int index = presets.getCurrentIndex();
    name.setTooltip (index >= 0 ? presets.getPresets()[static_cast<size_t> (index)].description : juce::String());
}

void PresetBar::showMenu()
{
    presets.refresh();
    const int current = presets.getCurrentIndex(), factory = presets.getNumFactoryPresets();
    const auto& all = presets.getPresets();

    const juce::Component::SafePointer<PresetBar> safe (this);
    const auto add = [&] (juce::PopupMenu& menu, int index)
    {
        menu.addItem (all[static_cast<size_t> (index)].name, true, index == current, [safe, index] { if (safe != nullptr) { safe->presets.load (index); safe->showCurrent(); } });
    };

    juce::PopupMenu menu;
    for (int i = 0; i < factory;)
    {
        const auto category = all[static_cast<size_t> (i)].category;
        juce::PopupMenu group;
        bool holdsCurrent = false;
        for (; i < factory && all[static_cast<size_t> (i)].category == category; ++i)
        {
            add (group, i);
            holdsCurrent = holdsCurrent || i == current;
        }
        menu.addSubMenu (category, group, true, nullptr, holdsCurrent);
    }

    juce::PopupMenu mine;
    for (int i = factory; i < static_cast<int> (all.size()); ++i)
        add (mine, i);
    menu.addSubMenu ("My Presets", mine, mine.getNumItems() > 0, nullptr, current >= factory);

    menu.addSeparator();
    const bool own = current >= factory;
    menu.addItem ("Save As...", [safe] { if (safe != nullptr) safe->askForName ("Save preset as", {}, [safe] (const juce::String& n) { if (safe != nullptr) safe->saveUnder (n); }); });
    menu.addItem ("Rename...", own, false, [safe, current]
    {
        if (safe == nullptr) return;
        safe->askForName ("Rename preset", safe->presets.getCurrentName(), [safe, current] (const juce::String& n) { if (safe != nullptr) safe->report (safe->presets.rename (current, n)); });
    });
    menu.addItem ("Delete...", own, false, [safe, current]
    {
        if (safe == nullptr) return;
        safe->confirm ("Delete preset", "Move " + safe->presets.getCurrentName().quoted() + " to the trash?", "Delete", [safe, current] { if (safe != nullptr) safe->report (safe->presets.remove (current)); });
    });
    menu.addSeparator();
    menu.addItem ("Import...", [safe] { if (safe != nullptr) safe->chooseImport(); });
    menu.addItem ("Show Preset Folder", [safe] { if (safe != nullptr) { safe->presets.getUserFolder().createDirectory(); safe->presets.getUserFolder().revealToUser(); } });
    menu.addItem ("Reset All Controls", [safe] { if (safe != nullptr) { safe->presets.initialise(); safe->showCurrent(); } });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name).withMinimumWidth (name.getWidth()));
}

void PresetBar::save()
{
    if (presets.getCurrentIndex() >= presets.getNumFactoryPresets())
        report (presets.save());
    else
        askForName ("Save preset as", {}, [this] (const juce::String& n) { saveUnder (n); });
}

void PresetBar::saveUnder (const juce::String& newName)
{
    if (presets.findUserPreset (newName) < 0)
        return report (presets.saveAs (newName, false));
    confirm ("Replace preset", "You already have a preset called " + newName.trim().quoted() + ". Replace it?", "Replace", [this, newName] { report (presets.saveAs (newName, true)); });
}

void PresetBar::askForName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done)
{
    dialog = std::make_unique<juce::AlertWindow> (title, juce::String(), juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", initial, "Name");
    dialog->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    const juce::Component::SafePointer<PresetBar> safe (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe, done = std::move (done)] (int result)
    {
        if (safe == nullptr || safe->dialog == nullptr)
            return;
        const auto text = safe->dialog->getTextEditorContents ("name");
        safe->dialog->setVisible (false);
        if (result == 1)
            juce::MessageManager::callAsync ([safe, done, text] { if (safe != nullptr) done (text); });
    }));
    if (auto* editor = dialog->getTextEditor ("name"))
        editor->grabKeyboardFocus();
}

void PresetBar::confirm (const juce::String& title, const juce::String& text, const juce::String& action, std::function<void()> done)
{
    const juce::Component::SafePointer<PresetBar> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle (title).withMessage (text)
                                      .withButton (action, 1)
                                      .withButton (juce::MessageBoxButtonOptions { "Cancel", 0 }.withRole (juce::MessageBoxButtonRole::cancel)).withAssociatedComponent (this),
                                  [safe, done = std::move (done)] (int result) { if (safe != nullptr && result == 1) done(); });
}

void PresetBar::report (const juce::Result& result)
{
    showCurrent();
    if (result.failed())
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon).withTitle ("Presets").withMessage (result.getErrorMessage())
                                          .withButton ("OK", 1).withAssociatedComponent (this), nullptr);
}

void PresetBar::chooseImport()
{
    chooser = std::make_unique<juce::FileChooser> ("Import preset", juce::File::getSpecialLocation (juce::File::userHomeDirectory), juce::String ("*") + PresetManager::fileExtension);
    const juce::Component::SafePointer<PresetBar> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& c)
    {
        if (safe != nullptr && c.getResult() != juce::File())
            safe->report (safe->presets.importFile (c.getResult()));
    });
}
