#pragma once

#include "../core/Estilo.h"
#include "SalaEvidencias.h"
#include "VictimaProcessor.h"

namespace culpable
{

class VictimaEditor : public juce::AudioProcessorEditor,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    explicit VictimaEditor (VictimaProcessor&);
    ~VictimaEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void sincronizar();
    void botonCaso();
    void abrirDeVerdad();
    void cambiarSobrio (bool s);
    void temaCambiado();

    /** "Antes de abrir el expediente" (sólo sin ARA). */
    class VentanaPrevia : public juce::Component
    {
    public:
        VentanaPrevia();
        void paint (juce::Graphics&) override;
        void resized() override;
        std::function<void()> alAbrir, alCancelar;

    private:
        juce::Rectangle<int> tarjeta() const;
        juce::TextButton abrir { "Abrir el caso" }, todavia { T ("Todavía no") };
        juce::ToggleButton noMostrar { T ("No volver a mostrar") };
    };

    VictimaProcessor& proc;
    estilo::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };

    estilo::Plaquita plaquita;
    estilo::BotonAjustes ajustesBoton;
    juce::TextEditor artista;
    juce::ComboBox genero;

    juce::TextEditor letra;
    juce::TextButton botonAbrir { "Abrir el caso" };
    juce::TextButton botonCancelar { "Cancelar" };
    estilo::MaquinaDeEscribir informe, cadena;

    estilo::Segmentos filtros;
    juce::ComboBox orden;
    juce::TextButton bajar { T ("−1 dB") }, subir { "+1 dB" }, todas { "Seleccionar todas" };
    juce::Label etiquetaSeleccion;
    SalaEvidencias sala;

    juce::TextButton sugerida { "Sentencia sugerida" }, ejecutar { "Ejecutar sentencia" };
    juce::TextButton apelarAntes { "Antes" }, apelarDespues { T ("Después") }, deshacer { "Deshacer" };

    juce::TextButton reabrir { "Reabrir caso" };
    std::unique_ptr<VentanaPrevia> ventanaPrevia;

    juce::Rectangle<int> zonaCaso, zonaPaso1, zonaPaso2, zonaPaso3, zonaExpediente, zonaTitulo, zonaAlerta, zonaSala, zonaSentencia;

    int versionVista = -1;
    VictimaProcessor::Estado estadoVisto = VictimaProcessor::Estado::sinCaso;
    float barrido = 0.0f;
    int versionTemaVista = -1;
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VictimaEditor)
};

} // namespace culpable
