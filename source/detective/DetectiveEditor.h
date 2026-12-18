#pragma once

#include "../core/Estilo.h"
#include "DetectiveProcessor.h"

#include <map>

namespace culpable
{

class DetectiveEditor : public juce::AudioProcessorEditor,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    explicit DetectiveEditor (DetectiveProcessor&);
    ~DetectiveEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void sincronizar();

    void dibujarEscena (juce::Graphics&, juce::Rectangle<float>);
    void dibujarForense (juce::Graphics&, juce::Rectangle<float>);
    void dibujarRueda (juce::Graphics&, juce::Rectangle<float>);
    void dibujarLectura (juce::Graphics&, juce::Rectangle<float>, const juce::String& valor, const juce::String& nombre);

    float fase (float desde, float hasta) const;

    DetectiveProcessor& proc;
    estilo::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };

    estilo::BotonRedondo analizar;
    juce::ComboBox sintoma, genero;
    juce::ToggleButton sobrio { "Sobrio" };
    estilo::MaquinaDeEscribir informe;
    juce::TextButton ejecutar { "Ejecutar sentencia" }, apelarAntes { "Antes" }, apelarDespues { T ("Después") }, deshacer { "Deshacer" };

    juce::Rectangle<int> zonaPantalla, zonaChasis, zonaEscena, zonaCentro, zonaForense, zonaRueda, zonaInforme, zonaPie;
    std::map<int, float> mostrado; // porcentaje que se ve en cada perilla (se acerca al real de a poco)
    double inicioAnimacion = 0.0;
    int evidenciaVista = 0;
    int testigos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetectiveEditor)
};

} // namespace culpable
