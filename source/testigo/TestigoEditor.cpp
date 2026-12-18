#include "TestigoEditor.h"

namespace culpable
{

using namespace estilo;

TestigoEditor::TestigoEditor (TestigoProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&laf);

    nombre.setEditable (false, true, false);
    nombre.setFont (titulo (16.0f));
    nombre.setColour (juce::Label::textColourId, color::tiza);
    nombre.setColour (juce::Label::textWhenEditingColourId, color::tiza);
    nombre.setColour (juce::Label::backgroundWhenEditingColourId, color::hundido);
    nombre.setTooltip (T ("Doble clic para cambiar el nombre (si el DAW no lo manda solo)"));
    nombre.onTextChange = [this] { proc.setNombreManual (nombre.getText()); };
    addAndMakeVisible (nombre);

    posicion.addItem (T ("Pista (último en la cadena)"), 1);
    posicion.addItem (T ("Bus o grupo (junta varias pistas)"), 3);
    posicion.addItem (T ("Retorno de reverb o delay"), 2);
    for (int i = 1; i <= 8; ++i)
        posicion.addItem (T ("Cadena de la voz: paso ") + juce::String (i), 10 + i);
    posicion.onChange = [this]
    {
        const int id = posicion.getSelectedId();
        if (id == 1) proc.setPosicion (bus::posPista, 1);
        else if (id == 2) proc.setPosicion (bus::posRetorno, 1);
        else if (id == 3) proc.setPosicion (bus::posBus, 1);
        else proc.setPosicion (bus::posCadenaVoz, id - 10);
    };
    posicion.setTooltip (T ("Dónde está este Testigo. En un bus (por ejemplo el de batería) no hace falta un Testigo en cada pista: "
                            "el Detective acusa al bus entero. En la cadena de la voz, el paso 1 va primero y la Víctima al final."));
    addAndMakeVisible (posicion);

    tipo.onChange = [this] { proc.setTipo (tipo.getSelectedId() == 1 ? -1 : tipo.getSelectedId() - 2); };
    tipo.setTooltip (T ("Qué tiene adentro este canal. Si hay un bus de un tipo, las pistas de ese mismo tipo "
                        "no se cuentan aparte (ya entran al master por el bus)."));
    addAndMakeVisible (tipo);

    apelar.setClickingTogglesState (true);
    apelar.setTooltip (T ("Apelar: escuchar cómo estaba antes de la sentencia"));
    apelar.onClick = [this] { proc.apelar (apelar.getToggleState()); };
    anular.setTooltip (T ("Deshacer la sentencia en esta pista"));
    anular.onClick = [this] { proc.anularSentencia(); };
    addAndMakeVisible (apelar);
    addAndMakeVisible (anular);

    proc.addChangeListener (this);
    setSize (340, 236);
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
    const int id = proc.posicion == bus::posPista ? 1 : proc.posicion == bus::posRetorno ? 2
                 : proc.posicion == bus::posBus ? 3 : 10 + proc.paso;
    posicion.setSelectedId (id, juce::dontSendNotification);

    tipo.clear (juce::dontSendNotification);
    tipo.addItem (T ("Tipo: ") + bus::nombreTipoCanal (bus::adivinarTipoCanal (proc.nombre())) + T (" (por el nombre)"), 1);
    for (int t = 0; t < bus::cantidadTipos; ++t)
        tipo.addItem (T ("Tipo: ") + bus::nombreTipoCanal (t), t + 2);
    tipo.setSelectedId (proc.tipoManual < 0 ? 1 : proc.tipoManual + 2, juce::dontSendNotification);
    tipo.setVisible (proc.posicion != bus::posCadenaVoz);
    apelar.setVisible (proc.haySentencia());
    anular.setVisible (proc.haySentencia());
    apelar.setToggleState (proc.sentenciaSuspendida(), juce::dontSendNotification);
    repaint();
}

void TestigoEditor::paint (juce::Graphics& g)
{
    g.fillAll (color::fondo);
    auto r = getLocalBounds().toFloat().reduced (10.0f);
    dibujarChasis (g, r, 14.0f);

    auto cab = r.reduced (16.0f, 12.0f).removeFromTop (14.0f);
    g.setColour (color::rojo);
    g.fillRoundedRectangle (cab.removeFromLeft (3.0f).reduced (0.0f, 1.0f), 1.5f);
    cab.removeFromLeft (8.0f);
    g.setColour (color::gris);
    g.setFont (rotulo (10.0f));
    g.drawText (proc.posicion == bus::posBus ? T ("CULPABLE · TESTIGO DE BUS") : T ("CULPABLE · TESTIGO"), cab, juce::Justification::centredLeft);
    g.setColour (color::rojo);
    g.setFont (titulo (22.0f));
    g.drawText ("#" + juce::String (proc.numero()).paddedLeft ('0', 2), r.reduced (16.0f, 8.0f).removeFromTop (32.0f),
                juce::Justification::topRight);

    // Medidor
    dibujarModulo (g, medidor.toFloat().expanded (3.0f), 5.0f);
    const float n = juce::jlimit (0.0f, 1.0f, (proc.nivelDb() + 60.0f) / 60.0f);
    g.setColour (n > 0.95f ? color::rojo : color::verde.withAlpha (0.85f));
    g.fillRoundedRectangle (medidor.toFloat().withWidth ((float) medidor.getWidth() * n), 2.0f);

    // Sentencia
    auto s = getLocalBounds().reduced (26, 0).withTop (apelar.getY()).withHeight (apelar.getHeight()).toFloat();
    g.setColour (proc.haySentencia() ? color::rojo : color::gris);
    g.setFont (maquina (11.0f, proc.haySentencia()));
    if (proc.haySentencia())
        s = s.withTrimmedRight (156.0f);
    g.drawFittedText ((proc.haySentencia() ? T ("SENTENCIA: ") : juce::String()) + proc.textoSentencia(),
                      s.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
}

void TestigoEditor::resized()
{
    auto r = getLocalBounds().reduced (26, 22);
    r.removeFromTop (16);
    nombre.setBounds (r.removeFromTop (26).withTrimmedRight (60).translated (-4, 0));
    r.removeFromTop (8);
    posicion.setBounds (r.removeFromTop (28));
    r.removeFromTop (6);
    tipo.setBounds (r.removeFromTop (28));
    r.removeFromTop (12);
    medidor = r.removeFromTop (4);
    r.removeFromTop (10);
    auto abajo = r.removeFromTop (28);
    anular.setBounds (abajo.removeFromRight (70));
    abajo.removeFromRight (6);
    apelar.setBounds (abajo.removeFromRight (70));
}

} // namespace culpable
