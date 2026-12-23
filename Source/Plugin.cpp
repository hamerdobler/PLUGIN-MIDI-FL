#include <juce_audio_utils/juce_audio_utils.h>
#include "MidiClipboard.h"

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (juce::AudioProcessor& p) : AudioProcessorEditor (p)
    {
        formats.registerBasicFormats();   // incluye wav y mp3
        info.setText ("Elegi un archivo mp3 o wav", juce::dontSendNotification);
        info.setJustificationType (juce::Justification::centred);
        open.onClick = [this] { chooseFile(); };
        copy.onClick = [this] { copyNotes(); };
        addAndMakeVisible (open);
        addAndMakeVisible (copy);
        addAndMakeVisible (info);
        setSize (420, 220);
    }

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1e1e24)); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (20);
        open.setBounds (area.removeFromTop (40));
        copy.setBounds (area.removeFromBottom (40));
        info.setBounds (area);
    }

private:
    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> ("Elegir audio", juce::File(), "*.mp3;*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File()) return;

            std::unique_ptr<juce::AudioFormatReader> reader;
            if (file.hasFileExtension ("mp3;wav"))
                reader.reset (formats.createReaderFor (file));

            juce::String text ("No se pudo abrir. Usa un mp3 o wav.");
            if (reader != nullptr && reader->sampleRate > 0)
                text = file.getFileName() + "\nDuracion: "
                       + juce::String (reader->lengthInSamples / reader->sampleRate, 1) + " segundos";
            info.setText (text, juce::dontSendNotification);
        });
    }

    // PRUEBA: por ahora copia un acorde de Do mayor. En el paso 2 van las notas del audio.
    void copyNotes()
    {
        juce::MidiMessageSequence seq;
        for (int note : { 60, 64, 67 })
        {
            seq.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0.0);
            seq.addEvent (juce::MidiMessage::noteOff (1, note), 384.0);
        }
        seq.updateMatchedPairs();

        juce::MidiFile midi;
        midi.setTicksPerQuarterNote (96);
        midi.addTrack (seq);

        juce::MemoryOutputStream out;
        const bool ok = midi.writeTo (out, 0)
                        && copyMidiToClipboard (getWindowHandle(), out.getData(), out.getDataSize());

        info.setText (ok ? "Copiado. En el piano roll: Shift+Ctrl+V"
                         : "No se pudo copiar", juce::dontSendNotification);
    }

    juce::AudioFormatManager formats;
    juce::TextButton open { "Abrir audio" }, copy { "Copiar notas (prueba)" };
    juce::Label info;
    std::unique_ptr<juce::FileChooser> chooser;
};

class Processor : public juce::AudioProcessor
{
public:
    Processor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

    const juce::String getName() const override { return "SacaNotas"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override { buffer.clear(); }
    juce::AudioProcessorEditor* createEditor() override { return new Editor (*this); }
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
