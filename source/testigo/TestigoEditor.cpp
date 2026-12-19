#include "TestigoEditor.h"

namespace culpable
{

using namespace estilo;

TestigoEditor::TestigoEditor (TestigoProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);

    nombre.setEditable (false, true, false);
    nombre.setFont (maquina (14.0f, true));
    nombre.setColour (juce::Label::textColourId, color::tinta);
    nombre.setColour (juce::Label::textWhenEditingColourId, color::tinta);
    nombre.setColour (juce::Label::backgroundWhenEditingColourId, juce::Colour (0xfff4ecd6));
    nombre.setTooltip (T ("Doble clic para cambiar el nombre (si el DAW no lo manda solo)"));
    nombre.onTextChange = [this] { proc.setNombreManual (nombre.getText()); };
    addAndMakeVisible (nombre);

    posicion.addItem (T ("Pista (último en la cadena)"), 1);
    posicion.addItem (T ("Retorno de reverb o delay"), 2);
    for (int i = 1; i <= 8; ++i)
        posicion.addItem (T ("Cadena de la voz: paso ") + juce::String (i), 10 + i);
    posicion.onChange = [this]
    {
        const int id = posicion.getSelectedId();
        if (id == 1) proc.setPosicion (bus::posPista, 1);
        else if (id == 2) proc.setPosicion (bus::posRetorno, 1);
        else proc.setPosicion (bus::posCadenaVoz, id - 10);
    };
    posicion.setTooltip (T ("En la cadena de la voz: el paso 1 va primero (la toma cruda); la Víctima va al final."));
    addAndMakeVisible (posicion);

    apelar.setClickingTogglesState (true);
    apelar.setTooltip (T ("Apelar: escuchar cómo estaba antes de la sentencia"));
    apelar.onClick = [this] { proc.apelar (apelar.getToggleState()); };
    anular.setTooltip (T ("Deshacer la sentencia en esta pista"));
    anular.onClick = [this] { proc.anularSentencia(); };
    addAndMakeVisible (apelar);
    addAndMakeVisible (anular);

    proc.addChangeListener (this);
    setSize (320, 178);
    sincronizar();
    startTimerHz (20);
}

TestigoEditor::~TestigoEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void TestigoEditor::sincronizar()
{
    nombre.setText (proc.nombre(), juce::dontSendNotification);
    const int id = proc.posicion == bus::posPista ? 1 : proc.posicion == bus::posRetorno ? 2 : 10 + proc.paso;
    posicion.setSelectedId (id, juce::dontSendNotification);
    apelar.setVisible (proc.haySentencia());
    anular.setVisible (proc.haySentencia());
    apelar.setToggleState (proc.sentenciaSuspendida(), juce::dontSendNotification);
    repaint();
}

void TestigoEditor::paint (juce::Graphics& g)
{
    ambiente.dibujar (g, getLocalBounds());
    auto r = getLocalBounds().toFloat().reduced (8.0f);

    // Plaquita de identificación
    sombraSuave (g, r.reduced (2.0f), 8.0f, 0.6f, 3.0f);
    g.setColour (color::manila);
    g.fillRoundedRectangle (r, 6.0f);
    sombrear (g, r, 6.0f, 1.0f);
    g.setColour (color::manilaOscuro);
    g.drawRoundedRectangle (r, 6.0f, 2.0f);

    auto cab = r.reduced (12.0f, 8.0f).removeFromTop (30.0f);
    g.setColour (color::tinta);
    g.setFont (maquina (11.0f, true));
    g.drawText (T ("CULPABLE · TESTIGO"), cab.removeFromTop (12.0f), juce::Justification::centredLeft);
    g.setColour (color::rojo);
    g.setFont (titulo (24.0f));
    g.drawText ("#" + juce::String (proc.numero()).paddedLeft ('0', 2), r.reduced (12.0f, 6.0f).removeFromTop (34.0f),
                juce::Justification::topRight);

    // Medidor
    const auto m = medidor.toFloat();
    g.setColour (color::tinta.withAlpha (0.25f));
    g.fillRoundedRectangle (m, 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.drawHorizontalLine ((int) m.getY(), m.getX(), m.getRight());
    const float n = juce::jlimit (0.0f, 1.0f, (proc.nivelDb() + 60.0f) / 60.0f);
    const auto c = n > 0.95f ? color::rojo : color::verde;
    const auto lleno = m.withWidth (m.getWidth() * n);
    if (n > 0.0f)
    {
        g.setColour (c.withAlpha (0.25f));
        g.fillRoundedRectangle (lleno.expanded (1.5f), 3.0f);
        g.setGradientFill (juce::ColourGradient (c.brighter (0.45f), 0.0f, lleno.getY(), c, 0.0f, lleno.getBottom(), false));
        g.fillRoundedRectangle (lleno, 2.0f);
    }

    // Sentencia
    auto s = getLocalBounds().reduced (20, 0).withTop (130).withHeight (20).toFloat();
    g.setColour (proc.haySentencia() ? color::rojo : color::tinta.withAlpha (0.6f));
    g.setFont (maquina (11.0f, proc.haySentencia()));
    if (proc.haySentencia())
        s = s.withTrimmedRight (140.0f);
    g.drawFittedText ((proc.haySentencia() ? T ("SENTENCIA: ") : juce::String()) + proc.textoSentencia(),
                      s.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
}

void TestigoEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 16);
    r.removeFromTop (12);
    nombre.setBounds (r.removeFromTop (24).withTrimmedRight (60).translated (-4, 0));
    r.removeFromTop (6);
    posicion.setBounds (r.removeFromTop (26));
    r.removeFromTop (8);
    medidor = r.removeFromTop (6);
    r.removeFromTop (10);
    auto abajo = r.removeFromTop (24);
    anular.setBounds (abajo.removeFromRight (66));
    abajo.removeFromRight (6);
    apelar.setBounds (abajo.removeFromRight (66));
}

} // namespace culpable
