#pragma once

#include "../core/Estilo.h"
#include "VictimaProcessor.h"

namespace culpable
{

/*  La escena del crimen dentro de la Víctima: el EQ con personalidades (Lámpara y
    Consola, cada una con sus perillas), la curva que dibuja, la sentencia que cargó
    el Detective y la dinámica de cada banda. */
class EscenaEq : public juce::Component
{
public:
    explicit EscenaEq (VictimaProcessor&);
    ~EscenaEq() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    /** Lo llama el editor (30 Hz). */
    void tick();
    void sincronizar();

    static constexpr int kAlto = 252;

private:
    class Perilla : public juce::Component
    {
    public:
        Perilla (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& nombre, bool bipolar);
        void paint (juce::Graphics&) override;
        void resized() override;
        void setAcento (juce::Colour c);

        juce::Slider slider;

    private:
        juce::RangedAudioParameter* param;
        juce::String nombre;
        juce::AudioProcessorValueTreeState::SliderAttachment union_;
    };

    struct Grupo
    {
        juce::String titulo;
        std::vector<Perilla*> perillas;
        juce::Rectangle<int> zona;
    };

    void elegir (int personalidad);
    void dibujarCurva (juce::Graphics&, juce::Rectangle<float>);
    void dibujarDinamica (juce::Graphics&, juce::Rectangle<float>);

    VictimaProcessor& proc;
    juce::TextButton botonLampara { T ("LÁMPARA") }, botonConsola { T ("CONSOLA") };
    juce::ToggleButton encendido { "EQ" };
    juce::AudioProcessorValueTreeState::ButtonAttachment unionEncendido;
    juce::TextButton medirDeNuevo { "Medir de nuevo" };

    std::vector<std::unique_ptr<Perilla>> perillas;
    std::array<std::vector<Grupo>, eq::cantidadPersonalidades> grupos;

    juce::Rectangle<int> zonaCabecera, zonaCurva, zonaDinamica, zonaPerillas;
    eq::Ajustes vistos;
    bool hayVistos = false;
    int personalidadVista = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EscenaEq)
};

} // namespace culpable
