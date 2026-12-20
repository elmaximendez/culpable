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

    VictimaProcessor& proc;
    estilo::LookAndFeel laf;
    estilo::Ambiente ambiente;
    juce::TooltipWindow tooltips { this, 600 };

    estilo::Plaquita plaquita;
    juce::Label etiquetaArtista, etiquetaGenero;
    juce::TextEditor artista;
    juce::ComboBox genero;
    juce::ToggleButton sobrio { "Modo sobrio" };

    juce::TextEditor letra;
    juce::TextButton botonAbrir { "Abrir el caso" };
    juce::TextButton botonCancelar { "Cancelar" };
    estilo::MaquinaDeEscribir informe, cadena;

    juce::TextButton filtroTodas { "Todas" }, filtroSuaves { "Suaves" }, filtroDuras { "Duras" }, filtroAsp { "Asperezas" },
                    filtroResp { juce::String::fromUTF8 ("Respiraciones") };
    juce::ComboBox orden;
    juce::TextButton bajar { T ("−1 dB") }, subir { "+1 dB" }, todas { "Seleccionar todas" };
    juce::Label etiquetaSeleccion;
    SalaEvidencias sala;

    juce::TextButton sugerida { "Sentencia sugerida" }, ejecutar { "Ejecutar sentencia" };
    juce::TextButton apelarAntes { "Antes" }, apelarDespues { T ("Después") }, deshacer { "Deshacer" };

    juce::TextButton reabrir { "Reabrir caso" };
    std::unique_ptr<VentanaPrevia> ventanaPrevia;

    int versionVista = -1;
    VictimaProcessor::Estado estadoVisto = VictimaProcessor::Estado::sinCaso;
    float barrido = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VictimaEditor)
};

} // namespace culpable
