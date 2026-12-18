#include "VictimaEditor.h"

#include "../core/Ajustes.h"

namespace culpable
{

using namespace estilo;

namespace
{
constexpr int kCabecera = 56;
constexpr int kPie = 60;
constexpr int kMargen = 16;
} // namespace

// ============================================================================
VictimaEditor::VentanaPrevia::VentanaPrevia()
{
    abrir.onClick = [this]
    {
        if (noMostrar.getToggleState())
        {
            ajustes().setValue ("noMostrarVentanaPrevia", true);
            ajustes().saveIfNeeded();
        }
        if (alAbrir) alAbrir();
    };
    todavia.onClick = [this] { if (alCancelar) alCancelar(); };
    abrir.setColour (juce::TextButton::buttonColourId, color::rojo);
    abrir.setColour (juce::TextButton::textColourOffId, color::tiza);
    addAndMakeVisible (abrir);
    addAndMakeVisible (todavia);
    addAndMakeVisible (noMostrar);
}

void VictimaEditor::VentanaPrevia::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto r = getLocalBounds().toFloat().withSizeKeepingCentre (540.0f, 250.0f);
    dibujarExpediente (g, r, T ("EXPEDIENTE NUEVO"));
    auto t = r.reduced (28.0f).withTrimmedTop (18.0f);
    g.setColour (color::tiza);
    g.setFont (titulo (20.0f));
    g.drawText (T ("Antes de abrir el expediente"), t.removeFromTop (30.0f), juce::Justification::centredLeft);
    g.setColour (color::tinta);
    g.setFont (maquina (13.0f));
    g.drawFittedText (T ("Culpable va a estudiar esta toma ese por ese. Si después editás, movés o "
                         "reemplazás la voz, la evidencia deja de coincidir y vas a tener que reabrir el caso."),
                      t.removeFromTop (100.0f).toNearestInt(), juce::Justification::topLeft, 6);
}

void VictimaEditor::VentanaPrevia::resized()
{
    auto r = getLocalBounds().withSizeKeepingCentre (540, 250).reduced (28);
    auto abajo = r.removeFromBottom (34);
    abrir.setBounds (abajo.removeFromLeft (170));
    abajo.removeFromLeft (12);
    todavia.setBounds (abajo.removeFromLeft (140));
    noMostrar.setBounds (abajo.withTrimmedLeft (12));
}

