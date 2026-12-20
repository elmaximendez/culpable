#pragma once

#include "../core/Estilo.h"
#include "VictimaProcessor.h"

namespace culpable
{

/*  La escena del crimen dentro de la Víctima: una solapa por proceso (EQ, Compresor,
    Saturación, Limitador) en el orden de la cadena. Cada solapa tiene su luz de
    encendido, y adentro se elige el modelo (en el EQ: Lámpara, Consola, Gráfico,
    Digital o Dinámico), cada uno con sus perillas. Al costado, la dinámica por banda,
    y arriba "Antes / Después" al mismo volumen y "Proponer cadena". */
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

    void elegirSolapa (int modulo);
    int solapaElegida() const { return elegida; }

    static constexpr int kAlto = 312;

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

    /** Solapa de un proceso: número en la cadena, nombre y luz de encendido. */
    class Solapa : public juce::Button
    {
    public:
        Solapa (EscenaEq& e, int modulo);
        void paintButton (juce::Graphics&, bool resaltado, bool apretado) override;
        void mouseUp (const juce::MouseEvent&) override;
        int modulo;

    private:
        EscenaEq& escena;
    };

    struct Grupo
    {
        juce::String titulo;
        std::vector<Perilla*> perillas;
        juce::Rectangle<int> zona;
    };

    /** Vistas: los 5 tipos de EQ y después compresor, saturación y limitador. */
    enum { vistaComp = eq::cantidadPersonalidades, vistaSat, vistaLim, cantidadVistas };
    int vistaActual() const;
    juce::Colour acentoModulo (int modulo) const;
    static const char* idEncendido (int modulo);
    static const char* idTipo (int modulo);
    bool encendido (int modulo) const;
    void alternar (int modulo);
    void mover (int delta);

    void dibujarCurva (juce::Graphics&, juce::Rectangle<float>);
    void dibujarCompresor (juce::Graphics&, juce::Rectangle<float>);
    void dibujarSaturacion (juce::Graphics&, juce::Rectangle<float>);
    void dibujarLimitador (juce::Graphics&, juce::Rectangle<float>);
    void dibujarDinamica (juce::Graphics&, juce::Rectangle<float>);
    void dibujarMedidor (juce::Graphics&, juce::Rectangle<float>, float reduccionDb, juce::Colour);
    void dibujarLeyenda (juce::Graphics&, juce::Rectangle<float>, const juce::String& rotulo, const juce::String& texto, juce::Colour);

    VictimaProcessor& proc;
    int elegida = cadena::modEq;

    std::vector<std::unique_ptr<Solapa>> solapas;
    juce::TextButton izquierda { T ("←") }, derecha { T ("→") };
    juce::TextButton antes { "Antes" }, despues { T ("Después") };
    juce::TextButton proponer { "Proponer cadena" }, volver { "Volver" };
    juce::TextButton medirDeNuevo { "Medir de nuevo" };
    std::array<std::vector<std::unique_ptr<juce::TextButton>>, cadena::cantidadModulos> tipos;

    std::vector<std::unique_ptr<Perilla>> perillas;
    std::array<std::vector<Grupo>, cantidadVistas> grupos;

    juce::Rectangle<int> zonaSolapas, zonaTipos, zonaTituloDin, zonaPantalla, zonaDinamica, zonaPerillas;
    eq::Ajustes vistos;
    cadena::Ajustes vistosCadena;
    bool hayVistos = false;
    int vistaVista = -1;
    float reduccionVista = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EscenaEq)
};

} // namespace culpable
