#pragma once

#include "../core/Estilo.h"
#include "DetectiveProcessor.h"

namespace culpable
{

/** Patrulla → Expediente: los casos en la línea de tiempo, con su sello. */
class VistaPatrulla : public juce::Component, private juce::Timer
{
public:
    explicit VistaPatrulla (DetectiveProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void setSobrio (bool s) { detalle.setSobrio (s); secciones.setSobrio (s); }
    /** Elige un caso de la lista, como si lo tocaras (lo usa el banco de pruebas). */
    void elegirCaso (int i);

private:
    void timerCallback() override;
    void refrescar();

    DetectiveProcessor& proc;
    juce::ToggleButton patrullar { "Patrullar mientras suena" };
    juce::TextButton vaciar { "Vaciar expediente" }, interrogar { "Interrogar este caso" };
    estilo::MaquinaDeEscribir detalle, secciones;
    std::vector<Caso> casos;
    int seleccionado = -1, desde = 0, cuenta = 0;
    juce::Rectangle<int> zonaLinea, zonaLista, zonaDetalle, zonaSecciones;
    juce::Rectangle<float> filasLista() const;
    juce::Rectangle<float> pistaLinea() const;
    double duracionLinea() const;
};

/** ¿Qué cambió? → Reconstrucción de los hechos. */
class VistaReconstruccion : public juce::Component, private juce::Timer
{
public:
    explicit VistaReconstruccion (DetectiveProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setSobrio (bool s) { informe.setSobrio (s); }

private:
    void timerCallback() override { repaint(); }
    void preguntar();

    DetectiveProcessor& proc;
    juce::TextButton foto { "Sacar foto" }, cambio { T ("¿Qué cambió?") };
    estilo::MaquinaDeEscribir informe;
    std::vector<Cambio> cambios;
    juce::Rectangle<int> zonaBarras, zonaInforme, zonaHora;
};

/** Vista general → Tablero de corcho: las pistas como fotos, con hilo rojo entre las que chocan. */
class VistaTablero : public juce::Component, private juce::Timer
{
public:
    explicit VistaTablero (DetectiveProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    DetectiveProcessor& proc;
    juce::TextButton despegar { "Despegar todo" };
    std::vector<HuellaPista> fichas;
    std::vector<Choque> choques;
};

} // namespace culpable