// ============================================================================
VictimaEditor::VictimaEditor (VictimaProcessor& p)
    : AudioProcessorEditor (p), proc (p), linea (p), escena (p)
{
    setLookAndFeel (&laf);

    // --- Cabecera ---------------------------------------------------------------
    plaquita.setTexto (T ("INVESTIGACIÓN · SIN ARA"));
    addAndMakeVisible (plaquita);

    artista.setFont (maquina (13.0f));
    artista.setTextToShowWhenEmpty (T ("Artista"), color::gris);
    artista.setIndents (10, 0);
    artista.setJustification (juce::Justification::centredLeft);
    artista.setText (proc.artista, false);
    artista.onTextChange = [this] { proc.artista = artista.getText(); };
    artista.setTooltip (T ("El perfil de la voz (dónde están sus eses) se guarda por artista"));
    addAndMakeVisible (artista);

    for (int i = 0; i < 6; ++i)
        genero.addItem (T ("Código penal: ") + nombreGenero (i), i + 1);
    genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
    genero.onChange = [this] { proc.cambiarGenero (genero.getSelectedId() - 1); linea.repaint(); };
    genero.setTooltip (T ("Cuánta sibilancia se tolera según el género"));
    addAndMakeVisible (genero);

    sobrio.setToggleState (proc.sobrio, juce::dontSendNotification);
    sobrio.setTooltip (T ("Modo sobrio: sin animaciones, para sesiones largas"));
    sobrio.onClick = [this]
    {
        proc.sobrio = sobrio.getToggleState();
        informe.setSobrio (proc.sobrio);
    };
    addAndMakeVisible (sobrio);

    // --- Caso -------------------------------------------------------------------
    botonAbrir.setColour (juce::TextButton::buttonColourId, color::rojo);
    botonAbrir.setColour (juce::TextButton::textColourOffId, color::tiza);
    botonAbrir.onClick = [this] { botonCaso(); };
    addAndMakeVisible (botonAbrir);
    botonCancelar.onClick = [this] { proc.cancelarInvestigacion(); };
    addChildComponent (botonCancelar);

    informe.setAlto (12.0f);
    informe.setLineas (3);
    informe.setColorTinta (color::tinta);
    informe.setSobrio (proc.sobrio);
    addAndMakeVisible (informe);

    cadena.setFont (maquina (11.0f));
    cadena.setColour (juce::Label::textColourId, color::gris);
    cadena.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (cadena);

    reabrir.onClick = [this] { botonCaso(); };
    reabrir.setColour (juce::TextButton::buttonColourId, color::cinta);
    reabrir.setColour (juce::TextButton::textColourOffId, color::negro);
    addChildComponent (reabrir);

    // --- Línea de eses ------------------------------------------------------------
    linea.alCambiarSeleccion = [this] { refrescarFicha(); };
    linea.alCambiarValores = [this] { refrescarFicha(); };
    addAndMakeVisible (linea);

    ajuste.setSliderStyle (juce::Slider::LinearHorizontal);
    ajuste.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    ajuste.setRange (-24.0, 0.0, 0.5);
    ajuste.setDoubleClickReturnValue (true, 0.0);
    ajuste.setTooltip (T ("Cuánto se baja lo elegido (doble clic: no tocar)"));
    ajuste.onDragStart = [this] { ajustePrevio = (float) ajuste.getValue(); };
    ajuste.onValueChange = [this]
    {
        const auto sel = objetivo();
        const float v = (float) ajuste.getValue();
        if (sel.size() == 1)
            proc.setGanancia (sel.front(), v);
        else
            proc.moverGanancias (sel, v - ajustePrevio);
        ajustePrevio = v;
        linea.repaint();
        repaint (zonaFicha);
    };
    addAndMakeVisible (ajuste);

    sola.setTooltip (T ("Escuchar sólo esta ese (con el transporte parado)"));
    contexto.setTooltip (T ("Escucharla con la frase alrededor (con el transporte parado)"));
    todas.setTooltip (T ("Elegir todas las eses"));
    sola.onClick = [this] { if (auto s = objetivo(); s.size() == 1) proc.escuchar (s.front(), false); };
    contexto.onClick = [this] { if (auto s = objetivo(); s.size() == 1) proc.escuchar (s.front(), true); };
    todas.onClick = [this] { linea.seleccionarTodas(); };
    for (auto* b : { &sola, &contexto, &todas })
        addAndMakeVisible (*b);

    // --- Sentencia ----------------------------------------------------------------
    sugerida.setTooltip (T ("Sentencia sugerida: pone cada ese según el código penal del género, sin que la palabra se deje de entender"));
    ejecutar.setTooltip (T ("Aplica la sentencia: sólo actúa sobre las eses, con lo que marca cada una"));
    apelarAntes.setTooltip (T ("Apelar: escuchar cómo estaba, con el mismo volumen"));
    deshacer.setTooltip (T ("Vuelve las eses a como estaban y deja de aplicar la sentencia"));
    sugerida.onClick = [this] { proc.sentenciaSugerida(); };
    ejecutar.onClick = [this] { proc.ejecutarSentencia(); };
    ejecutar.setColour (juce::TextButton::buttonColourId, color::rojo);
    ejecutar.setColour (juce::TextButton::textColourOffId, color::tiza);
    apelarAntes.setClickingTogglesState (true);
    apelarDespues.setClickingTogglesState (true);
    apelarAntes.setRadioGroupId (88);
    apelarDespues.setRadioGroupId (88);
    apelarAntes.onClick = [this] { if (apelarAntes.getToggleState()) proc.apelar (true); };
    apelarDespues.onClick = [this] { if (apelarDespues.getToggleState()) proc.apelar (false); };
    deshacer.onClick = [this] { proc.deshacer(); };
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer })
        addAndMakeVisible (*b);

    addAndMakeVisible (escena);

    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (960, 760, 2400, 1400);
    setSize (1000, 860);
    sincronizar();
    startTimerHz (30);
}

VictimaEditor::~VictimaEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void VictimaEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    sincronizar();
}

