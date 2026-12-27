#pragma once

#include "Estilo.h"
#include "Licencia.h"

namespace culpable
{

/** Tapa la ventana del plugin mientras Culpable no está activado. Se va solo al activar,
    también si se activó desde otro de los tres plugins. */
class PanelActivacion : public juce::Component, private juce::Timer
{
public:
    PanelActivacion();

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override {}

    /** Sólo para las capturas: muestra un resultado sin conectarse. */
    void mostrar (Licencia::Resultado r);

private:
    void timerCallback() override;
    void activar();
    bool chico() const { return getHeight() < 400; }
    juce::Rectangle<int> tarjeta() const;

    juce::SharedResourcePointer<Licencia> licencia;
    juce::TextEditor clave;
    juce::TextButton botonActivar { "Activar" }, pegar { "Pegar" }, comprar { "Comprar" };
    juce::Rectangle<int> zonaTitulo, zonaTexto, zonaMensaje;
    juce::String aviso;
    bool avisoMalo = false, esperando = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanelActivacion)
};

} // namespace culpable
