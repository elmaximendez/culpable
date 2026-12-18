#pragma once

#include "../core/Estilo.h"
#include "EscenaEq.h"
#include "LineaDeEses.h"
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

    EscenaEq& escenaDelCrimen() { return escena; }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void sincronizar();
    void botonCaso();
    void abrirDeVerdad();

    /** "Antes de abrir el expediente" (sólo sin ARA). */
    class VentanaPrevia : public juce::Component
    {
    public:
        VentanaPrevia();
        void paint (juce::Graphics&) override;
        void resized() override;
        std::function<void()> alAbrir, alCancelar;

    private:
        juce::TextButton abrir { "Abrir el caso" }, todavia { T ("Todavía no") };
        juce::ToggleButton noMostrar { T ("No volver a mostrar") };
    };

    void refrescarFicha();
    std::vector<int> objetivo() const; // las elegidas, o la que suena si no hay ninguna elegida

    VictimaProcessor& proc;
    estilo::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };

    // Cabecera
    estilo::Plaquita plaquita;
    juce::TextEditor artista;
    juce::ComboBox genero;
    juce::ToggleButton sobrio { "Sobrio" };

    // Caso
    juce::TextButton botonAbrir { "Abrir el caso" };
    juce::TextButton botonCancelar { "Cancelar" };
    estilo::MaquinaDeEscribir informe;
    juce::Label cadena;
    juce::TextButton reabrir { "Reabrir caso" };

    // Línea de eses y ficha de lo elegido
    LineaDeEses linea;
    juce::Slider ajuste;
    float ajustePrevio = 0.0f;
    juce::TextButton sola { "Sola" }, contexto { "Contexto" }, todas { "Todas" };

    // Sentencia
    juce::TextButton sugerida { "Sugerida" }, ejecutar { "Ejecutar sentencia" };
    juce::TextButton apelarAntes { "Antes" }, apelarDespues { T ("Después") }, deshacer { "Deshacer" };

    // Escena del crimen: EQ con personalidades y dinámica por banda
    EscenaEq escena;

    std::unique_ptr<VentanaPrevia> ventanaPrevia;
    juce::Rectangle<int> zonaCaso, zonaLinea, zonaFicha, zonaTextoFicha, zonaAlerta;

    int versionVista = -1;
    VictimaProcessor::Estado estadoVisto = VictimaProcessor::Estado::sinCaso;
    float barrido = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VictimaEditor)
};

} // namespace culpable