void VictimaEditor::sincronizar()
{
    using E = VictimaProcessor::Estado;
    const auto est = proc.estado();

    if (proc.versionCaso() != versionVista || est != estadoVisto)
    {
        versionVista = proc.versionCaso();
        linea.actualizar();
    }
    estadoVisto = est;

    // El código penal lo dicta el Detective del master cuando está en la sesión.
    if (genero.getSelectedId() != proc.genero + 1)
    {
        genero.setSelectedId (proc.genero + 1, juce::dontSendNotification);
        linea.repaint();
    }
    genero.setEnabled (! proc.codigoDelDetective());
    genero.setTooltip (proc.codigoDelDetective() ? T ("Lo dicta el Detective del master: cambialo ahí y cambia en todas las pistas")
                                                 : T ("Cuánta sibilancia se tolera según el género"));

    switch (est)
    {
        case E::sinCaso:      botonAbrir.setButtonText ("Abrir el caso"); break;
        case E::investigando: botonAbrir.setButtonText (T ("Cerrar investigación")); break;
        case E::analizando:   botonAbrir.setButtonText (T ("Analizando...")); break;
        case E::casoAbierto:  botonAbrir.setButtonText ("Reabrir caso"); break;
    }
    botonAbrir.setEnabled (est != E::analizando);
    botonCancelar.setVisible (est == E::investigando);

    juce::String t = proc.informe();
    if (est == E::investigando)
        t << T ("\nEscuché ") << formatoTiempo (proc.segundosEscuchados()) << T (" de la toma")
          << (proc.estaSonando() ? T (" · grabando evidencia") : T (" · en pausa"));
    informe.escribir (t);

    const auto textoCadena = proc.informeCadena().trim();
    // Una línea: la conclusión (la última línea con texto); el detalle queda en el tooltip.
    juce::StringArray lineas;
    lineas.addLines (textoCadena);
    lineas.trim();
    lineas.removeEmptyStrings();
    juce::String conclusion = lineas.isEmpty() ? juce::String() : lineas[lineas.size() - 1];
    if (conclusion.startsWithIgnoreCase (T ("CADENA DE CUSTODIA")))
        conclusion = conclusion.fromFirstOccurrenceOf (":", false, false).trim();
    cadena.setText (conclusion.isEmpty() ? juce::String() : T ("Cadena de custodia · ") + conclusion, juce::dontSendNotification);
    cadena.setTooltip (textoCadena);

    const bool hayCaso = est == E::casoAbierto && ! proc.evidencias().empty();
    for (auto* b : { &sugerida, &ejecutar, &apelarAntes, &apelarDespues, &deshacer, &todas })
        b->setEnabled (hayCaso);
    apelarAntes.setEnabled (hayCaso && proc.sentenciaEjecutada());
    apelarDespues.setEnabled (hayCaso && proc.sentenciaEjecutada());
    deshacer.setEnabled (hayCaso && (proc.sentenciaEjecutada() || proc.puedeDeshacer()));
    ejecutar.setButtonText (proc.sentenciaEjecutada() ? T ("Sentencia en ejecución") : T ("Ejecutar sentencia"));
    apelarAntes.setToggleState (proc.escuchandoAntes(), juce::dontSendNotification);
    apelarDespues.setToggleState (! proc.escuchandoAntes(), juce::dontSendNotification);
    apelarAntes.setButtonText (proc.escuchandoAntes() ? T ("Antes (") + textoDb (proc.compensacionAntesDb()) + ")" : T ("Antes"));

    if (reabrir.isVisible() != proc.evidenciaAlterada())
    {
        reabrir.setVisible (proc.evidenciaAlterada());
        resized();
    }
    refrescarFicha();
    escena.sincronizar();
    linea.repaint();
    repaint();
}

std::vector<int> VictimaEditor::objetivo() const
{
    auto sel = linea.seleccionadas();
    if (sel.empty() && linea.eseActual() >= 0 && ! proc.estaSonando())
        sel.push_back (linea.eseActual());
    return sel;
}

