#pragma once

#include "../core/Estilo.h"
#include "../core/PanelActivacion.h"
#include "EscenaEq.h"
#include "LineaDeEses.h"
#include "VictimaProcessor.h"

namespace culpable
{

/*  De arriba hacia abajo, en el orden en que se usa:
      1. el caso (abrir, escuchar la toma, qué encontré),
      2. la línea de eses, con la ficha de lo elegido,
      3. la cadena en solapas (EQ, compresor, saturación, limitador),
      4. la sentencia (sugerida, ejecutar, apelar, deshacer). */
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
    void cambiarSobrio (bool s);
    void temaCambiado();

    /** "Antes de abrir el caso" (sólo sin ARA). */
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

    void refrescarFicha();
    std::vector<int> objetivo() const; // las elegidas, o la que suena si no hay ninguna elegida
    void dibujarFicha (juce::Graphics&);

    VictimaProcessor& proc;
    estilo::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };

    // Cabecera
    estilo::Plaquita plaquita;
    estilo::BotonAjustes ajustesBoton;
    juce::TextEditor artista;
    juce::ComboBox genero;

    // 1. Caso
    juce::TextButton botonAbrir { "Abrir el caso" };
    juce::TextButton botonCancelar { "Cancelar" };
    estilo::MaquinaDeEscribir informe;
    juce::Label cadena;
    juce::TextButton reabrir { "Reabrir caso" };

    // 2. Línea de eses y ficha de lo elegido
    LineaDeEses linea;
    juce::Slider ajuste;
    float ajustePrevio = 0.0f;
    juce::TextButton sola { "Sola" }, contexto { "Contexto" }, todas { "Elegir todas" };

    // 3. Cadena
    EscenaEq escena;

    // 4. Sentencia
    juce::TextButton sugerida { "Sentencia sugerida" }, ejecutar { "Ejecutar sentencia" };
    juce::TextButton apelarAntes { "Antes" }, apelarDespues { T ("Después") }, deshacer { "Deshacer" };

    std::unique_ptr<VentanaPrevia> ventanaPrevia;
    juce::Rectangle<int> zonaCaso, zonaTituloCaso, zonaAlerta, zonaPanel, zonaLinea, zonaFicha, zonaTextoFicha, zonaSentencia;

    int versionVista = -1;
    VictimaProcessor::Estado estadoVisto = VictimaProcessor::Estado::sinCaso;
    float barrido = 0.0f;
    int versionTemaVista = -1;
    int ticks = 0;

    PanelActivacion activacion; // tapa todo hasta que se activa

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VictimaEditor)
};

} // namespace culpable
