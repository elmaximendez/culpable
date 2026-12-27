#include "PanelActivacion.h"

namespace culpable
{

using namespace estilo;

PanelActivacion::PanelActivacion()
{
    clave.setFont (fuente (13.5f));
    clave.setIndents (12, 0);
    clave.setJustification (juce::Justification::centredLeft);
    clave.setTitle (T ("Clave de Culpable"));
    clave.onReturnKey = [this] { activar(); };
    addAndMakeVisible (clave);

    setTono (botonActivar, Tono::principal);
    botonActivar.onClick = [this] { activar(); };
    addAndMakeVisible (botonActivar);

    // Algunos DAWs se quedan con Ctrl+V: el botón pega igual.
    pegar.onClick = [this] { clave.setText (juce::SystemClipboard::getTextFromClipboard().trim(), false); };
    addAndMakeVisible (pegar);

    setTono (comprar, Tono::suave);
    comprar.onClick = [] { juce::URL (Licencia::kDondeComprar).launchInDefaultBrowser(); };
    addAndMakeVisible (comprar);

    lookAndFeelChanged();
    setVisible (! licencia->activa());
    startTimerHz (5);
}

void PanelActivacion::lookAndFeelChanged()
{
    clave.setTextToShowWhenEmpty (T ("Pegá tu clave"), color::suave);
    clave.setColour (juce::TextEditor::backgroundColourId, color::superficie);
    clave.applyColourToAllText (color::texto);
}

void PanelActivacion::activar()
{
    if (licencia->trabajando())
        return;
    esperando = true;
    avisoMalo = false;
    aviso = T ("Verificando la clave...");
    licencia->pedirActivacion (clave.getText());
    botonActivar.setEnabled (false);
    repaint();
}

void PanelActivacion::mostrar (Licencia::Resultado r)
{
    aviso = Licencia::mensaje (r);
    avisoMalo = r != Licencia::Resultado::activada;
    repaint();
}

void PanelActivacion::timerCallback()
{
    licencia->revisar();
    if (esperando && ! licencia->trabajando())
    {
        esperando = false;
        mostrar (licencia->resultado());
    }
    botonActivar.setEnabled (! licencia->trabajando());
    if (isVisible() == licencia->activa())
    {
        setVisible (! licencia->activa());
        toFront (false);
    }
}

juce::Rectangle<int> PanelActivacion::tarjeta() const
{
    return chico() ? getLocalBounds().reduced (8) : getLocalBounds().withSizeKeepingCentre (500, 320);
}

void PanelActivacion::paint (juce::Graphics& g)
{
    dibujarFondo (g, getLocalBounds().toFloat()); // opaco: no se ve la ventana de atrás
    const auto t = tarjeta().toFloat();
    dibujarAurora (g, t, chico() ? 18.0f : kRadioPanel);

    g.setColour (color::texto);
    g.setFont (fuente (chico() ? 17.0f : 24.0f, Peso::semi));
    g.drawText (T ("Activá Culpable"), zonaTitulo, juce::Justification::centredLeft);

    g.setColour (color::suave);
    g.setFont (fuente (chico() ? 12.0f : 14.0f));
    g.drawFittedText (chico() ? T ("La clave está en el mail de tu compra. Activás una vez y vale para los tres plugins.")
                              : T ("La clave está en el mail de tu compra en Gumroad. Activás una sola vez y vale para los tres plugins. "
                                   "Después funciona sin internet. Mientras tanto el audio pasa sin cambios."),
                      zonaTexto, juce::Justification::topLeft, 4, 1.0f);

    if (aviso.isNotEmpty())
    {
        g.setColour (avisoMalo ? color::rojo : color::texto);
        g.setFont (fuente (chico() ? 12.0f : 13.5f, Peso::medio));
        g.drawFittedText (aviso, zonaMensaje, juce::Justification::topLeft, 2, 0.9f);
    }
}

void PanelActivacion::resized()
{
    const bool ch = chico();
    auto r = tarjeta().reduced (ch ? 14 : 32, ch ? 12 : 30);
    zonaTitulo = r.removeFromTop (ch ? 24 : 32);
    r.removeFromTop (ch ? 2 : 10);
    zonaTexto = r.removeFromTop (ch ? 34 : 64);
    r.removeFromTop (ch ? 6 : 12);
    auto fila = r.removeFromTop (ch ? 32 : 40);
    pegar.setBounds (fila.removeFromRight (72));
    fila.removeFromRight (6);
    clave.setBounds (fila);
    r.removeFromTop (ch ? 8 : 12);
    fila = r.removeFromTop (ch ? 32 : 40);
    botonActivar.setBounds (fila.removeFromLeft (ch ? 110 : 140));
    fila.removeFromLeft (8);
    comprar.setBounds (fila.removeFromLeft (ch ? 90 : 110));
    r.removeFromTop (ch ? 6 : 12);
    zonaMensaje = r;
}

} // namespace culpable