void VictimaEditor::refrescarFicha()
{
    const auto sel = objetivo();
    const auto& caso = proc.evidencias();
    const bool hay = ! sel.empty() && proc.estado() == VictimaProcessor::Estado::casoAbierto;
    ajuste.setEnabled (hay);
    if (hay && ! ajuste.isMouseButtonDown())
    {
        const float v = caso[(size_t) sel.front()].gananciaDb;
        ajuste.setValue (v, juce::dontSendNotification);
        ajustePrevio = v;
    }
    else if (! hay)
    {
        ajuste.setValue (0.0, juce::dontSendNotification);
    }
    const bool una = hay && sel.size() == 1 && ! proc.estaSonando();
    sola.setEnabled (una);
    contexto.setEnabled (una);
    repaint (zonaFicha);
}

void VictimaEditor::botonCaso()
{
    using E = VictimaProcessor::Estado;
    if (proc.estado() == E::investigando)
    {
        proc.cerrarInvestigacion();
        return;
    }
    if (ajustes().getBoolValue ("noMostrarVentanaPrevia", false))
    {
        abrirDeVerdad();
        return;
    }
    ventanaPrevia = std::make_unique<VentanaPrevia>();
    ventanaPrevia->alAbrir = [this] { ventanaPrevia.reset(); abrirDeVerdad(); };
    ventanaPrevia->alCancelar = [this] { ventanaPrevia.reset(); };
    addAndMakeVisible (*ventanaPrevia);
    ventanaPrevia->setBounds (getLocalBounds());
}

void VictimaEditor::abrirDeVerdad()
{
    // Sin letra: las eses se detectan sólo desde el audio, todas juntas en la línea.
    proc.letra.clear();
    proc.artista = artista.getText();
    proc.abrirCaso();
}

void VictimaEditor::timerCallback()
{
    linea.tick();
    escena.tick();
    if (proc.estaSonando() && linea.seleccionadas().empty())
        refrescarFicha();
    if (proc.estado() == VictimaProcessor::Estado::investigando && ! proc.sobrio)
    {
        barrido = std::fmod (barrido + 0.008f, 1.0f);
        repaint (zonaLinea.expanded (12));
    }
}

