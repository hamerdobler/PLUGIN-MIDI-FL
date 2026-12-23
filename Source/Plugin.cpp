#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#define ORT_API_MANUAL_INIT
#include "Analysis.h"
#include "MidiClipboard.h"

class Processor : public juce::AudioProcessor
{
public:
    std::vector<Note> notes;      // quedan aunque cierres la ventana
    double bpm = 120.0;
    juce::String name, key;
    std::vector<float> audio;
    float sens = 0.5f;
    bool snap = true;
    bool onlyKey = true;
    bool join = false;
    Processor() : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

    const juce::String getName() const override { return "MIDI Extractor"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        buffer.clear();
    }
    juce::AudioProcessorEditor* createEditor() override;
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

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (Processor& p) : AudioProcessorEditor (p), proc (p)
    {
        juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypefaceName ("Segoe UI");
        const juce::Colour black (0xff000000), turquoise (0xff1fd1c1);
        look.setColour (juce::TextButton::buttonColourId, black);
        look.setColour (juce::TextButton::textColourOffId, turquoise);
        look.setColour (juce::ComboBox::outlineColourId, turquoise);
        look.setColour (juce::Label::textColourId, turquoise);
        look.setColour (juce::Label::textWhenEditingColourId, turquoise);
        look.setColour (juce::TextEditor::textColourId, turquoise);
        look.setColour (juce::TextEditor::backgroundColourId, black);
        look.setColour (juce::ToggleButton::textColourId, turquoise);
        look.setColour (juce::ToggleButton::tickColourId, turquoise);
        look.setColour (juce::ToggleButton::tickDisabledColourId, turquoise);
        look.setColour (juce::Slider::trackColourId, turquoise);
        look.setColour (juce::Slider::backgroundColourId, turquoise.darker (0.8f));
        look.setColour (juce::Slider::thumbColourId, turquoise);
        setLookAndFeel (&look);
        for (auto* l : { &low, &mid, &high, &sensText })
        {
            l->setJustificationType (juce::Justification::centred);
            l->setFont (juce::FontOptions ("Segoe UI", 13.0f, juce::Font::bold));
            addAndMakeVisible (l);
        }
        formats.registerBasicFormats();   // incluye wav y mp3
        info.setText ("Elegi un archivo mp3 o wav", juce::dontSendNotification);
        info.setJustificationType (juce::Justification::centred);
        open.onClick = [this] { chooseFile(); };
        copy.onClick = [this] { copyNotes(); };
        addAndMakeVisible (open);
        addAndMakeVisible (copy);
        addAndMakeVisible (info);
        half.onClick = [this] { proc.bpm /= 2.0; showResult(); };
        twice.onClick = [this] { proc.bpm *= 2.0; showResult(); };
        addAndMakeVisible (half);
        addAndMakeVisible (twice);
        bpmBox.setEditable (true);
        bpmBox.setJustificationType (juce::Justification::centred);
        bpmBox.setColour (juce::Label::outlineColourId, juce::Colour (0xff1fd1c1));
        bpmBox.onTextChange = [this]
        {
            const double v = bpmBox.getText().replaceCharacter (',', '.').getDoubleValue();
            if (v >= 30.0 && v <= 300.0) proc.bpm = v;
            showResult();
        };
        snap.setToggleState (proc.snap, juce::dontSendNotification);
        snap.onClick = [this] { proc.snap = snap.getToggleState(); };
        sens.setRange (0.0, 1.0, 0.05);
        sens.setValue (proc.sens, juce::dontSendNotification);
        sens.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        sens.onDragEnd = [this]
        {
            proc.sens = (float) sens.getValue();
            if (proc.audio.empty()) return;
            try { detect(); showResult(); }
            catch (const std::exception& e) { info.setText (e.what(), juce::dontSendNotification); }
        };
        sensText.setText ("SENSIBILIDAD", juce::dontSendNotification);
        low.setText ("BAJA", juce::dontSendNotification);
        mid.setText ("MEDIA", juce::dontSendNotification);
        high.setText ("ALTA", juce::dontSendNotification);
        addAndMakeVisible (bpmBox);
        addAndMakeVisible (snap);
        onlyKey.setToggleState (proc.onlyKey, juce::dontSendNotification);
        onlyKey.onClick = [this] { proc.onlyKey = onlyKey.getToggleState(); if (! proc.notes.empty()) showResult(); };
        addAndMakeVisible (onlyKey);
        join.setToggleState (proc.join, juce::dontSendNotification);
        join.onClick = [this] { proc.join = join.getToggleState(); };
        addAndMakeVisible (join);
        addAndMakeVisible (sens);
        if (! proc.notes.empty()) showResult();
        setSize (440, 450);
    }

    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black);
        const juce::Colour neon (0xff00f0ff);
        const juce::Rectangle<int> title (getWidth() - 240, 10, 220, 34);
        g.setFont (juce::FontOptions ("Segoe UI", 24.0f, juce::Font::bold));
        g.setColour (neon.withAlpha (0.18f));   // brillo neon
        for (int dx = -2; dx <= 2; ++dx)
            for (int dy = -2; dy <= 2; ++dy)
                g.drawText ("MIDI Extractor", title.translated (dx, dy), juce::Justification::centredRight);
        g.setColour (neon);
        g.drawText ("MIDI Extractor", title, juce::Justification::centredRight);
    }

    void paintOverChildren (juce::Graphics& g) override   // punto del medio
    {
        const auto c = sens.getBounds().getCentre().toFloat();
        g.setColour (juce::Colours::white);
        g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (20);
        area.removeFromTop (36);   // lugar para el titulo
        open.setBounds (area.removeFromTop (40));
        copy.setBounds (area.removeFromBottom (40));
        auto row = area.removeFromBottom (36).withSizeKeepingCentre (200, 28);
        half.setBounds (row.removeFromLeft (95));
        twice.setBounds (row.removeFromRight (95));
        sensText.setBounds (area.removeFromBottom (20));
        auto line = area.removeFromBottom (26);
        low.setBounds (line.removeFromLeft (50));
        high.setBounds (line.removeFromRight (50));
        sens.setBounds (line);
        mid.setBounds (area.removeFromBottom (18));
        auto options = area.removeFromBottom (26);
        onlyKey.setBounds (options.removeFromRight (170));
        join.setBounds (options.removeFromLeft (200));
        line = area.removeFromBottom (30);
        bpmBox.setBounds (line.removeFromLeft (90).reduced (0, 3));
        snap.setBounds (line.removeFromRight (170));
        info.setBounds (area);
    }

