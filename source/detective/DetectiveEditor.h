#pragma once

#include "../core/Estilo.h"
#include "../core/PanelActivacion.h"
#include "DetectiveProcessor.h"
#include "DetectiveVistas.h"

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
    void mostrarVista (int v);
    void cambiarSobrio (bool s);
    void temaCambiado();

    void dibujarEscena (juce::Graphics&, juce::Rectangle<float>);
    void dibujarForense (juce::Graphics&, juce::Rectangle<float>);
    void dibujarRueda (juce::Graphics&, juce::Rectangle<float>);
    void dibujarVeredicto (juce::Graphics&, juce::Rectangle<float>);

    float fase (float desde, float hasta) const;

    DetectiveProcessor& proc;
    estilo::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::TextButton alto { T ("¡ALTO!  Analizar los últimos 2 segundos") };
    juce::ComboBox sintoma, genero;
    estilo::BotonAjustes ajustesBoton;
    estilo::Plaquita estadoTestigos;
    estilo::Segmentos pestanas;
    estilo::MaquinaDeEscribir informe;
    juce::TextButton ejecutar { "Ejecutar sentencia" }, apelarAntes { "Antes" }, apelarDespues { T ("Después") }, deshacer { "Deshacer" };

    VistaPatrulla vistaPatrulla;
    VistaReconstruccion vistaReconstruccion;
    VistaTablero vistaTablero;

    juce::Rectangle<int> zonaAccion, zonaEscena, zonaForense, zonaRueda, zonaVeredicto, zonaPestanas;
    double inicioAnimacion = 0.0;
    int evidenciaVista = 0;
    int testigos = -1;
    int versionTemaVista = -1;
    int ticks = 0;

    PanelActivacion activacion; // tapa todo hasta que se activa

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetectiveEditor)
};

} // namespace culpable