void VictimaEditor::paint (juce::Graphics& g)
{
    g.fillAll (color::fondo);

    // Una luz tenue desde arriba, como una lámpara sobre la mesa.
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.035f), (float) getWidth() * 0.5f, (float) kCabecera,
                                             juce::Colours::transparentWhite, (float) getWidth() * 0.5f, (float) getHeight() * 0.8f, true));
    g.fillRect (getLocalBounds().withTrimmedTop (kCabecera));

    // Cabecera
    auto cab = getLocalBounds().removeFromTop (kCabecera).toFloat();
    g.setColour (color::pared);
    g.fillRect (cab);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawHorizontalLine (kCabecera - 1, 0.0f, (float) getWidth());
    auto marca = cab.reduced ((float) kMargen + 2.0f, 0.0f);
    g.setColour (color::rojo);
    g.setFont (titulo (22.0f).withExtraKerningFactor (0.08f));
    g.drawText ("CULPABLE", marca.removeFromLeft (140.0f), juce::Justification::centredLeft);
    g.setColour (color::manilaOscuro);
    g.fillRect (marca.removeFromLeft (1.0f).reduced (0.0f, 18.0f));
    marca.removeFromLeft (12.0f);
    g.setColour (color::tinta);
    g.setFont (rotulo (12.0f));
    g.drawText (T ("VÍCTIMA"), marca.removeFromLeft (80.0f), juce::Justification::centredLeft);

    // Caso
    dibujarChasis (g, zonaCaso.toFloat());
    if (proc.estado() == VictimaProcessor::Estado::casoAbierto && proc.sentenciaEjecutada())
        dibujarSello (g, juce::Rectangle<float> (150.0f, 40.0f).withCentre ({ (float) zonaCaso.getRight() - 100.0f, (float) zonaCaso.getCentreY() }),
                      proc.escuchandoAntes() ? T ("APELACIÓN") : T ("SENTENCIADA"), color::rojo, -0.12f, 0.8f);

    // Alerta de evidencia alterada
    if (proc.evidenciaAlterada())
    {
        auto banda = zonaAlerta.toFloat();
        dibujarSombra (g, banda, 8.0f, 0.6f);
        g.setColour (color::cinta);
        g.fillRoundedRectangle (banda, 8.0f);
        g.setColour (color::negro);
        g.setFont (maquina (12.0f, true));
        g.drawText (T ("EVIDENCIA ALTERADA · la voz cambió desde el análisis"), banda.reduced (14.0f, 0.0f), juce::Justification::centredLeft);
    }

    // Línea: la pantalla de vidrio
    dibujarPantalla (g, zonaLinea.toFloat(), proc.estado() == VictimaProcessor::Estado::investigando ? color::cinta : juce::Colours::transparentBlack);

    // Ficha de lo elegido
    dibujarChasis (g, zonaFicha.toFloat());
    {
        const auto& caso = proc.evidencias();
        const auto elegidas = linea.seleccionadas();
        const auto sel = objetivo();
        const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
        auto t = zonaTextoFicha.toFloat();
        juce::String arriba, abajo;
        juce::Colour punto = color::gris;
        if (proc.estado() != VictimaProcessor::Estado::casoAbierto || caso.empty())
        {
            arriba = T ("Nada elegido");
            abajo = T ("Cuando haya caso, elegí eses en la línea para bajarlas.");
        }
        else if (sel.size() == 1)
        {
            const auto& e = caso[(size_t) sel.front()];
            punto = LineaDeEses::colorDe (e.tipo);
            arriba << (e.tipo == TipoEvidencia::aspereza ? T ("ASPEREZA #") : T ("ESE #")) << juce::String (e.numero).paddedLeft ('0', 3)
                   << T ("  ·  ") << formatoTiempoMs ((double) e.inicio / sr);
            if (elegidas.empty())
                arriba << (proc.estaSonando() ? T ("  ·  sonando") : T ("  ·  donde está el cabezal"));
            abajo << nombreTipo (e.tipo) << (e.letraConsonante.isNotEmpty() ? " (" + e.letraConsonante + ")" : juce::String())
                  << T ("  ·  ") << textoHz (e.frecuenciaHz)
                  << (e.peligroDb > 0 ? T ("  ·  se pasa ") + textoDb (e.peligroDb) : T ("  ·  dentro de lo tolerado"))
                  << (std::abs (e.sugeridaDb) > 0.05f ? T ("  ·  sugerida ") + textoDb (e.sugeridaDb) : juce::String());
        }
        else if (! sel.empty())
        {
            punto = color::tiza;
            arriba << (int) sel.size() << T (" eses elegidas");
            abajo = T ("Arrastrá cualquiera en la línea, o mové el control, y bajan todas juntas.");
        }
        else
        {
            arriba = T ("Nada elegido");
            abajo = T ("Clic en una ese, o arrastrá para elegir varias");
        }
        g.setColour (punto);
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ t.getX() + 4.0f, t.getY() + 13.0f }));
        t.removeFromLeft (16.0f);
        g.setColour (color::tiza);
        g.setFont (maquina (13.0f, true));
        g.drawText (arriba, t.removeFromTop (26.0f), juce::Justification::centredLeft, true);
        g.setColour (color::gris);
        g.setFont (maquina (11.0f));
        g.drawText (abajo, t, juce::Justification::centredLeft, true);

        // Valor del control
        if (ajuste.isEnabled())
        {
            g.setColour (ajuste.getValue() < -0.05 ? color::rojo : color::gris);
            g.setFont (maquina (13.0f, true));
            g.drawText (textoDb ((float) ajuste.getValue()), ajuste.getBounds().translated (ajuste.getWidth() + 6, 0).withWidth (70),
                        juce::Justification::centredLeft);
        }
    }

    // Pie
    auto pie = getLocalBounds().removeFromBottom (kPie).toFloat();
    g.setColour (color::pared);
    g.fillRect (pie);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawHorizontalLine ((int) pie.getY(), 0.0f, (float) getWidth());
    g.setColour (color::gris);
    g.setFont (rotulo (10.0f));
    g.drawText (T ("APELAR"), pie.withTrimmedLeft ((float) apelarAntes.getX() - 64.0f).removeFromLeft (56.0f), juce::Justification::centredRight);
}

