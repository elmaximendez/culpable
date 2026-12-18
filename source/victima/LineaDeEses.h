#pragma once

#include "../core/Estilo.h"
#include "VictimaProcessor.h"

#include <set>

namespace culpable
{

/*  Línea de eses: la toma entera en una sola línea, de principio a fin, con cada
    ese marcada encima de la onda. Cuando el DAW reproduce, el cabezal recorre la
    línea y cada ese se ilumina al pasar.

    Arriba de la onda, cada ese tiene una barrita que cuelga: lo que se le baja.
    Se edita a mano:
      - clic en una ese: la elige (Shift: rango, Cmd/Ctrl: suma o saca)
      - arrastrar en vacío: elige todas las del tramo
      - arrastrar una ese hacia abajo o arriba: baja o sube todas las elegidas
      - doble clic en una ese: la deja sin tocar (0 dB)
      - rueda o pellizco: zoom; Shift+rueda: moverse; doble clic en vacío: ver todo
      - abajo, el mapa de la canción entera: clic o arrastre para ir a esa parte */
class LineaDeEses : public juce::Component
{
public:
    explicit LineaDeEses (VictimaProcessor&);

    void actualizar();   // caso nuevo: rehace rango y selección
    void tick();         // ~30 Hz desde el editor: cabezal y brillos

    std::vector<int> seleccionadas() const { return { seleccion.begin(), seleccion.end() }; }
    void seleccionarTodas();
    void limpiarSeleccion();

    /** La ese que está sonando ahora o la última que pasó (-1 si no hay). */
    int eseActual() const { return actual; }

    std::function<void()> alCambiarSeleccion, alCambiarValores;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float escala) override;

    static juce::Colour colorDe (TipoEvidencia t);

private:
    float xDe (double muestra, juce::Rectangle<float> zona, double a, double b) const;
    double muestraDe (float x) const;
    int eseEn (juce::Point<float> p) const;
    void zoom (double factor, float x);
    void irA (double centro);
    void limitarVista();
    void avisarSeleccion();
    void dibujarOnda (juce::Graphics&, juce::Rectangle<float> zona, double a, double b, float alfa);

    VictimaProcessor& proc;
    juce::Rectangle<float> zonaTitulo, zonaBarras, zonaOnda, zonaRegla, zonaMapa;

    double t0 = 0, t1 = 1;   // toda la toma (muestras)
    double v0 = 0, v1 = 1;   // lo que se ve
    std::vector<float> brillo;
    std::set<int> seleccion;
    int hover = -1, actual = -1, ultimoClic = -1;
    int64_t cabezalVisto = -1;
    bool sonabaAntes = false;

    enum class Arrastre { nada, ajustando, lazo, mapa };
    Arrastre arrastre = Arrastre::nada;
    double lazoA = 0, lazoB = 0;
    float yInicio = 0;
    bool seMovio = false;
    std::vector<std::pair<int, float>> gananciasIniciales;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LineaDeEses)
};

} // namespace culpable
