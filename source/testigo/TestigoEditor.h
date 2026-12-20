#pragma once

#include "../core/Estilo.h"
#include "TestigoProcessor.h"

namespace culpable
{

/** La plaquita mínima del Testigo, con su número. */
class TestigoEditor : public juce::AudioProcessorEditor,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    explicit TestigoEditor (TestigoProcessor&);
    ~TestigoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { sincronizar(); resized(); }
    void timerCallback() override;
    void sincronizar();

    TestigoProcessor& proc;
    estilo::LookAndFeel laf;
    juce::Label nombre;
    juce::ComboBox posicion, tipo;
    juce::TextButton apelar { "Antes" }, anular { "Anular" };
    juce::Rectangle<int> medidor, zonaSentencia;
    int versionTemaVista = -1, ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TestigoEditor)
};

} // namespace culpable