void VictimaEditor::paintOverChildren (juce::Graphics& g)
{
    using E = VictimaProcessor::Estado;
    const auto s = zonaLinea.toFloat();

    if (proc.estado() == E::investigando || proc.estado() == E::analizando)
    {
        dibujarCinta (g, s.expanded (4.0f), T ("ESCENA DEL CRIMEN · NO PASAR"), 14.0f);
        if (! proc.sobrio && proc.estado() == E::investigando)
        {
            const float x = s.getX() + s.getWidth() * barrido;
            g.setGradientFill (juce::ColourGradient (color::cinta.withAlpha (0.0f), x - 80.0f, 0.0f,
                                                     color::cinta.withAlpha (0.18f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 80.0f, s.getY() + 18.0f, 80.0f, s.getHeight() - 36.0f));
        }
    }
}

void VictimaEditor::resized()
{
    auto r = getLocalBounds();

    // Cabecera
    auto cab = r.removeFromTop (kCabecera).reduced (kMargen, 0).withSizeKeepingCentre (getWidth() - 2 * kMargen, 30);
    sobrio.setBounds (cab.removeFromRight (90));
    cab.removeFromRight (12);
    genero.setBounds (cab.removeFromRight (190));
    cab.removeFromRight (8);
    artista.setBounds (cab.removeFromRight (150));
    cab.removeFromRight (12);
    cab.removeFromLeft (240); // marca
    plaquita.setVisible (cab.getWidth() >= 200);
    plaquita.setBounds (cab.removeFromRight (210).withSizeKeepingCentre (210, 24));

    // Pie
    auto pie = r.removeFromBottom (kPie).reduced (kMargen, 13);
    sugerida.setBounds (pie.removeFromLeft (120));
    pie.removeFromLeft (8);
    ejecutar.setBounds (pie.removeFromLeft (200));
    deshacer.setBounds (pie.removeFromRight (110));
    pie.removeFromRight (16);
    apelarDespues.setBounds (pie.removeFromRight (100));
    pie.removeFromRight (4);
    apelarAntes.setBounds (pie.removeFromRight (130));

    r.reduce (kMargen, 0);
    r.removeFromTop (14);
    r.removeFromBottom (14);

    // Caso
    zonaCaso = r.removeFromTop (86);
    {
        auto c = zonaCaso.reduced (14, 12);
        auto izq = c.removeFromLeft (190);
        auto fila = izq.removeFromTop (32);
        if (botonCancelar.isVisible())
        {
            botonCancelar.setBounds (fila.removeFromRight (80));
            fila.removeFromRight (6);
        }
        botonAbrir.setBounds (fila);
        c.removeFromLeft (16);
        if (proc.estado() == VictimaProcessor::Estado::casoAbierto && proc.sentenciaEjecutada())
            c.removeFromRight (190);
        cadena.setBounds (c.removeFromBottom (16));
        informe.setBounds (c);
    }
    r.removeFromTop (12);

    if (proc.evidenciaAlterada())
    {
        zonaAlerta = r.removeFromTop (36);
        reabrir.setBounds (zonaAlerta.withTrimmedLeft (zonaAlerta.getWidth() - 140).reduced (4));
        r.removeFromTop (12);
    }
    else
    {
        zonaAlerta = {};
    }

    // Escena del crimen (EQ y dinámica)
    escena.setBounds (r.removeFromBottom (EscenaEq::kAlto));
    r.removeFromBottom (12);

    // Ficha
    zonaFicha = r.removeFromBottom (64);
    {
        auto f = zonaFicha.reduced (16, 14);
        todas.setBounds (f.removeFromRight (80).withSizeKeepingCentre (80, 30));
        f.removeFromRight (16);
        contexto.setBounds (f.removeFromRight (96).withSizeKeepingCentre (96, 30));
        f.removeFromRight (6);
        sola.setBounds (f.removeFromRight (70).withSizeKeepingCentre (70, 30));
        f.removeFromRight (16);
        f.removeFromRight (64); // valor en dB
        ajuste.setBounds (f.removeFromRight (std::min (220, f.getWidth() / 2)).withSizeKeepingCentre (std::min (220, f.getWidth() / 2), 22));
        f.removeFromRight (16);
        zonaTextoFicha = f;
    }
    r.removeFromBottom (12);

    zonaLinea = r;
    linea.setBounds (zonaLinea);

    if (ventanaPrevia != nullptr)
        ventanaPrevia->setBounds (getLocalBounds());
}

} // namespace culpable
