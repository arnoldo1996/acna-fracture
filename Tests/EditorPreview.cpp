#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <iostream>
#include <memory>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    FractureAudioProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    if (editor == nullptr)
    {
        std::cerr << "Could not create the FRACTURE editor.\n";
        return 1;
    }

    if (auto* fractureEditor = dynamic_cast<FractureAudioProcessorEditor*> (editor.get()))
    {
        const auto page = argc > 1 ? juce::String (argv[1]).getIntValue() : 0;
        fractureEditor->showPage (page);
    }

    editor->setSize (1500, 900);

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
    auto destination = juce::File::getCurrentWorkingDirectory().getChildFile ("fracture-editor-preview.png");

    if (argc > 2)
        destination = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);

    if (destination.existsAsFile())
        destination.deleteFile();

    juce::FileOutputStream stream (destination);

    if (! stream.openedOk())
    {
        std::cerr << "Could not open " << destination.getFullPathName() << "\n";
        return 1;
    }

    juce::PNGImageFormat png;
    png.writeImageToStream (image, stream);

    std::cout << "Wrote " << destination.getFullPathName() << "\n";
    return 0;
}