private:
    juce::LookAndFeel_V4 look;
    juce::Label low, mid, high;
    Processor& proc;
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

            proc.notes.clear();
            proc.audio.clear();
            juce::String text ("No se pudo abrir. Usa un mp3 o wav.");
            if (reader != nullptr && reader->sampleRate > 0 && reader->lengthInSamples > 0)
            {
                if (reader->lengthInSamples / reader->sampleRate > 120.0)
                    text = "El audio es muy largo (maximo 2 minutos)";
                else
                    try
                    {
                        analyse (*reader);
                        proc.name = file.getFileName();
                        showResult();
                        return;
                    }
                    catch (const std::exception& e) { text = juce::String ("Error: ") + e.what(); }
            }
            info.setText (text, juce::dontSendNotification);
        });
    }

    void analyse (juce::AudioFormatReader& reader)
    {
        const int length = (int) reader.lengthInSamples;
        juce::AudioBuffer<float> source ((int) juce::jmax (1u, reader.numChannels), length);
        reader.read (&source, 0, length, 0, true, true);
        for (int ch = 1; ch < source.getNumChannels(); ++ch)
            source.addFrom (0, 0, source, ch, 0, length);
        source.applyGain (0, 0, length, 1.0f / (float) source.getNumChannels());

        float* mono[] = { source.getWritePointer (0) };
        juce::AudioBuffer<float> monoBuffer (mono, 1, length);
        juce::MemoryAudioSource memory (monoBuffer, false);
        juce::ResamplingAudioSource resampler (&memory, false, 1);
        const double ratio = reader.sampleRate / 22050.0;
        resampler.setResamplingRatio (ratio);
        const int outLength = (int) (length / ratio);
        juce::AudioBuffer<float> out (1, outLength);
        resampler.prepareToPlay (outLength, 22050.0);
        resampler.getNextAudioBlock (juce::AudioSourceChannelInfo (out));

        proc.audio.assign (out.getReadPointer (0), out.getReadPointer (0) + outLength);
        detect();
        proc.bpm = detectBpm (proc.audio);
    }

    void detect()
    {
        // Carga onnxruntime.dll desde la carpeta del plugin (Windows trae una vieja)
        static juce::DynamicLibrary library;
        if (library.getNativeHandle() == nullptr)
        {
            const auto dll = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                                 .getSiblingFile ("onnxruntime.dll");
            if (! library.open (dll.getFullPathName()))
                throw std::runtime_error ("falta onnxruntime.dll");
            using GetBase = const OrtApiBase* (ORT_API_CALL*)();
            auto getBase = reinterpret_cast<GetBase> (library.getFunction ("OrtGetApiBase"));
            if (getBase == nullptr) throw std::runtime_error ("onnxruntime.dll invalida");
            Ort::InitApi (getBase()->GetApi (ORT_API_VERSION));
        }

        static Ort::Env env (ORT_LOGGING_LEVEL_WARNING, "MidiExtractor");
        Ort::Session session (env, BinaryData::nmp_onnx, (size_t) BinaryData::nmp_onnxSize, Ort::SessionOptions());
        proc.notes = detectNotes (session, proc.audio, proc.sens);
        proc.key = detectKey (proc.notes);      // primero la tonalidad
        proc.notes = removeGhosts (proc.notes);
        proc.notes.erase (std::remove_if (proc.notes.begin(), proc.notes.end(),
                          [] (const Note& n) { return n.level < 0.25f; }), proc.notes.end());
        proc.key = refineKey (proc.key.toStdString(), proc.notes);
    }

    void showResult()
    {
        bpmBox.setText (juce::String (proc.bpm, 1), juce::dontSendNotification);
        if (proc.notes.empty()) { info.setText ("No se detectaron notas", juce::dontSendNotification); return; }
        info.setText (proc.name + "\nBPM: " + juce::String (proc.bpm, 1) + "   Tonalidad: " + proc.key
                      + "\n" + juce::String ((int) std::count_if (proc.notes.begin(), proc.notes.end(),
                          [this] (const Note& n) { return keep (n); })) + " notas", juce::dontSendNotification);
    }

    bool keep (const Note& n) const { return ! proc.onlyKey || inKey (n.pitch, proc.key.toStdString()); }

    void copyNotes()
    {
        if (proc.notes.empty())
        {
            info.setText ("Primero abri un audio", juce::dontSendNotification);
            return;
        }
        const double ticksPerSecond = proc.bpm / 60.0 * 960.0;
        // 960 ticks = 1 tiempo; 240 = un cuadradito (1/16)
        auto grid = [this] (double t) { return proc.snap ? std::round (t / 240.0) * 240.0 : t; };
        juce::MidiMessageSequence seq;
        for (const auto& n : proc.join ? joinRepeats (proc.notes) : proc.notes)
        {
            if (! keep (n)) continue;
            const auto velocity = (juce::uint8) 100;   // todas iguales
            seq.addEvent (juce::MidiMessage::noteOn (1, n.pitch, velocity), grid (n.start * ticksPerSecond));
            seq.addEvent (juce::MidiMessage::noteOff (1, n.pitch), juce::jmax (grid (n.end * ticksPerSecond), grid (n.start * ticksPerSecond) + (proc.snap ? 240.0 : 1.0)));
        }
        seq.sort();
        seq.updateMatchedPairs();

        juce::MidiFile midi;
        midi.setTicksPerQuarterNote (960);
        midi.addTrack (seq);

        juce::MemoryOutputStream stream;
        const bool ok = midi.writeTo (stream, 0)
                        && copyMidiToClipboard (getWindowHandle(), stream.getData(), stream.getDataSize());
        info.setText (ok ? "Copiado. En el piano roll: Shift+Ctrl+V" : "No se pudo copiar",
                      juce::dontSendNotification);
    }

    juce::AudioFormatManager formats;
    juce::TextButton open { "Abrir audio" }, copy { "Copiar notas" };
    juce::Label info, bpmBox, sensText;
    juce::Slider sens;
    juce::ToggleButton snap { "Ajustar a la grilla" }, onlyKey { "Solo notas de la key" }, join { "Unir notas repetidas" };
    juce::TextButton half { "BPM /2" }, twice { "BPM x2" };
    std::unique_ptr<juce::FileChooser> chooser;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
