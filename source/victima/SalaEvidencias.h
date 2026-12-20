#pragma once

#include "../core/Estilo.h"
#include "VictimaProcessor.h"

#include <set>

namespace culpable
{

/*  Sala de evidencias: todas las eses de la toma en una fila, como bolsas de
    evidencia sobre una mesa, cada una con su fader. */
class SalaEvidencias : public juce::Component
{
public:
    enum class Filtro { todas, suaves, duras, asperezas, respiraciones };
    enum class Orden { peligro, tiempo };

    explicit SalaEvidencias (VictimaProcessor&);
    ~SalaEvidencias() override;

    void actualizar();        // rearmar desde el caso
    void refrescarValores();  // sólo faders y textos
    void setFiltro (Filtro f);
    void setOrden (Orden o);
    void seleccionarTodas();
    void limpiarSeleccion();
    std::vector<int> seleccionadas() const { return { seleccion.begin(), seleccion.end() }; }
    int cantidadVisible() const { return bolsas.size(); }

    std::function<void()> alCambiarSeleccion;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Bolsa;
    friend class Bolsa;
    void clicEnBolsa (int indice, const juce::ModifierKeys& mods);
    void moverFader (int indice, float nuevoDb);

    VictimaProcessor& proc;
    juce::Viewport vista;
    juce::Component mesa;
    juce::OwnedArray<Bolsa> bolsas;
    std::set<int> seleccion;
    Filtro filtro = Filtro::todas;
    Orden orden = Orden::peligro;
    int ultimoClic = -1;
};

} // namespace culpable
