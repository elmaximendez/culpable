#include "TestigoEditor.h"

namespace culpable
{

using namespace estilo;

TestigoEditor::TestigoEditor (TestigoProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);
    versionTemaVista = versionTema();

    nombre.setEditable (false, true, false);
    nombre.setFont (fuente (17.0f, Peso::semi));
    nombre.setColour (juce::Label::textColourId, color::texto);
    nombre.setTooltip (T ("Doble clic para cambiar el nombre (si el DAW no lo manda solo)"));
    nombre.onTextChange = [this] { proc.setNombreManual (nombre.getText()); };
    addAndMakeVisible (nombre);

    posicion.addItem (T ("Pista (último en la cadena)"), 1);
    posicion.addItem (T ("Retorno de reverb o delay"), 2);
    posicion.addItem (T ("Coros o dobles de la voz"), 3);
    posicion.addItem (T ("Beat (el instrumental entero)"), 4);
    posicion.addSectionHeading (T ("Cadena de la voz"));
    for (int i = 1; i <= 8; ++i)
        posicion.addItem (T ("Cadena de la voz: paso ") + juce::String (i), 10 + i);
    posicion.onChange = [this]
    {
        const int id = posicion.getSelectedId();
        if (id == 1) proc.setPosicion (bus::posPista, 1);
        else if (id == 2) proc.setPosicion (bus::posRetorno, 1);
        else if (id == 3) proc.setPosicion (bus::posCoros, 1);
        else if (id == 4) proc.setPosicion (bus::posBeat, 1);
        else proc.setPosicion (bus::posCadenaVoz, id - 10);
    };
    posicion.setTooltip (T ("Dónde está este Testigo. En la cadena de la voz: el paso 1 va primero (la toma cruda); la Víctima va al final."));
    addAndMakeVisible (posicion);

    apelar.setClickingTogglesState (true);
    apelar.setTooltip (T ("Apelar: escuchar cómo estaba antes de la sentencia"));
    apelar.onClick = [this] { proc.apelar (apelar.getToggleState()); };
    anular.setTooltip (T ("Deshacer la sentencia en esta pista"));
    anular.onClick = [this] { proc.anularSentencia(); };
    addAndMakeVisible (apelar);
    addAndMakeVisible (anular);

    proc.addChangeListener (this);
    setSize (340, 200);
    sincronizar();
    startTimerHz (20);
}

TestigoEditor::~TestigoEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void TestigoEditor::timerCallback()
{
    if (++ticks % 20 == 0)
        aplicarTema();
    if (versionTema() != versionTemaVista)
    {
        versionTemaVista = versionTema();
        laf.aplicarColores();
        nombre.setColour (juce::Label::textColourId, color::texto);
        sendLookAndFeelChange();
        repaint();
    }
    repaint (medidor.expanded (2));
}

void TestigoEditor::sincronizar()
{
    nombre.setText (proc.nombre(), juce::dontSendNotification);
    const int id = proc.posicion == bus::posPista ? 1 : proc.posicion == bus::posRetorno ? 2
                 : proc.posicion == bus::posCoros ? 3 : proc.posicion == bus::posBeat ? 4 : 10 + proc.paso;
    posicion.setSelectedId (id, juce::dontSendNotification);
    apelar.setVisible (proc.haySentencia());
    anular.setVisible (proc.haySentencia());
    apelar.setToggleState (proc.sentenciaSuspendida(), juce::dontSendNotification);
    repaint();
}

void TestigoEditor::paint (juce::Graphics& g)
{
    dibujarFondo (g, getLocalBounds().toFloat());
    auto r = getLocalBounds().toFloat().reduced (8.0f);
    dibujarAurora (g, r, 18.0f);

    // Cabecera: la marca y el número del Testigo
    auto cab = r.reduced (14.0f, 12.0f).removeFromTop (24.0f);
    dibujarMarca (g, cab.withWidth (190.0f).withSizeKeepingCentre (190.0f, 22.0f), "Testigo");
    const auto numero = "#" + juce::String (proc.numero()).paddedLeft ('0', 2);
    dibujarEtiqueta (g, { cab.getRight() - anchoEtiqueta (numero, 24.0f), cab.getCentreY() }, numero, color::texto, true, 24.0f);

    // Medidor
    g.setColour (color::superficie.withAlpha (temaOscuro() ? 0.25f : 0.7f));
    g.fillRoundedRectangle (medidor.toFloat(), 3.0f);
    const float n = juce::jlimit (0.0f, 1.0f, (proc.nivelDb() + 60.0f) / 60.0f);
    if (n > 0.0f)
    {
        g.setColour (n > 0.95f ? color::rojo : color::verde);
        g.fillRoundedRectangle (medidor.toFloat().withWidth (std::max (6.0f, (float) medidor.getWidth() * n)), 3.0f);
    }

    // Sentencia
    auto s = zonaSentencia.toFloat();
    if (proc.haySentencia())
    {
        g.setColour (color::rojo);
        g.setFont (fuente (12.0f, Peso::semi));
        g.drawFittedText (T ("Sentencia: ") + proc.textoSentencia(), s.toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
    }
    else
    {
        g.setColour (color::suave);
        g.setFont (fuente (12.0f));
        g.drawFittedText (proc.textoSentencia().isNotEmpty() ? proc.textoSentencia() : T ("Sin sentencia: sólo escucho y le cuento al Detective."),
                          s.toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
    }
}

void TestigoEditor::resized()
{
    auto r = getLocalBounds().reduced (22, 20);
    r.removeFromTop (30);
    nombre.setBounds (r.removeFromTop (26).translated (-4, 0));
    r.removeFromTop (6);
    posicion.setBounds (r.removeFromTop (32));
    r.removeFromTop (10);
    medidor = r.removeFromTop (6);
    r.removeFromTop (10);
    zonaSentencia = r;
    if (proc.haySentencia())
    {
        auto abajo = r.removeFromRight (140).withSizeKeepingCentre (140, 28);
        anular.setBounds (abajo.removeFromRight (68));
        abajo.removeFromRight (4);
        apelar.setBounds (abajo);
        zonaSentencia = r.withTrimmedRight (8);
    }
}

} // namespace culpable
